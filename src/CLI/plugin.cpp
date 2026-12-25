#include "headers/plugin.h"
#include "headers/ast_tools.h"
#include "headers/process.h"
#include "../errors/headers/ErrorEngine.h"
#include "../loader/headers/project.h"
#include "../parser/headers/Parser.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>

// Модуль MonoVM обязан отдать наружу memory, mvm_alloc_v2 и функции (см. monovm/monovm.h).
// Обычная библиотека на C ничего этого не знает, поэтому по объявлению extern пишется обёртка.
//
// extern повторяет C один в один: то же имя функции, те же аргументы в том же порядке, тот же ответ.
// Имя блока это только namespace. От себя обёртка ничего не добавляет: нужна функции длина массива,
// её передаёт тот, кто зовёт. Все аргументы лежат в одном буфере, его собирает mono/std/core/plugin.d.
//
// Имя экспорта содержит всю сигнатуру: "mvm2:decode(array<u8>,i32)->result<i32>".
// Если объявление поменяли, а .wasm не пересобрали, хост не найдёт функцию и вернёт ошибку,
// а не разберёт байты неправильно. 2 это версия буфера: плагины от старых ms не подойдут.

// Как тип числа MONOSCRIPT называется в C. Пустая строка: это не число или тип не подходит.
// isize и usize лексер уже превратил в i64 и u64, поэтому в wasm32 они тоже займут 8 байт.
static std::string numberType(const std::string& type) {
    if (type == "i8")  return "int8_t";
    if (type == "u8")  return "uint8_t";
    if (type == "i16") return "int16_t";
    if (type == "u16") return "uint16_t";
    if (type == "i32") return "int32_t";
    if (type == "u32") return "uint32_t";
    if (type == "i64") return "int64_t";
    if (type == "u64") return "uint64_t";
    if (type == "float") return "float";
    if (type == "f64") return "double";
    return "";
}

// result<i32> -> "i32"
static std::string answerType(const FunctionNode& fn) {
    const std::string returns = fn.returnType->toString();
    return returns.substr(7, returns.size() - 8);
}

// array<i32> -> "int32_t". Пустая строка: это не массив чисел
static std::string elementType(const std::string& type) {
    return type.starts_with("array<") ? numberType(type.substr(6, type.size() - 7)) : "";
}

std::string pluginSignatureError(const FunctionNode& fn) {
    for (const auto& [node, name] : fn.parameters) {
        const std::string type = node->toString();
        if (type != "string" && numberType(type).empty() && elementType(type).empty())
            return "type " + type + " cannot be passed to a plugin, use a number, string or an array of numbers";
    }
    // Ответ всегда result: модуль может упасть, превысить лимит или соврать
    const std::string returns = fn.returnType->toString();
    if (!returns.starts_with("result<")) return "a plugin call can always fail, return result<" + returns + ">";
    const std::string value = answerType(fn);
    if (value.starts_with("array<"))
        return "a C function returns an array as a bare pointer, its length is unknown. Pass the array as a parameter and let the function fill it";
    if (value != "void" && value != "string" && numberType(value).empty())
        return "type " + value + " cannot be returned from a plugin, use a number, string or void";
    return "";
}

bool pluginChangesArguments(const FunctionNode& fn) {
    return std::any_of(fn.parameters.begin(), fn.parameters.end(), [](const auto& parameter) { return !elementType(parameter.first->toString()).empty(); });
}

std::string pluginExportName(const FunctionNode& fn) {
    std::string signature;
    for (const auto& [type, name] : fn.parameters) signature += (signature.empty() ? "" : ",") + type->toString();
    // foreignSymbol, а не name: семантика переименовывает функцию в tools.paint
    return "mvm2:" + fn.foreignSymbol + "(" + signature + ")->" + fn.returnType->toString();
}

