// Проверяет базу на хороших и на вредных модулях. Каждый модуль собирается тут же из текста.
//
// КАК ЧИТАТЬ ТЕКСТ WASM. Инструкции работают со стеком: одни кладут на него числа, другие забирают.
//   i32.const 5       положить 5
//   i32.add           забрать два числа, положить сумму
//   local.get 0       положить аргумент функции номер 0
//   i32.load          забрать номер байта, положить 4 байта из памяти как число
//   i32.load8_u       то же, но прочитать один байт
//   i32.store8        забрать номер байта и число, записать младший байт числа в память
//   memory.grow       забрать, на сколько страниц увеличить память. Положить старый размер или -1
//   memory.fill       забрать номер байта, значение и длину, залить кусок памяти
//   drop              выбросить верхнее число
//   (loop br 0)       прыгнуть в начало цикла, то есть вечный цикл
//   unreachable       упасть
// Что осталось на стеке в конце, то функция и возвращает.
//
// Окно у всех тестов начинается с байта 0, поэтому выход начинается с байта 65536.
#include "monovm.h"
#include <iostream>
#ifndef _WIN32
#include <pthread.h> // поток с маленьким стеком, нужен последнему тесту
#endif

static wasm_engine_t* engine; // один движок на все тесты
static int failures = 0;      // сколько проверок не прошло

// Собирает маленький модуль и отдаёт его байты.
//   window  тело mvm_window_v1: что модуль скажет про начало окна
//   run     тело mvm_run_v1: что модуль сделает
//   extra   что добавить сверху: импорт, ещё одну функцию
static std::vector<uint8_t> build(std::string window, std::string run, std::string extra = "") {
    // (memory ... 2) это память в 2 страницы по 64 КиБ: ровно на вход и выход.
    // Максимум не указан, расти модуль может до нашего MAX_MEMORY.
    std::string text = "(module " + extra + " (memory (export \"memory\") 2)"
        " (func (export \"mvm_window_v1\") (result i32) " + window + ")"
        " (func (export \"mvm_run_v1\") (param i32) (result i32) " + run + "))";

    // Переводим текст в обычный wasm.
    wasm_byte_vec_t binary;
    if (wasmtime_error_t* problem = wasmtime_wat2wasm(text.data(), text.size(), &binary)) {
        // Сюда попадаем, если опечатка в самом тесте. Дальше идти нет смысла.
        wasmtime_error_delete(problem);
        std::cerr << "bad test module: " << text << "\n";
        exit(2);
    }

    // Копируем байты к себе и освобождаем то, что выделил Wasmtime.
    std::vector<uint8_t> wasm(binary.data, binary.data + binary.size);
    wasm_byte_vec_delete(&binary);
    return wasm;
}

// Загрузить, вызвать один раз, удалить. Ошибка загрузки тоже возвращается через VmResult.
static VmResult run(const std::vector<uint8_t>& wasm, std::vector<uint8_t> input = {}) {
    VmResult result;
    wasmtime_module_t* module = vmLoad(engine, wasm, result.error);
    if (module == nullptr) return result; // ok остался false, причина уже в error
    result = vmCall(engine, module, input);
    wasmtime_module_delete(module);
    return result;
}

// Сравнивает ответ с тем, что ждали, и печатает PASS или FAIL.
//   expected == ""     вызов должен пройти
//   expected == "abc"  вызов должен НЕ пройти, и в тексте ошибки должно быть "abc"
static void check(std::string name, const VmResult& result, std::string expected) {
    // При ошибке bytes обязан быть пустым: половину ответа наружу не отдаём.
    // find вернёт npos, если такого куска в тексте нет.
    bool good = expected.empty() ? result.ok
                                 : !result.ok && result.bytes.empty() && result.error.find(expected) != std::string::npos;
    std::cout << (good ? "PASS " : "FAIL ") << name << (result.ok ? "" : ": " + result.error) << "\n";
    if (!good) failures++;
}

// Функция "вернуть 0". Как window: окно с байта 0. Как run: ответ пустой, 0 байт.
static const std::string ZERO = "i32.const 0";

// Функция $f, которая вечно вызывает сама себя.
// Прибавление 1 после вызова нужно, чтобы это была настоящая рекурсия и стек правда рос.
static const std::string RECURSION = "(func $f (param i32) (result i32) local.get 0 call $f i32.const 1 i32.add)";

#ifndef _WIN32
// Тело потока с маленьким стеком. Аргумент и возврат тут нужны только самому pthread.
static void* smallStack(void*) {
    check("recursion with 256 KiB of host stack", run(build(ZERO, "local.get 0 call $f", RECURSION)), "stack");
    return nullptr;
}
#endif

