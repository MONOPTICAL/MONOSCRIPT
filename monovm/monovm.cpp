#include "monovm.h"
#include <cstring>   // memcpy, strlen
#include <exception> // std::exception_ptr
#include <new>       // std::bad_alloc
#ifndef _WIN32
#include <sys/mman.h> // mprotect
#include <unistd.h>   // sysconf
#endif

// minicoro переключает стеки: https://github.com/edubart/minicoro, коммит 02dad0f, код не менялся.
// VMEM: память под стек берётся через mmap, и система выдаёт её только там, где до неё дотронулись.
#define MINICORO_IMPL
#define MCO_USE_VMEM_ALLOCATOR
#define MCO_NO_DEBUG
#include "minicoro.h"

// Читать лучше с runModule: там весь вызов по шагам. Всё, что выше неё, это помощники.

// ----------------------------------------------------------------------------
// Ошибки
// ----------------------------------------------------------------------------

// Почти каждая функция Wasmtime возвращает указатель на ошибку. nullptr значит "всё хорошо".
// Бед бывает два вида:
//   error  вызвать не получилось (кривой модуль, не те аргументы). Код модуля мог даже не начаться
//   trap   модуль начал работать и упал (вышел за свою память, съел всё топливо)
//
// Эта функция принимает оба указателя, превращает беду в текст и освобождает память.
// Возвращает true, если беда была. Поэтому дальше везде пишем: if (failed(...)) return;
static bool failed(wasmtime_error_t* error, wasm_trap_t* trap, std::string& text) {
    // Оба пустые: беды нет, освобождать нечего.
    if (error == nullptr && trap == nullptr) return false;

    if (trap != nullptr) {
        // У падения обычно есть код причины. Заводим переменную, куда Wasmtime его запишет.
        wasmtime_trap_code_t code = 0;

        // Текст на случай, если причина нам не знакома.
        text = "module crashed";

        // Вернёт true, если код причины есть, и положит его в code.
        if (wasmtime_trap_code(trap, &code)) {
            // Кончилось топливо: скорее всего, вечный цикл.
            if (code == WASMTIME_TRAP_CODE_OUT_OF_FUEL)          text = "module worked for too long";
            // Слишком глубокая рекурсия, упёрлись в MAX_STACK.
            if (code == WASMTIME_TRAP_CODE_STACK_OVERFLOW)       text = "module ran out of stack";
            // Модуль полез мимо своей памяти. До нашей он не дошёл: Wasmtime его остановил.
            if (code == WASMTIME_TRAP_CODE_MEMORY_OUT_OF_BOUNDS) text = "module left its own memory";
        }

        // Объект trap теперь наш, и освободить его обязаны мы. Иначе утечка.
        wasm_trap_delete(trap);
    }

    if (error != nullptr) {
        // wasm_byte_vec_t это сишный "массив байтов": поля data (указатель) и size (длина).
        wasm_byte_vec_t message;

        // Просим у ошибки её текст. Wasmtime сам выделит память и заполнит message.
        wasmtime_error_message(error, &message);

        // Копируем текст к себе. Длину передаём явно: нуля в конце у message нет.
        text = std::string(message.data, message.size);

        // Освобождаем и текст, и саму ошибку.
        wasm_byte_vec_delete(&message);
        wasmtime_error_delete(error);
    }
    return true;
}

// ----------------------------------------------------------------------------
// Движок
// ----------------------------------------------------------------------------