static void collectPlugins(const std::shared_ptr<ASTNode>& node, std::set<std::string>& found) {
    if (const auto fn = std::dynamic_pointer_cast<FunctionNode>(node)) {
        if (!fn->pluginPath.empty()) found.insert(fn->pluginPath);
    } else if (const auto space = std::dynamic_pointer_cast<NamespaceNode>(node)) collectPlugins(space->body, found);
    else if (const auto block = std::dynamic_pointer_cast<BlockNode>(node))
        for (const auto& item : block->statements) collectPlugins(item, found);
}

void warnPluginMemory(const ProgramNode& program) {
    constexpr uint32_t LARGE = 64; // МиБ
    std::set<std::string> plugins;
    for (const auto& node : program.body) collectPlugins(node, plugins);
    for (const auto& path : plugins) {
        const auto memory = project::pluginMemory(path);
        if (memory.mib <= LARGE) continue; // без setBy сюда не попасть: по умолчанию 16
        const std::string plugin = std::filesystem::path(path).stem().string();
        const std::string inside = memory.owner->dependency ? memory.owner->name + "." + plugin : plugin;
        ErrorEngine::getInstance().print({.kind = "warning",
            .message = "Plugin '" + plugin + "' of package '" + memory.owner->name + "' may use " + std::to_string(memory.mib) +
                       " MiB in every call, more than " + std::to_string(LARGE) + " MiB",
            .hint = "the limit comes from " + (memory.setBy->root / project::MANIFEST).string() +
                    ". Change it with plugins.limits." + inside + " or plugins.max_memory in " +
                    (project::current()->root / project::MANIFEST).string()});
    }
}

// Кусок обёртки для одной функции: blur(array<u8>, i32) -> i32 становится
//
//   extern int32_t mvm_lib_blur(uint8_t*, int32_t) __asm__("blur");
//   int32_t mvm_wrap_blur(Slot* p) { p[0].i32 = mvm_lib_blur(BLOCK(uint8_t, 1), p[2].i32); return 0; }
//
// Настоящее имя стоит только в __asm__: так функция из библиотеки может зваться хоть memcpy, обёртке это не мешает
static std::string wrapFunction(const std::string& space, const FunctionNode& fn) {
    if (const std::string error = pluginSignatureError(fn); !error.empty())
        throw std::runtime_error(space + "." + fn.name + ": " + error);

    // Поле в Slot зовётся как тип языка, только float это слово C
    const auto field = [](const std::string& type) { return type == "float" ? std::string("f32") : type; };
    std::string types, values;
    for (size_t i = 0; i < fn.parameters.size(); ++i) {
        const std::string type = fn.parameters[i].first->toString(), slot = std::to_string(i + 1);
        if (i > 0) { types += ", "; values += ", "; }
        if (const std::string element = type == "string" ? "char" : elementType(type); !element.empty()) {
            types += element + "*";
            values += "BLOCK(" + element + ", " + slot + ")";
        } else {
            types += numberType(type);
            values += "p[" + slot + "]." + field(type);
        }
    }
    const std::string value = answerType(fn);
    const std::string call = "mvm_lib_" + fn.name + "(" + values + ")";
    return "\nextern " + (value == "void" ? "void" : value == "string" ? "const char*" : numberType(value)) +
           " mvm_lib_" + fn.name + "(" + (types.empty() ? "void" : types) + ") __asm__(\"" + fn.name + "\");\n"
           "__attribute__((export_name(\"" + pluginExportName(fn) + "\")))\n"
           "int32_t mvm_wrap_" + fn.name + "(Slot* p) { " +
           (value == "void" ? call + "; return 0;" : value == "string" ? "return answer_text(p, " + call + ");"
                            : "p[0]." + field(value) + " = " + call + "; return 0;") + " }\n";
}

// Начало любой обёртки.
static const char* const RUNTIME = R"C(// Generated by ms plugin build
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Конструкторы C++ и другая инициализация. Функцию создаёт линкер.
extern void __wasm_call_ctors(void);

