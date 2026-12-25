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
// Буфер у всех тестов из 8 байт и лежит в модуле с байта 16, если не сказано другое.
#include "monovm.h"
#include <iostream>
#ifndef _WIN32
#include <pthread.h> // поток с маленьким стеком, нужен последнему тесту
#endif

static wasm_engine_t* engine; // один движок на все тесты
static int failures = 0;      // сколько проверок не прошло

// Собирает маленький модуль и отдаёт его байты.
//   alloc   тело mvm_alloc_v2: где модуль найдёт место под буфер
//   run     тело mvm_run: что модуль сделает
//   extra   что добавить сверху: импорт, ещё одну функцию
static std::vector<uint8_t> build(std::string alloc, std::string run, std::string extra = "") {
    // (memory ... 2) это память в 2 страницы по 64 КиБ: 131072 байта.
    // Максимум не указан, расти модуль может до нашего MAX_MEMORY.
    std::string text = "(module " + extra + " (memory (export \"memory\") 2)"
        " (func (export \"mvm_alloc_v2\") (param i32) (result i32) " + alloc + ")"
        " (func (export \"mvm_run\") (param i32) (result i32) " + run + "))";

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

using Bytes = std::vector<uint8_t>;
static const Bytes START = {1, 2, 3, 4, 5, 6, 7, 8};
static Bytes buffer; // буфер последнего вызова run

// Загрузить, вызвать один раз, удалить. Ошибка загрузки тоже возвращается через VmResult.
static VmResult run(const std::vector<uint8_t>& wasm) {
    buffer = START;
    VmResult result;
    wasmtime_module_t* module = vmLoad(engine, wasm, result.error);
    if (module == nullptr) return result; // ok остался false, причина уже в error
    result = vmCall(engine, module, buffer.data(), uint32_t(buffer.size()));
    wasmtime_module_delete(module);
    return result;
}

// Сравнивает ответ с тем, что ждали, и печатает PASS или FAIL.
//   expected == ""     вызов должен пройти
//   expected == "abc"  вызов должен НЕ пройти, и в тексте ошибки должно быть "abc"
static void check(std::string name, const VmResult& result, std::string expected) {
    // После ошибки буфер обязан остаться как был: половину ответа наружу не отдаём.
    // find вернёт npos, если такого куска в тексте нет.
    bool good = expected.empty() ? result.ok
                                 : !result.ok && result.text.empty() && buffer == START && result.error.find(expected) != std::string::npos;
    std::cout << (good ? "PASS " : "FAIL ") << name << (result.ok ? "" : ": " + result.error) << "\n";
    if (!good) failures++;
}

// Место под буфер с байта 16.
static const std::string PLACE = "i32.const 16";

// Функция "вернуть 0": текста нет, ответ весь в буфере.
static const std::string ZERO = "i32.const 0";

// Функция $f, которая вечно вызывает сама себя.
// Прибавление 1 после вызова нужно, чтобы это была настоящая рекурсия и стек правда рос.
static const std::string RECURSION = "(func $f (param i32) (result i32) local.get 0 call $f i32.const 1 i32.add)";

#ifndef _WIN32
// Тело потока с маленьким стеком. Аргумент и возврат тут нужны только самому pthread.
static void* smallStack(void*) {
    check("recursion with 256 KiB of host stack", run(build(PLACE, "local.get 0 call $f", RECURSION)), "stack");
    // 20000 вызовов в глубину: в старые 64 КиБ не влезало. После упавшего вызова стек обязан работать дальше
    check("deep recursion", run(build(PLACE, "i32.const 20000 call $down",
        "(func $down (param i32) (result i32) local.get 0 if (result i32) "
        "local.get 0 i32.const 1 i32.sub call $down else i32.const 0 end i32.const 0 i32.add)")), "");
    return nullptr;
}
#endif

int main() {
    engine = vmCreateEngine();

    // ======== Хорошие модули ========

    // Ничего не делает: буфер вернулся тем же.
    check("does nothing", run(build(PLACE, ZERO)), "");
    if (buffer != START) failures++;

    // Меняет последний байт буфера на 77.
    check("changes the buffer", run(build(PLACE, "local.get 0 i32.const 77 i32.store8 offset=7 i32.const 0")), "");
    if (buffer != Bytes{1, 2, 3, 4, 5, 6, 7, 77}) failures++;

    // Модуль увеличивает память на 100 страниц и только потом пишет ответ.
    // Память могла переехать, а ответ всё равно должен дойти. Это проверка шага 6 в runModule.
    check("memory grows", run(build(PLACE, "i32.const 100 memory.grow drop local.get 0 i32.const 77 i32.store8 i32.const 0")), "");
    if (buffer != Bytes{77, 2, 3, 4, 5, 6, 7, 8}) failures++;

    // Текст из двух последних байт буфера: номер первого из них 16 + 6.
    VmResult text = run(build(PLACE, "local.get 0 i32.const 22 i32.store i32.const 2"));
    check("text", text, "");
    if (text.text != "\x07\x08") failures++;

    // Модуль прибавляет 1 к байту 100 и кладёт его в буфер.
    // Если бы память жила между вызовами, вышло бы 1 и 2. У нас коробка каждый раз новая: 1 и 1.
    const Bytes counter = build(PLACE, "i32.const 100 i32.const 100 i32.load8_u i32.const 1 i32.add i32.store8 "
                                       "local.get 0 i32.const 100 i32.load8_u i32.store8 i32.const 0");
    std::string error;
    wasmtime_module_t* module = vmLoad(engine, counter, error);
    for (int i = 0; i < 2; i++) {
        buffer = START;
        VmResult result = vmCall(engine, module, buffer.data(), 8);
        check("no memory between calls", result, "");
        if (buffer[0] != 1) failures++;
    }
    wasmtime_module_delete(module);

    // ======== Вредные и кривые модули ========

    // Начало как у wasm (0 'a' 's' 'm'), а версия формата неправильная.
    check("not wasm", run({0, 'a', 's', 'm', 9, 9, 9, 9}), "version");

    // Модуль просит у нас функцию open из набора env. Не даём.
    check("import", run(build(PLACE, ZERO, "(import \"env\" \"open\" (func))")), "host functions");

    // Модуль честно сказал, что места под буфер нет.
    check("no room", run(build(ZERO, ZERO)), "do not fit");

    // В памяти 131072 байта. Буфер ровно до конца это можно, а на байт дальше уже нет.
    check("buffer at the very end", run(build("i32.const 131064", ZERO)), "");
    check("buffer is one byte too far", run(build("i32.const 131065", ZERO)), "outside");

    // -1 без знака это 4294967295. Ловит ошибку, если сумму посчитать в 32 битах.
    check("buffer is huge", run(build("i32.const -1", ZERO)), "outside");

    // То же с текстом: на байт дальше конца, огромный номер и огромная длина.
    check("text is one byte too far", run(build(PLACE, "local.get 0 i32.const 131071 i32.store i32.const 2")), "outside");
    check("text is huge", run(build(PLACE, "local.get 0 i32.const -1 i32.store i32.const 2")), "outside");
    check("text is too long", run(build(PLACE, "local.get 0 i32.const 0 i32.store i32.const -2")), "outside");
    check("NULL text", run(build(PLACE, "i32.const -1")), "NULL");

    // Модуль записал кусок ответа и упал. Этот кусок к нам попасть не должен.
    check("crash after writing", run(build(PLACE, "local.get 0 i32.const 7 i32.store8 unreachable")), "crashed");

    // Модуль читает по номеру 4294967288, далеко за своей памятью. Wasmtime обязан его остановить.
    check("reads outside", run(build(PLACE, "i32.const -8 i32.load")), "left its own memory");

    // Вечный цикл в каждом месте, где работает чужой код: в run, в alloc и в start.
    // $s это функция, а (start $s) просит запустить её сразу при создании экземпляра.
    check("endless loop", run(build(PLACE, "(loop br 0) unreachable")), "too long");
    check("endless loop in alloc", run(build("(loop br 0) unreachable", ZERO)), "too long");
    check("endless loop in start", run(build(PLACE, ZERO, "(func $s (loop br 0)) (start $s)")), "too long");

    // Инструкций мало, но каждая заливает 128 КиБ. Проверяет, что топливо считает и такую работу.
    check("endless memory.fill", run(build(PLACE,
        "(loop i32.const 0 i32.const 1 i32.const 131072 memory.fill br 0) unreachable")), "too long");

    // Модуль просит ещё 300 страниц, это 19 МиБ, больше MAX_MEMORY. memory.grow обязан вернуть -1.
    // Если вернулось что-то другое (i32.ne это "не равно"), модуль падает, и проверка не проходит.
    check("cannot take too much memory", run(build(PLACE,
        "i32.const 300 memory.grow i32.const -1 i32.ne if unreachable end i32.const 0")), "");

#ifndef _WIN32
    // Стек потока 256 КиБ, а модулю можно 1 МиБ. Рекурсия работает, только если стек у модуля правда свой.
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