int main() {
    engine = vmCreateEngine();

    // ======== Хорошие модули ========

    // Модуль говорит, что занял весь выход: 65536 байт. Это ровно предел, должно пройти.
    VmResult full = run(build(ZERO, "i32.const 65536"));
    check("full output", full, "");
    if (full.bytes.size() != WINDOW_SIZE) failures++;

    // Ответ из 0 байт это нормальный ответ, а не ошибка.
    check("empty output", run(build(ZERO, ZERO)), "");

    // Вход ровно по пределу.
    check("full input", run(build(ZERO, ZERO), std::vector<uint8_t>(WINDOW_SIZE)), "");

    // Модуль увеличивает память на 100 страниц и только потом пишет ответ: байт 77.
    // Память могла переехать, а ответ всё равно должен дойти. Это проверка шага 7 в runModule.
    VmResult grown = run(build(ZERO, "i32.const 100 memory.grow drop "
                                     "i32.const 65536 i32.const 77 i32.store8 i32.const 1"));
    check("memory grows", grown, "");
    if (grown.bytes != std::vector<uint8_t>{77}) failures++;

    // Модуль читает байт выхода, прибавляет 1 и кладёт обратно.
    // Если бы память жила между вызовами, вышло бы 1 и 2. У нас коробка каждый раз новая: 1 и 1.
    std::string error;
    wasmtime_module_t* counter = vmLoad(engine, build(ZERO,
        "i32.const 65536 i32.const 65536 i32.load8_u i32.const 1 i32.add i32.store8 i32.const 1"), error);
    VmResult first = vmCall(engine, counter, {});
    VmResult second = vmCall(engine, counter, {});
    wasmtime_module_delete(counter);
    check("no memory between calls", second, "");
    if (first.bytes != std::vector<uint8_t>{1} || second.bytes != std::vector<uint8_t>{1}) failures++;

    // ======== Вредные и кривые модули ========

    // Начало как у wasm (0 'a' 's' 'm'), а версия формата неправильная.
    check("not wasm", run({0, 'a', 's', 'm', 9, 9, 9, 9}), "version");

    // На один байт больше, чем влезает.
    check("input too big", run(build(ZERO, ZERO), std::vector<uint8_t>(WINDOW_SIZE + 1)), "input is too big");

    // Модуль просит у нас функцию open из набора env. Не даём.
    check("import", run(build(ZERO, ZERO, "(import \"env\" \"open\" (func))")), "host functions");

    // Памяти ровно на окно, а окно сдвинуто на 1 байт: последний байт уже снаружи.
    check("window is one byte too far", run(build("i32.const 1", ZERO)), "outside");

    // -1 без знака это 4294967295. Ловит ошибку, если сумму посчитать в 32 битах.
    check("window is huge", run(build("i32.const -1", ZERO)), "outside");

    // Модуль врёт, что ответ на байт больше выхода.
    check("answer is one byte too big", run(build(ZERO, "i32.const 65537")), "too big");

    // Модуль честно сообщил об ошибке отрицательным числом.
    check("module error", run(build(ZERO, "i32.const -1")), "returned error -1");

    // Модуль записал кусок ответа и упал. Этот кусок к нам попасть не должен.
    check("crash after writing output", run(build(ZERO, "i32.const 65536 i32.const 7 i32.store8 unreachable")), "crashed");

    // Модуль читает по номеру 4294967288, далеко за своей памятью. Wasmtime обязан его остановить.
    check("reads outside", run(build(ZERO, "i32.const -8 i32.load")), "left its own memory");

    // Вечный цикл в каждом месте, где работает чужой код: в run, в window и в start.
    // $s это функция, а (start $s) просит запустить её сразу при создании экземпляра.
    check("endless loop", run(build(ZERO, "(loop br 0) unreachable")), "too long");
    check("endless loop in window", run(build("(loop br 0) unreachable", ZERO)), "too long");
    check("endless loop in start", run(build(ZERO, ZERO, "(func $s (loop br 0)) (start $s)")), "too long");

    // Инструкций мало, но каждая заливает 128 КиБ. Проверяет, что топливо считает и такую работу.
    check("endless memory.fill", run(build(ZERO,
        "(loop i32.const 0 i32.const 1 i32.const 131072 memory.fill br 0) unreachable")), "too long");

    // Модуль просит ещё 300 страниц, это 19 МиБ, больше MAX_MEMORY. memory.grow обязан вернуть -1.
    // Если вернулось что-то другое (i32.ne это "не равно"), модуль падает, и проверка не проходит.
    check("cannot take too much memory", run(build(ZERO,
        "i32.const 300 memory.grow i32.const -1 i32.ne if unreachable end i32.const 0")), "");

#ifndef _WIN32
    // У рантайма MONOSCRIPT запас стека 256 КиБ. Представим худший случай: осталось ровно столько.
    // Рекурсия в модуле обязана упереться в MAX_STACK раньше, чем кончится наш стек.
    // Если это сломать, программа не напечатает FAIL, а упадёт целиком.
    pthread_attr_t attributes;                             // настройки будущего потока
    pthread_attr_init(&attributes);                        // заполнить обычными значениями
    pthread_attr_setstacksize(&attributes, 256 * 1024);    // стек 256 КиБ
    pthread_t thread;
    pthread_create(&thread, &attributes, smallStack, nullptr); // запустить smallStack в новом потоке
    pthread_join(thread, nullptr);                             // дождаться конца
#endif

    wasm_engine_delete(engine);
    std::cout << (failures == 0 ? "ALL PASS\n" : "THERE ARE FAILURES\n");
    return failures == 0 ? 0 : 1; // 0 для make значит "всё хорошо"
}