wasm_engine_t* vmCreateEngine() {
    // Пустой набор настроек.
    wasm_config_t* config = wasm_config_new();

    // Включить подсчёт топлива. Без этого вечный цикл в модуле повесил бы нас навсегда.
    wasmtime_config_consume_fuel_set(config, true);

    // Сколько стека может занять код модуля. Глубже этого будет trap, а не падение программы.
    wasmtime_config_max_wasm_stack_set(config, MAX_STACK);

    // Запретить потоки внутри wasm. Тогда память модуля меняет только он сам и только пока работает.
    // Значит, пока мы читаем ответ, его никто не подменит.
    wasmtime_config_wasm_threads_set(config, false);

    // Запретить 64-битную память. Адреса внутри модуля всегда 32-битные, под это написан наш протокол.
    wasmtime_config_wasm_memory64_set(config, false);

    // Создать движок. Он ЗАБИРАЕТ config себе, поэтому config тут не удаляем:
    // wasm_config_delete после этой строки был бы двойным освобождением.
    return wasm_engine_new_with_config(config);
}

// ----------------------------------------------------------------------------
// Загрузка модуля
// ----------------------------------------------------------------------------

wasmtime_module_t* vmLoad(wasm_engine_t* engine, const std::vector<uint8_t>& wasm, std::string& error) {
    // Компиляция большого файла стоит времени и памяти, поэтому сначала смотрим на размер.
    if (wasm.size() > MAX_WASM) {
        error = "wasm file is too big";
        return nullptr;
    }

    // Сюда Wasmtime положит указатель на готовый модуль.
    wasmtime_module_t* module = nullptr;

    // Проверить, что байты это правильный wasm, и скомпилировать их в машинный код.
    //   engine                    каким движком
    //   wasm.data(), wasm.size()  где лежат байты и сколько их
    //   &module                   куда положить результат
    // Код модуля здесь ещё НЕ запускается. Поэтому trap быть не может, и вторым аргументом
    // в failed идёт nullptr.
    if (failed(wasmtime_module_new(engine, wasm.data(), wasm.size(), &module), nullptr, error))
        return nullptr; // модуль не создан, освобождать нечего

    // Теперь смотрим импорты: что модуль просит у нас. Например, открыть файл или выйти в сеть.
    // Без импортов модуль умеет только считать и менять свою память.
    wasm_importtype_vec_t imports;            // массив: поля data и size
    wasmtime_module_imports(module, &imports); // Wasmtime заполняет его
    size_t importCount = imports.size;         // сколько всего просит
    std::string importName;                    // имя первой просьбы, чтобы показать в ошибке
    if (importCount != 0) {
        // Имя принадлежит массиву imports, поэтому копируем его к себе ДО освобождения.
        const wasm_name_t* name = wasm_importtype_name(imports.data[0]);
        importName = std::string(name->data, name->size);
    }
    wasm_importtype_vec_delete(&imports);      // массив больше не нужен, освобождаем

    // Просит хоть что-то: отказываем.
    if (importCount != 0) {
        error = "module asks for host functions, this is not allowed: " + importName;
        wasmtime_module_delete(module); // модуль уже создан, поэтому перед выходом удаляем
        return nullptr;
    }

    // Всё хорошо. Теперь модулем владеет тот, кто вызвал vmLoad.
    return module;
}

// ----------------------------------------------------------------------------
// Помощники для вызова
// ----------------------------------------------------------------------------

// Находит экспорт по имени и проверяет, что это то, что нам нужно.
//   context   ручка от store
//   instance  запущенный модуль, в котором ищем
//   name      имя, например "memory"
//   kind      чего ждём: WASMTIME_EXTERN_FUNC (функция) или WASMTIME_EXTERN_MEMORY (память)
//   found     сюда попадёт найденное
//   error     сюда попадёт причина, если не нашли
static bool findExport(wasmtime_context_t* context, wasmtime_instance_t* instance, const char* name,
                       wasmtime_extern_kind_t kind, wasmtime_extern_t* found, std::string& error) {
    // Вернёт true, если экспорт с таким именем есть, и заполнит found.
    // Имя передаётся вместе с длиной, поэтому рядом strlen(name).
    if (wasmtime_instance_export_get(context, instance, name, strlen(name), found)) {
        // wasmtime_extern_t это "что-то одно из": found->kind говорит, что именно там лежит.
        // Модуль мог назвать словом "memory" функцию, поэтому одного имени мало.
        if (found->kind == kind) return true;

        // Имя то, а вид не тот. Освобождаем найденное.
        wasmtime_extern_delete(found);
    }

    // Сюда попадаем и когда экспорта нет, и когда он не того вида.
    error = std::string("module has no proper export ") + name;
    return false;
}