// Хост зовёт её первой и ровно один раз: просит место под буфер с аргументами.
// Освобождать его не надо, после вызова исчезнет вся память модуля.
__attribute__((export_name("mvm_alloc_v2")))
void* mvm_alloc_v2(uint32_t size) {
    __wasm_call_ctors();
    return malloc(size);
}

// Буфер начинается с ячеек по 8 байт: p[0] ответ, p[1] первый аргумент и так далее.
// Число лежит прямо в ячейке, у строки и массива в ней номер байта буфера, с которого они начинаются.
typedef union {
    int8_t i8; uint8_t u8; int16_t i16; uint16_t u16; int32_t i32; uint32_t u32; int64_t i64; uint64_t u64;
    float f32; double f64;
} Slot;
#define BLOCK(type, index) ((type*)((char*)p + p[index].u32))

__attribute__((unused)) static int32_t answer_text(Slot* p, const char* text) {
    if (text == NULL) return -1;
    p[0].u32 = (uint32_t)text;
    return (int32_t)strlen(text);
}

// ---- Заглушки WASI ----
//
// Почти любая библиотека тянет за собой printf, fopen и exit, а они просят у хоста fd_write,
// path_open, proc_exit и т.д. MonoVM не даёт модулю ничего, поэтому отвечаем прямо здесь, внутри модуля:
//
//   печать          "записано", но текст пропадает
//   файлы           честная ошибка: fopen вернёт NULL
//   часы            ошибка, но time() из libc превращает её в 0, то есть 1970 год
//   exit            модуль падает, хост получает ошибку
//
// Случайных чисел и сети тут нет нарочно. Если библиотеке они нужны, в модуле останется импорт,
// и MonoVM его не загрузит. Криптография, которая не проверила ошибку и взяла нули вместо
// случайных чисел, хуже, чем плагин, который не запустился.
#define WASI(name) __imported_wasi_snapshot_preview1_##name
enum { WASI_OK = 0, WASI_BAD_FD = 8, WASI_CANNOT_SEEK = 70, WASI_NOT_ALLOWED = 76 };

int32_t WASI(fd_write)(int32_t fd, int32_t parts, int32_t count, int32_t written) {
    (void)fd;
    const uint32_t* part = (const uint32_t*)parts; // пары: адрес, длина
    uint32_t total = 0;
    for (int32_t i = 0; i < count; i++) total += part[2 * i + 1];
    *(uint32_t*)written = total; // "всё записано"
    return WASI_OK;
}
int32_t WASI(fd_fdstat_get)(int32_t fd, int32_t info) {
    if (fd < 0 || fd > 2) return WASI_BAD_FD;
    memset((void*)info, 0, 24);
    *(uint8_t*)info = 2; // похоже на терминал
    return WASI_OK;
}
int32_t WASI(fd_seek)(int32_t fd, int64_t offset, int32_t whence, int32_t result) {
    (void)fd; (void)offset; (void)whence; (void)result;
    return WASI_CANNOT_SEEK;
}
int32_t WASI(fd_close)(int32_t fd) { (void)fd; return WASI_OK; }
// В Zig 0.17 close из libc просит fd_close прямо у хоста, мимо заглушки выше. Поэтому close тоже наш.
// Не weak: в libc он тоже weak, и линкер мог бы выбрать тот. Если свой close есть у библиотеки, см. pluginMain.
#ifndef MVM_OWN_CLOSE
int close(int fd) { (void)fd; return 0; }
#endif
int32_t WASI(fd_read)(int32_t fd, int32_t parts, int32_t count, int32_t result) {
    (void)fd; (void)parts; (void)count;
    *(uint32_t*)result = 0; // ввод сразу кончился
    return WASI_OK;
}
int32_t WASI(fd_prestat_get)(int32_t fd, int32_t info) { (void)fd; (void)info; return WASI_BAD_FD; }
int32_t WASI(environ_sizes_get)(int32_t count, int32_t size) {
    *(uint32_t*)count = 0;
    *(uint32_t*)size = 0;
    return WASI_OK;
}
int32_t WASI(environ_get)(int32_t list, int32_t buffer) { (void)list; (void)buffer; return WASI_OK; }
_Noreturn void WASI(proc_exit)(int32_t code) { (void)code; __builtin_trap(); }

