#include "headers/ForeignLibraries.h"
#include "headers/repl.h"
#include "headers/ast_tools.h"
#include "headers/lineedit.h"
#include "headers/runner.h"
#include "headers/symantic.h"
#include "headers/ui.h"
#include "../loader/headers/loader.h"
#include "../runtime/headers/ASTVisitors.h"
#include "../runtime/headers/CodeGenContext.h"
#include "../runtime/headers/CodeGenHandlers.h"
#include <llvm/ExecutionEngine/Orc/AbsoluteSymbols.h>
#include <llvm/ExecutionEngine/Orc/ExecutionUtils.h>
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/IR/Module.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#include <chrono>
#include <csetjmp>
#include <csignal>
#include <cstdlib>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <iostream>
#include <regex>
#include <sstream>
#include <thread>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Program.h>
#if !defined(_WIN32)
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

// Сессия построчная: каждая строка компилируется в свой модуль и сразу выполняется в одном и том же JIT.
// Переменные верхнего уровня становятся глобальными переменными JIT, модули следующих строк ссылаются на них, а не создают заново.
// Объявления копятся текстом: семантике нужен весь контекст. Функции кодоген копирует в каждый модуль, это просто код

namespace {

volatile sig_atomic_t running = 0;
volatile int jumpReason = 0; // 1: паника программы, 2: Ctrl+C

#if defined(_WIN32)
// longjmp из MinGW раскручивает стек через SEH, а у кода из JIT нет таблиц раскрутки: упадёт.
// __builtin_longjmp просто восстанавливает регистры, как siglongjmp на Linux
void* jumpBack[5];
#define REPL_SETJMP() __builtin_setjmp(jumpBack)
#define REPL_LONGJMP(reason) (jumpReason = (reason), __builtin_longjmp(jumpBack, 1))
#else
sigjmp_buf jumpBack;
#define REPL_SETJMP() sigsetjmp(jumpBack, 1)
#define REPL_LONGJMP(reason) (jumpReason = (reason), siglongjmp(jumpBack, 1))
#endif

// Паника программы не должна убивать сессию: тот же текст, что у ms_panic из rt.d, но вместо exit возврат в REPL
extern "C" void replPanic(const char* message, int line) {
    std::fflush(stdout);
    std::fprintf(stderr, "%sRuntime Error%s: %s", ui::style(stderr, "\033[1;31m").c_str(), ui::style(stderr, ui::RESET).c_str(), message);
    if (line > 0) std::fprintf(stderr, " at line %d", line);
    std::fprintf(stderr, "\n");
    REPL_LONGJMP(1);
}

// shortcut: прыжок из обработчика сигнала может застать сборщик мусора с захваченной блокировкой. Если начнутся зависания, прерывать через флаг в прологах функций
void onInterrupt(int) {
    if (running) REPL_LONGJMP(2);
}

const std::string KW = "(?:if|else|while|for|in|return|break|continue|and|or|not|is|use|const|final|public|private|this|defined|late|unset|unsafe|extern|comptime|true|false|null|none|struct|attempt|panic|finally|namespace)\\b";
// Объявление переменной, как в грамматике MONOSCRIPT-vscode: `i32 n = 5`, `const array<i32> a = []`, `n ^= 5`
const std::regex TYPED_DECL("^(?:(?:const|final)\\s+)?(?!" + KW + ")[A-Za-z_][\\w.]*(?:<[^=]*>)?\\s+(?!" + KW + ")[A-Za-z_]\\w*\\s*(?:$|//|=(?!=))");
const std::regex INFERRED_DECL("^(?:final\\s+)?[A-Za-z_]\\w*\\s*\\^=");
const std::regex ASSIGNMENT("(^|[^=!<>])=($|[^=])");
const std::regex STARTS_WITH_KEYWORD("^" + KW);
const std::regex VOID_CALL("^(?:echo|eecho|print|push|del|gc_collect|panic|sort|swapInArray)\\s*\\(");
const std::regex DECL_NAME("^\\[[^\\]]*\\]\\s*([A-Za-z_][\\w.]*)");

std::string stripBars(const std::string& line) {
    size_t at = line.find_first_not_of(" \t|");
    return at == std::string::npos ? "" : line.substr(at);
}

// Отступ строки, приведённый к "|   " на уровень
std::string barsOf(const std::string& line) {
    std::string out;
    for (char c : line) {
        if (c == '|') out += "|   ";
        else if (c != ' ' && c != '\t') break;
    }
    return out;
}

bool startsWithWord(const std::string& text, const std::string& word) {
    if (text.rfind(word, 0) != 0) return false;
    return text.size() == word.size() || !(std::isalnum(static_cast<unsigned char>(text[word.size()])) || text[word.size()] == '_');
}

// Строка открывает блок: объявление или if/for/while/attempt без однострочного тела через ':'
bool opensBlock(const std::string& line) {
    const std::string code = stripBars(line);
    if (code.rfind("[", 0) == 0) return true;
    for (const char* word : {"if", "else", "while", "for", "attempt", "finally"})
        if (startsWithWord(code, word)) return code.find(':') == std::string::npos;
    // match это и обычное имя: match = 1, match + 1 и match(x) блок не открывают
    static const std::regex MATCH("^match\\s+(?!(?:and|or|is|in)\\b)[A-Za-z_]");
    if (std::regex_search(code, MATCH) && !std::regex_search(code, ASSIGNMENT)) return code.find(':') == std::string::npos;
    return false;
}

int countLines(const std::string& text) {
    return static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}

std::string wrapInMain(const std::string& body) {
    std::string program = "[i32]main()\n";
    std::istringstream lines(body);
    for (std::string line; std::getline(lines, line);) program += "|   " + line + "\n";
    return program + "|   return 0\n";
}

struct Session {
    std::unique_ptr<llvm::orc::LLJIT> jit;
    std::string items;  // Объявления сессии в порядке ввода
    int generation = 0; // Номер строки: из него имена её main и новых глобальных переменных
};

// Тело компиляции строки, в отдельном процессе: IR в out, ошибки в stderr. 0 - IR готов
int compileLine(const std::string& source, int offset, int generation, llvm::raw_ostream& out) {
    Declarations::replPrefix = "__repl.g." + std::to_string(generation) + ".";
    try {
        auto tokens = tokenizeSource(source, false);
        for (auto& row : tokens)
            for (auto& token : row) token.line -= offset;
        auto ast = symanticParseModule(parseAndLinkModules(tokens, "", false), false);
        llvm::LLVMContext llvmContext;
        CodeGenContext context(std::filesystem::current_path().string(), &llvmContext);
        ASTGen codeGen(context);
        ast->accept(codeGen);
        if (!context.TheModule || !context.TheModule->getFunction("main")) return 1;
        context.TheModule->print(out, nullptr);
        out.flush();
        return 0;
    } catch (const std::exception& e) {
        if (e.what()[0] != '\0') std::cerr << ui::style(stderr, ui::RED) << e.what() << ui::style(stderr, ui::RESET) << std::endl;
        return 1;
    }
}

// Компилятор местами делает exit(), а его глобальное состояние не рассчитано на повторный запуск,
// поэтому разбор, семантика и кодоген идут в дочернем процессе. Обратно приходит текст LLVM IR.
// offset: столько строк источника до введённой, чтобы ошибки показывали номер внутри неё
#if defined(_WIN32)

// fork на Windows нет: ms запускает сам себя с --repl-compile, исходник и IR идут через временные файлы.
// stdout ребёнка в NUL: отладочная печать компилятора не должна смешаться с IR
bool compile(const std::string& source, int offset, int generation, bool quiet, std::string& ir) {
    llvm::SmallString<128> sourcePath, irPath, errorsPath;
    if (llvm::sys::fs::createTemporaryFile("ms-repl", "ms", sourcePath) ||
        llvm::sys::fs::createTemporaryFile("ms-repl", "ll", irPath) ||
        llvm::sys::fs::createTemporaryFile("ms-repl", "txt", errorsPath)) return false;
    std::ofstream(sourcePath.str().str(), std::ios::binary) << source;

    std::cout.flush();
    std::fflush(stdout);
    const std::string self = llvm::sys::fs::getMainExecutable(nullptr, reinterpret_cast<void*>(&runRepl));
    const std::string generationText = std::to_string(generation), offsetText = std::to_string(offset);
    std::vector<llvm::StringRef> args = {self, "--repl-compile", generationText, offsetText, sourcePath, irPath};
    // Ошибки ребёнок пишет в файл, а не в терминал, поэтому цвет решаем здесь
    if (ui::colorEnabled(stderr)) args.push_back("--color");
    const std::optional<llvm::StringRef> redirects[] = {std::nullopt, llvm::StringRef(""), quiet ? llvm::StringRef("") : llvm::StringRef(errorsPath)};

    ui::pipelineBegin(2, false);
    ui::stage("Compiling");
    const int code = llvm::sys::ExecuteAndWait(self, args, std::nullopt, redirects);

    auto slurp = [](const llvm::SmallString<128>& path) {
        std::ifstream file(path.str().str(), std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    ir = code == 0 ? slurp(irPath) : "";
    const std::string errors = quiet ? "" : slurp(errorsPath);
    for (const auto* path : {&sourcePath, &irPath, &errorsPath}) llvm::sys::fs::remove(*path);

    const bool ok = code == 0;
    if (!ok || !errors.empty()) ui::pipelineStop();
    std::fputs(errors.c_str(), stderr);
    return ok;
}

#else

bool compile(const std::string& source, int offset, int generation, bool quiet, std::string& ir) {
    int out[2], err[2];
    if (pipe(out) != 0) return false;
    if (pipe(err) != 0) return false;
    std::cout.flush();
    std::fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        close(out[0]);
        close(err[0]);
        ui::forceColor = ui::colorEnabled(stderr);
        int devnull = open("/dev/null", O_WRONLY);
        dup2(devnull, STDOUT_FILENO); // Отладочная печать компилятора в сессии не нужна
        dup2(quiet ? devnull : err[1], STDERR_FILENO);
        llvm::raw_fd_ostream stream(out[1], false);
        _exit(compileLine(source, offset, generation, stream));
    }
    close(out[1]);
    close(err[1]);

    // Полоса живёт, пока ребёнок компилирует. Его ошибки копятся и печатаются, когда полоса стёрта.
    // Обе трубы читаются вместе: отладочная сборка пишет в stderr тысячи строк и иначе встала бы на полной трубе
    ui::pipelineBegin(2, false);
    ui::stage("Compiling");
    ir.clear();
    std::string errors;
    pollfd fds[2] = {{out[0], POLLIN, 0}, {err[0], POLLIN, 0}};
    std::string* sinks[2] = {&ir, &errors};
    char buffer[65536];
    for (int open = 2; open > 0;) {
        if (poll(fds, 2, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        for (int i = 0; i < 2; i++) {
            if (fds[i].fd < 0 || !(fds[i].revents & (POLLIN | POLLHUP | POLLERR))) continue;
            ssize_t n = read(fds[i].fd, buffer, sizeof buffer);
            if (n > 0) {
                sinks[i]->append(buffer, n);
                continue;
            }
            close(fds[i].fd);
            fds[i].fd = -1;
            open--;
        }
    }
    int status = 0;
    waitpid(pid, &status, 0);
    const bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (!ok || !errors.empty()) ui::pipelineStop();
    std::fputs(errors.c_str(), stderr);
    return ok;
}

#endif

// Кладёт модуль в JIT и выполняет его main. Новые глобальные переменные запоминаются, только если строка выполнилась целиком
bool execute(Session& session, const std::string& ir, int generation, const char* outputColor) {
    ui::stage("JIT: machine code");
    auto llvmContext = std::make_unique<llvm::LLVMContext>();
    llvm::SMDiagnostic diagnostic;
    auto module = llvm::parseIR(llvm::MemoryBufferRef(ir, "repl"), diagnostic, *llvmContext);
    if (!module) {
        ui::pipelineStop();
        diagnostic.print("ms", llvm::errs());
        return false;
    }

    if (!ForeignLibraries::load(*module) || !ForeignLibraries::resolve(*module)) {
        ui::pipelineStop();
        return false;
    }
    // Наружу из модуля видны только его main и новые переменные, остальное у каждой строки своё
    const std::string entry = "__repl.main." + std::to_string(generation);
    const std::string prefix = "__repl.g." + std::to_string(generation) + ".";
    for (auto& function : *module) {
        if (function.isDeclaration()) continue;
        if (function.getName() == "main") function.setName(entry);
        else if (function.hasExternalLinkage()) function.setLinkage(llvm::GlobalValue::InternalLinkage);
    }
    std::vector<std::pair<std::string, std::string>> fresh;
    for (auto& global : module->globals()) {
        if (global.isDeclaration()) continue;
        const std::string name = global.getName().str();
        if (name.rfind(prefix, 0) == 0) fresh.emplace_back(name.substr(prefix.size()), name);
        else if (global.hasExternalLinkage()) global.setLinkage(llvm::GlobalValue::InternalLinkage);
    }

    if (auto error = session.jit->addIRModule(llvm::orc::ThreadSafeModule(std::move(module), std::move(llvmContext)))) {
        ui::pipelineStop();
        std::cerr << "JIT: " << llvm::toString(std::move(error)) << std::endl;
        return false;
    }
    auto symbol = session.jit->lookup(entry); // Здесь JIT и переводит модуль в машинный код
    ui::pipelineStop();
    if (!symbol) {
        std::cerr << "JIT: " << llvm::toString(symbol.takeError()) << std::endl;
        return false;
    }
    auto mainFunction = symbol->toPtr<int (*)(int, char**)>(); // REPL без аргументов программы

    lineedit::cooked(); // Программе нужен обычный терминал: input(), Ctrl+C
    if (outputColor) std::fputs(ui::style(stdout, outputColor).c_str(), stdout);
    volatile bool finished = false;
    const int jumped = REPL_SETJMP() ? jumpReason : 0;
    if (jumped == 0) {
        running = 1;
        mainFunction(0, nullptr);
        running = 0;
        finished = true;
    } else {
        running = 0;
    }
    if (outputColor) std::fputs(ui::style(stdout, ui::RESET).c_str(), stdout);
    std::fflush(stdout);
    if (jumped == 2) std::cerr << ui::style(stderr, ui::DIM) << "Interrupted" << ui::style(stderr, ui::RESET) << std::endl;

    if (finished)
        for (auto& [name, symbolName] : fresh) Declarations::replGlobals[name] = symbolName;
    return finished;
}

bool startJIT(Session& session) {
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    if (!loadStandardLibrary()) return false;

    auto jit = llvm::orc::LLJITBuilder().create();
    if (!jit) {
        std::cerr << "JIT: " << llvm::toString(jit.takeError()) << std::endl;
        return false;
    }
    session.jit = std::move(*jit);
    auto& dylib = session.jit->getMainJITDylib();
    dylib.addGenerator(llvm::cantFail(llvm::orc::DynamicLibrarySearchGenerator::GetForCurrentProcess(session.jit->getDataLayout().getGlobalPrefix())));
    llvm::orc::SymbolMap overrides;
    overrides[session.jit->mangleAndIntern("ms_panic")] = {llvm::orc::ExecutorAddr::fromPtr(&replPanic), llvm::JITSymbolFlags::Exported | llvm::JITSymbolFlags::Callable};
    llvm::cantFail(dylib.define(llvm::orc::absoluteSymbols(std::move(overrides))));
    addPlatformSymbols(*session.jit);
    return true;
}

void refreshWords(const Session& session) {
    lineedit::words.clear();
    std::istringstream lines(session.items);
    std::smatch match;
    for (std::string line; std::getline(lines, line);)
        if (std::regex_search(line, match, DECL_NAME)) lineedit::words.push_back(match[1]);
    for (const auto& [name, symbol] : Declarations::replGlobals) lineedit::words.push_back(name);
}

// Печатает текст по символу, как набирает человек. Не в терминале: сразу целиком
void typeOut(const std::string& text) {
    if (!ui::isTerminal(stdout)) {
        std::cout << text;
        return;
    }
    for (size_t i = 0; i < text.size();) {
        const unsigned char first = text[i];
        const size_t length = first < 0x80 ? 1 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
        std::cout << text.substr(i, length) << std::flush;
        i += length;
        if (first != 0x1b) std::this_thread::sleep_for(std::chrono::milliseconds(6));
    }
}

// Объявление принято: спиннер на миг, затем галочка
void popCheck(const std::string& name) {
    const std::string green = ui::style(stdout, "\033[38;5;150m"), dim = ui::style(stdout, ui::DIM), reset = ui::style(stdout, ui::RESET);
    if (ui::isTerminal(stdout)) {
        for (const char* frame : {"⠋", "⠙", "⠹", "⠸", "⠼", "⠴"}) {
            std::cout << "\r  " << green << frame << reset << " " << dim << name << reset << std::flush;
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
    }
    std::cout << "\r  " << green << "✓" << reset << " " << dim << name << reset << "\n";
}

// Модули стандартной библиотеки: каждый .ms в mono/std, как их находит Linker::resolveModule.
// Список строится заново при каждом вызове, поэтому новый файл виден сразу, без правок REPL.
// Папки и файлы с '_' в начале служебные (mono/std/_test) и в список не попадают
struct StdModule {
    std::string name;                  // mono.core.bytes
    std::vector<std::string> exports;  // "namespace math", "struct bytes", "fn assert"
    std::vector<std::string> members;  // "math.sqrt", "bytes.slice": что внутри namespace и структур
};

std::vector<StdModule> scanStdModules(bool withExports) {
    namespace fs = std::filesystem;
    std::vector<StdModule> modules;
    std::error_code error;
    const fs::path root = STDLIB_MS_PATH;
    for (auto it = fs::recursive_directory_iterator(root, error); !error && it != fs::recursive_directory_iterator(); it.increment(error)) {
        const fs::path relative = fs::relative(it->path(), root, error);
        bool hidden = false;
        for (const auto& part : relative) hidden = hidden || part.string().starts_with("_");
        if (hidden) {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file() || it->path().extension() != ".ms") continue;

        StdModule module;
        std::string name = relative.string();
        name.resize(name.size() - 3);
        std::replace(name.begin(), name.end(), '/', '.');
        module.name = "mono." + name;
        if (withExports) {
            // Только верхний уровень файла: то, что видно после use
            static const std::regex TOP_TYPE("^\\[(namespace|struct|enum)\\]\\s*([A-Za-z_]\\w*)");
            static const std::regex TOP_FUNCTION("^\\[[^\\]]*\\]\\s*([A-Za-z_]\\w*)\\s*[(<]");
            // Уровнем глубже: методы структуры и функции namespace, для :modules <имя>
            static const std::regex MEMBER("^\\|   \\[[^\\]]*\\]\\s*([A-Za-z_][\\w=!<>+*/%-]*)\\s*\\(");
            static const std::regex MEMBER_CONST("^\\|   const\\s+\\S+\\s+([A-Za-z_]\\w*)");
            std::ifstream file(it->path());
            std::set<std::string> seen;
            std::smatch match;
            std::string owner;
            for (std::string text; std::getline(file, text);) {
                const bool hidden = text.find("@private") != std::string::npos || text.find("@test") != std::string::npos;
                std::string item;
                if (std::regex_search(text, match, TOP_TYPE)) {
                    item = match[1].str() + " " + match[2].str();
                    owner = match[2].str();
                } else if (std::regex_search(text, match, TOP_FUNCTION)) {
                    owner.clear();
                    if (!hidden) item = "fn " + match[1].str();
                } else if (!owner.empty() && !hidden &&
                           (std::regex_search(text, match, MEMBER) || std::regex_search(text, match, MEMBER_CONST))) {
                    std::string member = match[1].str();
                    if (!member.starts_with("operator") && member.find('<') != std::string::npos) member.resize(member.find('<')); // clamp<T> это clamp
                    module.members.push_back(owner + "." + member);
                } else if (!text.empty() && text[0] != '|' && text[0] != ' ' && text[0] != '/') {
                    owner.clear();
                }
                if (!item.empty() && seen.insert(item).second) module.exports.push_back(item);
            }
        }
        modules.push_back(std::move(module));
    }
    std::sort(modules.begin(), modules.end(), [](const StdModule& a, const StdModule& b) { return a.name < b.name; });
    return modules;
}

void refreshModuleNames() {
    lineedit::modules.clear();
    for (const auto& module : scanStdModules(false)) lineedit::modules.push_back(module.name);
}

// :modules — все модули с тем, что они дают; :modules bytes — один модуль целиком
void printModules(const std::string& filter) {
    const std::string accent = ui::style(stdout, ui::ACCENT), dim = ui::style(stdout, ui::DIM), reset = ui::style(stdout, ui::RESET);
    const auto modules = scanStdModules(true);
    size_t width = 0;
    for (const auto& module : modules) width = std::max(width, module.name.size());

    bool any = false;
    for (const auto& module : modules) {
        if (!filter.empty() && module.name.find(filter) == std::string::npos) continue;
        any = true;
        std::string summary;
        const size_t shown = filter.empty() ? std::min<size_t>(module.exports.size(), 5) : module.exports.size();
        for (size_t i = 0; i < shown; i++) summary += (i ? ", " : "") + module.exports[i];
        if (shown < module.exports.size()) summary += ", +" + std::to_string(module.exports.size() - shown);
        std::cout << "  " << accent << module.name << reset << std::string(width - module.name.size() + 2, ' ') << dim << summary << reset << "\n";
        if (filter.empty() || module.members.empty()) continue;
        // Подробно: имена построчно, сколько влезет в 100 колонок
        std::string row = "    ";
        std::set<std::string> printed;
        for (const auto& member : module.members) {
            if (!printed.insert(member).second) continue;
            if (row.size() > 4 && row.size() + member.size() > 100) {
                std::cout << row << "\n";
                row = "    ";
            }
            row += member + "  ";
        }
        if (row.size() > 4) std::cout << row << "\n";
    }
    if (!any) std::cout << dim << "  no module matches '" << filter << "'" << reset << "\n";
    else std::cout << dim << "  use mono.core.math, mono.core.bytes  ·  Tab after use completes names" << reset << "\n";
}

void printHelp() {
    const std::string accent = ui::style(stdout, ui::ACCENT), dim = ui::style(stdout, ui::DIM), reset = ui::style(stdout, ui::RESET);
    auto row = [&](const std::string& key, const std::string& text) { std::cout << "  " << accent << key << reset << std::string(10 - key.size(), ' ') << text << "\n"; };
    row(":defs", "show what this session declared");
    row(":clear", "forget all declarations and variables");
    row(":modules", "list the standard library, :modules bytes for one");
    row(":q", "quit, same as Ctrl+D");
    std::cout << dim << "  Tab completes names and indents blocks. Up and Down walk the history.\n"
              << "  A block ends with an empty line. A bare expression prints its value." << reset << "\n";
}

}

int runRepl() {
    Session session;
    if (!startJIT(session)) return 1;
#if defined(_WIN32)
    // shortcut: на Windows обработчик Ctrl+C работает в другом потоке, прыгнуть из него в программу нельзя.
    // Пока программа строки выполняется, Ctrl+C завершает весь ms; в строке ввода это просто клавиша
    if (const char* home = std::getenv("USERPROFILE")) lineedit::loadHistory(std::string(home) + "\\.ms_history");
#else
    std::signal(SIGINT, onInterrupt);
    if (const char* home = std::getenv("HOME")) lineedit::loadHistory(std::string(home) + "/.ms_history");
#endif

    const std::string accent = ui::style(stdout, ui::ACCENT), dim = ui::style(stdout, ui::DIM),
                      reset = ui::style(stdout, ui::RESET);
    const bool color = ui::colorEnabled(stdout);
    // Стрелка помнит прошлую строку: фиолетовая, если всё прошло, красная после ошибки
    auto prompt = [&](bool ok) { return color ? dim + "ms " + reset + ui::style(stdout, ok ? ui::ACCENT : ui::RED) + "❯ " + reset : "ms> "; };
    bool ok = true;
    const std::string more = color ? dim + "   · " + reset : "...  ";

    ui::printBanner(stdout);
    std::cout << "\n" << dim;
    typeOut("  Every line runs at once and keeps its variables. :help for commands, Ctrl+D to quit.");
    std::cout << reset << "\n\n";

    std::string line;
    while (true) {
        refreshModuleNames(); // Новый файл в mono/std виден Tab без перезапуска
        const auto read = lineedit::read(prompt(ok), line, "", {":defs", ":modules", ":clear", ":help", ":q"});
        if (read == lineedit::Result::Eof) break;
        if (read == lineedit::Result::Cancel) continue;
        lineedit::addHistory(line);

        const std::string command = stripBars(line);
        if (command.empty()) continue;
        if (command == ":q" || command == ":quit" || command == "exit" || command == "quit") break;
        if (command == ":help") {
            printHelp();
            continue;
        }
        if (command == ":modules" || command.starts_with(":modules ")) {
            printModules(stripBars(command.substr(8)));
            continue;
        }
        if (command == ":defs") {
            if (session.items.empty() && Declarations::replGlobals.empty()) std::cout << dim << "  nothing declared yet" << reset << "\n";
            std::istringstream lines(session.items);
            for (std::string item; std::getline(lines, item);) std::cout << "  " << lineedit::highlight(item) << "\n";
            continue;
        }
        if (command == ":clear") {
            session.items.clear();
            Declarations::replGlobals.clear();
            refreshWords(session);
            std::cout << dim << "  session cleared" << reset << "\n";
            continue;
        }

        // Блок читаем до пустой строки, отступ следующей строки подставляется сам
        std::string snippet = line + "\n";
        bool cancelled = false;
        const bool isUse = startsWithWord(command, "use");
        if (isUse && command != "use") {
            // Короткая форма для сессии: `use mono.core.bytes, mono.core.math : m` это блок use
            snippet = "use\n";
            std::istringstream entries(command.substr(3));
            for (std::string entry; std::getline(entries, entry, ',');)
                if (!stripBars(entry).empty()) snippet += "|> " + stripBars(entry) + "\n";
        } else if (isUse) {
            // Блок use: каждая строка `|> модуль`, конец на пустой строке
            for (;;) {
                std::string next;
                const auto result = lineedit::read(more, next, "|> ");
                if (result == lineedit::Result::Cancel) cancelled = true;
                const std::string entry = next.rfind("|>", 0) == 0 ? stripBars(next.substr(2)) : stripBars(next);
                if (result != lineedit::Result::Line || entry.empty()) break;
                lineedit::addHistory(next);
                snippet += "|> " + entry + "\n";
            }
        } else if (opensBlock(line)) {
            for (std::string previous = line;;) {
                std::string next;
                const auto result = lineedit::read(more, next, barsOf(previous) + (opensBlock(previous) ? "|   " : ""));
                if (result == lineedit::Result::Cancel) cancelled = true;
                if (result != lineedit::Result::Line || stripBars(next).empty()) break;
                lineedit::addHistory(next);
                snippet += next + "\n";
                previous = next;
            }
        }
        if (cancelled) continue;

        const int generation = ++session.generation;
        const int itemLines = countLines(session.items);
        const bool singleLine = countLines(snippet) == 1;
        std::string ir;

        if (isUse) {
            // Импорт встаёт в начало сессии: модули нужны всему, что объявлено и до, и после него
            if (snippet == "use\n") continue;
            ok = compile(snippet + session.items + wrapInMain(""), 0, generation, false, ir) && execute(session, ir, generation, nullptr);
            if (ok) {
                session.items = snippet + session.items;
                refreshWords(session);
            }
        } else if (command[0] == '[' && snippet.find("]main(") != std::string::npos) {
            // Своя main: выполняется как есть и не запоминается
            ok = compile(session.items + snippet, itemLines, generation, false, ir) && execute(session, ir, generation, nullptr);
        } else if (command[0] == '[' ||
                   (singleLine && (std::regex_search(command, TYPED_DECL) || std::regex_search(command, INFERRED_DECL)))) {
            // Объявление живёт до конца сессии. Его выполнение инициализирует новые переменные
            ok = compile(session.items + snippet + wrapInMain(""), itemLines, generation, false, ir) && execute(session, ir, generation, nullptr);
            if (ok) {
                session.items += snippet;
                refreshWords(session);
                std::smatch match;
                if (std::regex_search(command, match, DECL_NAME)) popCheck(match[1]);
            }
        } else {
            // Голое выражение печатает своё значение. Не вышло (void, массив): выполняем строку как есть
            // Не собралось ни так ни так: ошибки показываем от выражения, у `x` без echo только "Unknown statement"
            const bool expression = singleLine && !std::regex_search(command, ASSIGNMENT) && !std::regex_search(command, STARTS_WITH_KEYWORD) &&
                                    !std::regex_search(command, VOID_CALL);
            const std::string printed = session.items + wrapInMain("echo(\"\" + (" + command + "))");
            if (expression && compile(printed, itemLines + 1, generation, true, ir))
                ok = execute(session, ir, generation, ui::ACCENT);
            else if (compile(session.items + wrapInMain(snippet), itemLines + 1, generation, expression, ir))
                ok = execute(session, ir, generation, nullptr);
            else {
                ok = false;
                if (expression) compile(printed, itemLines + 1, generation, false, ir);
            }
        }
    }
    lineedit::cooked();
    return 0;
}

// ms --repl-compile GENERATION OFFSET SOURCE IR [--color]: ребёнок compile() на Windows
int replCompileMain(int argc, char* argv[]) {
    if (argc < 6) return 2;
    if (argc > 6 && std::string(argv[6]) == "--color") ui::forceColor = true;
    std::ifstream file(argv[4], std::ios::binary);
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    std::error_code error;
    llvm::raw_fd_ostream out(argv[5], error, llvm::sys::fs::OF_None);
    if (error) return 1;
    return compileLine(source, std::atoi(argv[3]), std::atoi(argv[2]), out);
}