// Вызывает функцию модуля, которая возвращает i32.
//   function  какую функцию
//   args      массив аргументов (nullptr, если их нет)
//   argCount  сколько аргументов
//   answer    сюда попадёт то, что вернула функция
//   error     сюда попадёт причина, если не вышло
static bool callFunction(wasmtime_context_t* context, const wasmtime_func_t* function,
                         const wasmtime_val_t* args, size_t argCount, int32_t& answer, std::string& error) {
    // Место под ответ. wasmtime_val_t это значение wasm: поле kind говорит тип, поле of хранит само число.
    wasmtime_val_t value;

    // Место под падение. nullptr: пока не упали.
    wasm_trap_t* trap = nullptr;

    // ВОТ ТУТ начинает работать чужой код. Управление вернётся, когда функция закончит или упадёт.
    //   args, argCount  что передаём
    //   &value, 1       куда положить ответ, и что ждём ровно один
    //   &trap           сюда попадёт падение, если оно случится
    // Если у настоящей функции другое число или другие типы аргументов, Wasmtime ничего
    // не запустит и вернёт ошибку. Поэтому отдельно сигнатуру мы не проверяем.
    wasmtime_error_t* problem = wasmtime_func_call(context, function, args, argCount, &value, 1, &trap);
    if (failed(problem, trap, error)) return false;

    // Количество ответов Wasmtime проверил, а тип проверяем сами: вдруг функция вернула float.
    if (value.kind != WASMTIME_I32) {
        error = "module function must return i32";
        return false;
    }

    // Достаём число из value.
    answer = value.of.i32;
    return true;
}

// Даёт настоящий адрес куска памяти модуля, или nullptr, если кусок не помещается.
//
// start это НЕ адрес, а номер байта внутри памяти модуля. Его назвал сам модуль,
// поэтому верить ему нельзя: сначала проверяем, потом складываем.
//
// Пример: память модуля лежит у нас по адресу 0x7f0000000000, start = 100.
// Тогда кусок лежит по адресу 0x7f0000000000 + 100.
static uint8_t* addressOf(wasmtime_context_t* context, const wasmtime_memory_t* memory, uint32_t start, uint32_t length) {
    // Считаем в 64 битах. В 32 битах сумма могла бы переполниться и стать маленькой, и проверка пропустила бы её.
    if (uint64_t(start) + length > wasmtime_memory_data_size(context, memory)) return nullptr;

    // Где память модуля начинается у нас. Это обычный указатель, по нему можно читать и писать.
    return wasmtime_memory_data(context, memory) + start;
}

// ----------------------------------------------------------------------------
// Сам вызов
// ----------------------------------------------------------------------------