// Всё остальное одинаково отвечает "нельзя". I это int32_t, L это int64_t.
#pragma clang diagnostic ignored "-Wunused-parameter"
#define I(n) int32_t a##n
#define L(n) int64_t a##n
#define REFUSE(name, ...) int32_t WASI(name)(__VA_ARGS__) { return WASI_NOT_ALLOWED; }
REFUSE(clock_res_get, I(0), I(1))
REFUSE(clock_time_get, I(0), L(1), I(2))
REFUSE(fd_fdstat_set_flags, I(0), I(1))
REFUSE(fd_filestat_get, I(0), I(1))
REFUSE(fd_filestat_set_size, I(0), L(1))
REFUSE(fd_filestat_set_times, I(0), L(1), L(2), I(3))
REFUSE(fd_prestat_dir_name, I(0), I(1), I(2))
REFUSE(fd_readdir, I(0), I(1), I(2), L(3), I(4))
REFUSE(fd_sync, I(0))
REFUSE(path_create_directory, I(0), I(1), I(2))
REFUSE(path_filestat_get, I(0), I(1), I(2), I(3), I(4))
REFUSE(path_filestat_set_times, I(0), I(1), I(2), I(3), L(4), L(5), I(6))
REFUSE(path_link, I(0), I(1), I(2), I(3), I(4), I(5), I(6))
REFUSE(path_open, I(0), I(1), I(2), I(3), I(4), L(5), L(6), I(7), I(8))
REFUSE(path_readlink, I(0), I(1), I(2), I(3), I(4), I(5))
REFUSE(path_remove_directory, I(0), I(1), I(2))
REFUSE(path_rename, I(0), I(1), I(2), I(3), I(4), I(5))
REFUSE(path_symlink, I(0), I(1), I(2), I(3), I(4))
REFUSE(path_unlink_file, I(0), I(1), I(2))
REFUSE(poll_oneoff, I(0), I(1), I(2), I(3))

// ---- Функции из extern ----
)C";

// Папка для обёртки, удаляется вместе с ней
struct TemporaryFolder {
    std::filesystem::path path;
    TemporaryFolder() {
        std::random_device random;
        path = std::filesystem::temp_directory_path() / ("ms_plugin_" + std::to_string(random()) + std::to_string(random()));
        if (!std::filesystem::create_directory(path)) throw std::runtime_error("could not create " + path.string());
    }
    ~TemporaryFolder() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
};

