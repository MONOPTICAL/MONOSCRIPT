// Мост между программой на MONOSCRIPT и MonoVM. Собирается в libmonovm.so.
// Сюда приходит ms_plugin_call из mono/std/core/plugin.d.
#include "monovm.h"
#include <map>
#include <mutex>
#include <thread>

// Загруженный модуль. Компилировать wasm долго, поэтому делаем это один раз, при первом вызове.
struct Loaded {
    wasmtime_module_t* module = nullptr; // nullptr: загрузить не вышло
    std::string error;                   // тогда причина тут
};

// Находит модуль среди загруженных или загружает.
// Байты .wasm вшиты в программу и лежат по одному адресу всё время, поэтому адрес и есть имя модуля.
static const Loaded& findModule(wasm_engine_t* engine, const uint8_t* wasm, uint64_t size) {
    // Плагин могут позвать сразу из нескольких потоков, а загрузить его надо один раз.
    static std::mutex mutex;
    static auto* modules = new std::map<const uint8_t*, Loaded>; // не удаляем: нужен до самого конца программы

    std::lock_guard<std::mutex> lock(mutex); // второй поток подождёт здесь
    auto found = modules->find(wasm);
    if (found != modules->end()) return found->second;

    Loaded& loaded = (*modules)[wasm];
    std::vector<uint8_t> bytes(wasm, wasm + size);

    // Компилятор wasm ест много стека, а нас могли позвать из глубокой рекурсии.
    // Поэтому компилируем в отдельном потоке: у него стек свой и пустой.
    std::thread compiler([&] { loaded.module = vmLoad(engine, bytes, loaded.error); });
    compiler.join();
    return loaded;
}

// Возвращает длину ответа, а сам ответ кладёт в *output.
// Если не вышло, возвращает -1, текст кладёт в *error, а код в *code:
//   больше нуля   его вернула функция автора плагина
//   -1            сломался вызов: модуль упал, превысил лимит, не загрузился
// Ответ и текст живут до следующего вызова в этом же потоке.
extern "C" __attribute__((visibility("default")))
int32_t ms_monovm_invoke(const uint8_t* wasm, uint64_t wasmSize, const char* function,
                         const uint8_t* input, uint32_t inputSize,
                         const uint8_t** output, const char** error, int32_t* code) noexcept {
    static thread_local VmResult result; // свой у каждого потока
    *code = -1;
    try {
        static wasm_engine_t* engine = vmCreateEngine(); // создастся один раз, потоки тут не подерутся

        const Loaded& loaded = findModule(engine, wasm, wasmSize);
        if (loaded.module == nullptr) {
            result.error = "plugin was not loaded: " + loaded.error;
            *error = result.error.c_str();
            return -1;
        }

        std::vector<uint8_t> bytes(input, input + inputSize);
        result = vmCall(engine, loaded.module, bytes, function);
        if (!result.ok) {
            if (result.code > 0) {
                *code = result.code;
                result.error = "plugin returned error " + std::to_string(result.code);
            }
            *error = result.error.c_str();
            return -1;
        }
        *output = result.bytes.data();
        return int32_t(result.bytes.size()); // не больше WINDOW_SIZE, vmCall это проверил
    } catch (...) {
        // Исключение C++ не должно вылететь в программу на MONOSCRIPT: ловить его там некому.
        *error = "plugin call failed: not enough memory or threads";
        return -1;
    }
}