// Весь вызов по шагам. Store создаёт и освобождает vmCall ниже, поэтому тут при любой
// ошибке можно просто выйти: память модуля и экземпляр удалятся вместе со store.
// result.ok изначально false, true он станет только в самом конце.
static void runModule(wasmtime_context_t* context, const wasmtime_module_t* module,
                      uint8_t* buffer, uint32_t size, const std::string& function, VmResult& result) {
    // ---- 1. Создаём экземпляр: из кода получается запущенный модуль со своей чистой памятью.

    wasmtime_instance_t instance; // сюда попадёт экземпляр
    wasm_trap_t* trap = nullptr;  // сюда попадёт падение, если оно случится

    // nullptr, 0 это список импортов и его длина: мы не даём модулю ничего.
    // Падение возможно уже здесь: у модуля бывает функция start, она запускается сама
    // при создании. Топливо к этому моменту уже ограничено, так что повесить нас она не может.
    wasmtime_error_t* problem = wasmtime_instance_new(context, module, nullptr, 0, &instance, &trap);
    if (failed(problem, trap, result.error)) return;

    // ---- 2. Находим три экспорта по именам.

    wasmtime_extern_t memory, alloc, run;
    if (!findExport(context, &instance, "memory", WASMTIME_EXTERN_MEMORY, &memory, result.error)) return;
    if (!findExport(context, &instance, "mvm_alloc_v2", WASMTIME_EXTERN_FUNC, &alloc, result.error)) return;
    if (!findExport(context, &instance, function.c_str(), WASMTIME_EXTERN_FUNC, &run, result.error)) return;

    // Дальше из них достаём нужное через .of: memory.of.memory это память,
    // alloc.of.func и run.of.func это функции.

    // ---- 3. Просим у модуля место под буфер.

    wasmtime_val_t argument;         // один аргумент для функции wasm
    argument.kind = WASMTIME_I32;    // его тип
    argument.of.i32 = int32_t(size); // те же биты: отдельного беззнакового типа в wasm нет

    int32_t answer = 0;
    if (!callFunction(context, &alloc.of.func, &argument, 1, answer, result.error)) return;
    if (answer == 0) {
        result.error = "plugin arguments do not fit in its memory";
        return;
    }
    const uint32_t start = uint32_t(answer);

    // ---- 4. Копируем буфер: наша память -> память модуля.

    // Превращаем номер байта в настоящий адрес, с проверкой границ.
    uint8_t* address = addressOf(context, &memory.of.memory, start, size);
    if (address == nullptr) {
        result.error = "module buffer is outside of its memory";
        return;
    }
    memcpy(address, buffer, size); // memcpy(куда, откуда, сколько)

    // ---- 5. Запускаем работу. Передаём только номер байта: сам буфер уже лежит в модуле.

    argument.of.i32 = answer;
    int32_t textAnswer = 0; // сюда попадёт длина текста
    if (!callFunction(context, &run.of.func, &argument, 1, textAnswer, result.error)) return;
    if (textAnswer == -1) {
        result.error = "plugin returned NULL instead of a string";
        return;
    }

    // ---- 6. Забираем результат: память модуля -> наша память.

    // Адрес берём ЗАНОВО. Пока модуль работал, он мог увеличить свою память (memory.grow),
    // и она могла переехать в другое место. Старый address теперь может указывать в никуда.
    // А номер байта start остался верным: внутри памяти модуля ничего не сдвинулось.
    // Проверять границы второй раз не надо: уменьшаться память wasm не умеет.
    address = addressOf(context, &memory.of.memory, start, size);

    if (textAnswer != 0) {
        const uint32_t length = uint32_t(textAnswer);
        uint32_t textStart;
        memcpy(&textStart, address, sizeof textStart); // где текст, модуль написал в начале буфера

        // И место, и длину назвал модуль, верить им нельзя.
        const uint8_t* text = addressOf(context, &memory.of.memory, textStart, length);
        if (text == nullptr) {
            result.error = "module answer is outside of its memory";
            return;
        }
        result.text.assign(reinterpret_cast<const char*>(text), length);
    }

    // Буфер меняем последним: до этой строки любая ошибка оставляет его как был.
    memcpy(buffer, address, size);
    result.ok = true;
}