int pluginMain(int argc, char* argv[]) {
    // argv: ms plugin build FILE.ms ...
    if (argc < 5 || std::string(argv[2]) != "build") {
        std::cerr << "usage: ms plugin build FILE.ms C_OR_CPP_FILES [compiler flags]\n"
                     "FILE.ms declares the C functions: [extern]name(\"lib.wasm\")\n";
        return 2;
    }

    try {
        const std::filesystem::path source = argv[3];
        const std::vector<std::string> extra(argv + 4, argv + argc);

        std::ifstream file(source, std::ios::binary);
        if (!file) throw std::runtime_error("could not open " + source.string());
        std::stringstream text;
        text << file.rdbuf();
        if (text.str().empty() || text.str().back() != '\n') text << "\n";

        // Только разбор. Семантика пока не знает про .wasm и отвергла бы result и array в extern.
        Parser parser(tokenizeSource(text.str(), false, source.string()), source.string());
        auto program = parser.parse();

        // Ищем [extern]name("lib.wasm"). Обычные extern вроде "c" не трогаем.
        std::string library, space, code;
        std::set<std::string> functions;
        for (auto& node : program->body) {
            auto block = std::dynamic_pointer_cast<NamespaceNode>(node);
            auto body = block ? std::dynamic_pointer_cast<BlockNode>(block->body) : nullptr;
            if (!body || body->statements.empty()) continue;
            auto first = std::dynamic_pointer_cast<FunctionNode>(body->statements.front());
            if (!first || !isPluginLibrary(first->foreignLibrary)) continue;
            if (!library.empty()) throw std::runtime_error("only one .wasm extern per file is supported");

            library = first->foreignLibrary;
            space = block->name;
            for (auto& item : body->statements) {
                auto fn = std::dynamic_pointer_cast<FunctionNode>(item);
                if (!functions.insert(fn->name).second) throw std::runtime_error(space + "." + fn->name + " is declared twice");
                code += wrapFunction(space, *fn);
            }
        }
        if (library.empty()) throw std::runtime_error("no [extern]name(\"lib.wasm\") found in " + source.string() +
            ". Pass the file that declares the plugin, not the program that uses it");

        const std::filesystem::path folder = source.parent_path();
        const std::filesystem::path output = folder / library;

        const TemporaryFolder temporary;
        const std::filesystem::path wrapper = temporary.path / "wrapper.c";
        std::ofstream wrapperFile(wrapper, std::ios::binary);
        wrapperFile << RUNTIME << code;
        wrapperFile.close();
        if (!wrapperFile) throw std::runtime_error("could not write " + wrapper.string());

        // Компилятор C -> wasm. Zig взят потому, что это один архив: внутри clang, линкер и libc для wasm.
        const char* fromEnvironment = std::getenv("ZIG");
        const std::string zig = fromEnvironment && *fromEnvironment ? fromEnvironment : "zig";

        bool cpp = false;
        for (const auto& argument : extra)
            if (argument.ends_with(".cpp") || argument.ends_with(".cc") || argument.ends_with(".cxx")) cpp = true;

        std::vector<std::string> command = {
            zig, cpp ? "c++" : "cc", "-target", "wasm32-wasi", "-O2",
            "-mexec-model=reactor",                    // это библиотека, main у неё нет
            "-Wl,--strip-all",
            "-Wl,-z,stack-size=262144",                // стек C внутри памяти модуля, 256 КиБ
            "-I", folder.empty() ? "." : folder.string(),
            "-o", output.string(), wrapper.string()
        };
        // Исключений C++ в этой сборке wasm нет. throw станет понятной ошибкой компиляции, а не линковки
        if (cpp) command.push_back("-fno-exceptions");
        command.insert(command.end(), extra.begin(), extra.end());

        std::cout << "Building " << output.string() << "\n" << std::flush;
        ProcessResult built = runProcess(command, "", 600);
        if (built.exitCode != 0 && built.output.find("duplicate symbol: close\n") != std::string::npos) {
            command.push_back("-DMVM_OWN_CLOSE"); // у библиотеки свой close, наш лишний
            built = runProcess(command, "", 600);
        }
        std::cerr << built.output;
        if (built.exitCode == -1 || built.exitCode == 127) // 127: runProcess не нашла программу
            throw std::runtime_error("could not run '" + zig + "'. Install Zig (ziglang.org) or set ZIG=/path/to/zig");
        for (const auto& name : functions) {
            if (built.output.find("undefined symbol: " + name + "\n") != std::string::npos)
                throw std::runtime_error("there is no C function '" + name + "', " + output.string() + " was not built. The name in " +
                    source.string() + " must be the same as in C. In C++ mark the function extern \"C\"");
            // Для линкера это только предупреждение, но вместо функции он ставит заглушку, которая падает
            if (built.output.find("function signature mismatch: " + name + "\n") != std::string::npos) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                throw std::runtime_error("the types of '" + name + "' in " + source.string() + " differ from the C function, " + output.string() + " was not built");
            }
        }
        if (built.exitCode != 0) throw std::runtime_error("the C compiler failed, " + output.string() + " was not built");
        std::cout << "Done: " << output.string() << "\n";
        return 0;
    } catch (const std::exception& e) {
        // Ошибки разбора уже напечатаны, у них пустой текст
        if (e.what()[0] != '\0') std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