static VmResult callOnThisStack(wasm_engine_t* engine, const wasmtime_module_t* module, uint8_t* buffer, uint32_t size,
                                const std::string& function, int64_t maxMemory) {
    VmResult result; // ok == false, пока не доказано обратное

    // Новая коробка на каждый вызов. В ней появятся экземпляр и его память.
    // Поэтому модуль ничего не помнит с прошлого раза и не может ничего испортить следующему.
    // Два nullptr: к store можно прицепить свои данные и функцию их очистки, нам это не нужно.
    wasmtime_store_t* store = wasmtime_store_new(engine, nullptr, nullptr);

    // Ручка от коробки. Отдельно её освобождать не надо, она часть store.
    wasmtime_context_t* context = wasmtime_store_context(store);

    // Сколько всего модулю можно. Аргументы по порядку:
    //   maxMemory   байт памяти
    //   10000       элементов в таблице (таблица это список функций, нужна для вызова по указателю)
    //   1           экземпляр
    //   1           таблица
    //   1           память
    // Лимиты ставим ДО создания экземпляра: на уже созданное они не действуют.
    wasmtime_store_limiter(store, maxMemory, 10000, 1, 1, 1);

    // Заливаем топливо. У новой коробки его 0, и без этой строки модуль упал бы сразу.
    // Запас один на весь вызов: на создание, выделение буфера и саму работу.
    // Если залить получилось, выполняем шесть шагов.
    if (!failed(wasmtime_context_set_fuel(context, MAX_WORK), nullptr, result.error))
        runModule(context, module, buffer, size, function, result);

    // Выбрасываем коробку: память модуля исчезает здесь, и при удаче, и при ошибке.
    // result.text остаётся живым, потому что это наша копия.
    wasmtime_store_delete(store);
    return result;
}

// ----------------------------------------------------------------------------
// Отдельный стек
// ----------------------------------------------------------------------------

// Одна работа для чужого стека: что вызвать и куда положить ответ.
struct Job {
    wasm_engine_t* engine;
    const wasmtime_module_t* module;
    uint8_t* buffer;
    uint32_t size;
    const std::string& function;
    int64_t maxMemory;
    VmResult result;
    std::exception_ptr exception; // исключение не может перелететь с одного стека на другой, несём его сами
};

// Стек, на котором работают модули. У каждого потока он свой: создаётся при первом вызове
// и освобождается вместе с потоком. Создавать его на каждый вызов было бы дорого.
struct ModuleStack {
    mco_coro* coroutine = nullptr;
    Job* job = nullptr;

    // Живёт на отдельном стеке: сделать работу, вернуться на обычный стек, ждать следующую.
    static void loop(mco_coro* self) {
        auto* stack = static_cast<ModuleStack*>(mco_get_user_data(self));
        for (;;) {
            Job& job = *stack->job;
            try {
                job.result = callOnThisStack(job.engine, job.module, job.buffer, job.size, job.function, job.maxMemory);
            } catch (...) {
                job.exception = std::current_exception();
            }
            mco_yield(self);
        }
    }

    void run(Job& next) {
        if (coroutine == nullptr) {
            mco_desc settings = mco_desc_init(loop, MAX_STACK + STACK_SPARE);
            settings.user_data = this;
            if (mco_create(&coroutine, &settings) != MCO_SUCCESS) {
                coroutine = nullptr;
                throw std::bad_alloc();
            }
#ifndef _WIN32
            // Последняя страница стека закрыта. Если лимит Wasmtime вдруг не сработает,
            // программа упадёт сразу, а не испортит соседнюю память.
            const size_t page = size_t(sysconf(_SC_PAGESIZE));
            const size_t bottom = (reinterpret_cast<size_t>(coroutine->stack_base) + page - 1) / page * page;
            if (mprotect(reinterpret_cast<void*>(bottom), page, PROT_NONE) != 0) {
                mco_destroy(coroutine);
                coroutine = nullptr;
                throw std::bad_alloc();
            }
#endif
        }
        job = &next;
        if (mco_resume(coroutine) != MCO_SUCCESS) throw std::bad_alloc();
        job = nullptr;
        if (next.exception) std::rethrow_exception(next.exception);
    }

    ~ModuleStack() { if (coroutine != nullptr) mco_destroy(coroutine); }
};

VmResult vmCall(wasm_engine_t* engine, const wasmtime_module_t* module, uint8_t* buffer, uint32_t size,
                const std::string& function, int64_t maxMemory) {
    static thread_local ModuleStack stack;
    Job job{engine, module, buffer, size, function, maxMemory, {}, nullptr};
    stack.run(job);
    return std::move(job.result);
}
