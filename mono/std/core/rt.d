module mono.std.core.rt;

import core.stdc.stdio : fflush, fprintf, snprintf, stderr, stdout;
import core.stdc.stdlib : exit, getenv;
import mono.std.core.abi : MsArray, MsPanicContext, MsResultVoid, stringFromCString;
version (Windows)
    private extern(C) nothrow @nogc int _isatty(int fd);
else
    import core.sys.posix.unistd : _isatty = isatty;

extern(C) nothrow @nogc
{
    alias GC_oom_func = void* function(size_t);

    void GC_init();
    void GC_gcollect();
    void GC_set_oom_fn(GC_oom_func);
    void GC_set_free_space_divisor(size_t divisor);
}

// Код выхода при ошибке выполнения: программа может сама вернуть 1, с ним не спутать
enum PANIC_EXIT_CODE = 101;
// Коды ошибок
enum CODE
{
    INVALID = 1, // Invalid argument
    OUT_OF_RANGE = 2, // Value out of range
    NOT_FOUND = 3, // Item not found
    PERMISSION_DENIED = 4, // Permission denied
    EXITS = 5, // Program exits
    IO_ERROR = 6, // Input/output error
    EOF = 7, // End of file
    TIMEOUT = 8, // Operation timed out
    ALREADY_EXISTS = 9,
    NOT_DIRECTORY = 10,
    IS_DIRECTORY = 11,
    DIRECTORY_NOT_EMPTY = 12,
    NO_SPACE = 13
}

// line = 0 значит, что строка неизвестна
extern(C) void ms_panic(const char* message, int line) nothrow @nogc
{
    // То что делает ms_panic, это допечатывает что программа не допиздела, и просто делает exit() с кодом 101(PANIC_EXIT_CODE)
    fflush(stdout);
    const bool color = _isatty(2) && getenv("NO_COLOR") is null;
    fprintf(stderr, "%sRuntime Error%s: %s", color ? "\033[1;31m".ptr : "".ptr, color ? "\033[0m".ptr : "".ptr, message);
    if (line > 0)
        fprintf(stderr, " at line %d", line);
    fprintf(stderr, "\n");
    exit(PANIC_EXIT_CODE);
}

// Panic and raise functions for error handling
extern(C) void panic(const char* message, MsPanicContext* panic) nothrow @nogc
{
    if (panic is null) { ms_panic(message, 0); return; }
    if (panic.pending) { ms_panic("internal: panic called while another one is pending", 0); return; }
    panic.message = stringFromCString(message);
    panic.line = 0;
    panic.pending = true;
}


// Функция которая поднимает панику с указанным сообщением и контекстом, но не завершает программу сразу.
extern(C) void ms_raise(const char* message, int line, MsPanicContext* panic) nothrow @nogc
{
    if (panic is null) { ms_panic(message, line); return; } // Если контекст паники не передан, вызываем ms_panic сразу, потому что контекст передаётся в каждуб функцию
    if (panic.pending) { ms_panic("internal: panic raised while another one is pending", line); return; } // Если есть уже паника в ожидании, то вызываем сразу панику чтобы не про3бать её
    
    // А если н1хуя из верхнего не выполняется, то просто делаем текущий контекст паники 'ожидающим' чтобы его в следующем raise можно было обработать
    panic.message = stringFromCString(message);
    panic.line = line;
    panic.pending = true;
}

extern(C) void ms_panic_index(long index, int length, int line, MsPanicContext* panic) nothrow @nogc
{
    char[64] message;
    snprintf(message.ptr, message.length, "index %lld out of bounds (len %d)", index, length);
    ms_raise(message.ptr, line, panic);
}

extern(C) int ms_str_len(const char* text) nothrow @nogc
{
    return cast(int) *(cast(const ulong*) text - 1);
}

// Length metadata makes both len(s) and checked s[i] constant time.
extern(C) const(char)* ms_str_at(const char* text, long index, int line, MsPanicContext* panic) nothrow @nogc
{
    const int length = ms_str_len(text);
    if (index < 0 || index >= length) { ms_panic_index(index, length, line, panic); return null; }
    return text + index;
}

// ABI для ранее собранных программ: старый push запрашивал место под один элемент.
extern(C) void ms_array_reserve(MsArray* array, size_t elementSize, int hasReferences) nothrow @nogc
{
    ms_array_ensure(array, cast(long)array.length + 1, elementSize, hasReferences, 0, null);
}

// Считаем в long: и length + 1, и удвоение capacity могут выйти за пределы int.
extern(C) void ms_array_ensure(MsArray* array, long requested, size_t elementSize,
                               int hasReferences, int line, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memcpy, memset;
    if (requested < 0 || requested > int.max) {
        ms_raise("array capacity out of range", line, panic);
        return;
    }
    if (requested <= array.capacity) return;
    long capacity = array.capacity < 4 ? 4L : 2L * array.capacity;
    if (capacity > int.max) capacity = int.max;
    if (capacity < requested) capacity = requested;
    if (capacity > size_t.max / elementSize) {
        ms_raise("array allocation overflow", line, panic);
        return;
    }
    void* data = allocate(cast(size_t)capacity * elementSize, hasReferences != 0);
    if (array.length > 0) {
        memcpy(data, array.data, array.length * elementSize);
        // Старый буфер может быть частью самого заголовка и остаться доступным GC.
        if (hasReferences) memset(array.data, 0, array.length * elementSize);
    }
    array.data = data;
    array.capacity = cast(int)capacity;
}

extern(C) MsArray* ms_array_make(int length, int capacity, size_t elementSize,
                                 int hasReferences, int line, MsPanicContext* panic) nothrow @nogc
{
    import mono.std.core.abi : newArray;
    if (length < 0 || capacity < length) {
        ms_raise("make requires 0 <= length <= capacity", line, panic);
        return null;
    }
    if (capacity > size_t.max / elementSize) {
        ms_raise("array allocation overflow", line, panic);
        return null;
    }
    auto array = newArray(elementSize, capacity, hasReferences != 0);
    array.length = 0; // resize заполняет только видимую часть
    return array;
}

extern(C) void ms_array_resize(MsArray* array, int length, size_t elementSize,
                               int hasReferences, int line, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memset;
    if (length < 0) {
        ms_raise("resize requires a non-negative length", line, panic);
        return;
    }
    if (length > array.capacity) {
        ms_array_ensure(array, length, elementSize, hasReferences, line, panic);
        if (panic.pending) return;
    }
    if (length < array.length) {
        if (hasReferences) memset(array.data + length * elementSize, 0, (array.length - length) * elementSize);
    } else if (length > array.length) {
        // Для ссылок кодген создаёт каждый объект отдельно и сам увеличивает length.
        if (hasReferences) return;
        memset(array.data + array.length * elementSize, 0, (length - array.length) * elementSize);
    }
    array.length = length;
}

extern(C) void ms_panic_result(const char* error, int line, MsPanicContext* panic) nothrow @nogc
{
    char[512] message;
    snprintf(message.ptr, message.length, "result has no value: %s", error);
    ms_raise(message.ptr, line, panic);
}

private extern(C) void* ms_out_of_memory(size_t) nothrow @nogc
{
    ms_panic("out of memory", 0);
    return null;
}

extern(C) void ms_http_init() nothrow @nogc;

// Первое, что делает программа: и через JIT, и в собранном файле
extern(C) void ms_rt_init() nothrow @nogc
{
    GC_init(); // Иницилизирую гарбидж спортика 
    GC_set_oom_fn(&ms_out_of_memory); // Когда пизда памяти то вызывается ms_out_of_memory
                                      // Который в свою очередь просто паникует и возвращает null
    tuneHeap();
    import mono.std.core.abi : installSmallAllocator;
    installSmallAllocator();
    ms_http_init();
    seedHash();
}

// Boehm по умолчанию собирает, как только выделено больше трети кучи (делитель 3).
// Программы, которые плодят много короткоживущих объектов при большом живом наборе,
// тогда по сто раз заново размечают одни и те же живые данные: bintree делал 131 сборку.
// Делитель 1 — сборка, когда выделено столько же, сколько вся куча, примерно как GOGC=100 в Go.
// Стартовую кучу не раздуваем: на маленьком живом наборе большая куча только хуже,
// аллокации уходят из кэша и RSS растёт у всех программ (замер: strings 3M -> 72M RSS)
private void tuneHeap() nothrow @nogc
{
    import core.stdc.stdlib : getenv;

    // Переменную окружения Boehm сам читает в GC_init, если её задали, не перебиваем
    if (getenv("GC_FREE_SPACE_DIVISOR") is null)
        GC_set_free_space_divisor(FREE_SPACE_DIVISOR);
}

enum size_t FREE_SPACE_DIVISOR = 1;

// Room left for ms_raise and the GC after the limit is hit.
enum STACK_RESERVE = 256 * 1024;

version (Windows)
{
    // Windows 8+. Нижняя граница это конец зарезервированного стека, а не уже выделенных страниц:
    // стек растёт через guard-страницу до неё, так что предел честный
    private extern(Windows) nothrow @nogc void GetCurrentThreadStackLimits(size_t* low, size_t* high);

    // Function prologues compare the stack pointer with stackLimit, so deep recursion becomes a panic.
    extern(C) void ms_stack_init(MsPanicContext* panic) nothrow @nogc
    {
        size_t low, high;
        GetCurrentThreadStackLimits(&low, &high);
        if (high - low > 2 * STACK_RESERVE)
            panic.stackLimit = cast(char*) low + STACK_RESERVE;
    }
}
else
{
    private extern(C) nothrow @nogc
    {
        import core.sys.posix.sys.types : pthread_t, pthread_attr_t;
        pthread_t pthread_self();
        int pthread_getattr_np(pthread_t, pthread_attr_t*);
        int pthread_attr_getstack(const pthread_attr_t*, void**, size_t*);
        int pthread_attr_destroy(pthread_attr_t*);
    }

    // Function prologues compare the stack pointer with stackLimit, so deep recursion becomes a panic.
    // shortcut: glibc-only (pthread_getattr_np); on failure the limit stays null and the check is off.
    // Предел текущего потока, у каждого потока свой. Для главного потока glibc читает /proc/self/maps,
    // а callback из C приходит сюда на каждый вызов: qsort зовёт сравнение сотни тысяч раз
    private const(void)* threadStackLimit;

    extern(C) void ms_stack_init(MsPanicContext* panic) nothrow @nogc
    {
        if (threadStackLimit !is null) { panic.stackLimit = threadStackLimit; return; }
        pthread_attr_t attr; // атрибуты текущего потока: там размер и начало его стека
        if (pthread_getattr_np(pthread_self(), &attr) != 0) return; // не смогли получить, проверка выключена

        void* low;
        size_t size;
        if (pthread_attr_getstack(&attr, &low, &size) == 0 && size > 2 * STACK_RESERVE)
            panic.stackLimit = threadStackLimit = cast(char*) low + STACK_RESERVE;
        pthread_attr_destroy(&attr);
    }
}

extern(C) void gc_collect() nothrow @nogc
{
    GC_gcollect();
}

// --- map ---
// Массив пар в порядке вставки и индекс для поиска. Ключ и значение лежат в ячейках по 8 байт,
// кодген читает и пишет в них нужный тип прямо по адресу

import core.stdc.string : memcpy, memset, strcmp;

extern(C) nothrow @nogc
{
    void* GC_malloc(size_t size);
    void* GC_malloc_atomic(size_t size);
}

private struct MapEntry
{
    ulong key;
    ulong value;
    uint hash;
    int live;
}

private struct MsMap
{
    MapEntry* entries;
    int* index;       // Номер пары, EMPTY или DELETED
    int used;         // Сколько пар занято, вместе с удалёнными
    int capacity;
    int count;        // Сколько живых пар
    int indexSize;    // Степень двойки
    int version_;     // Меняется, когда меняется набор ключей
    int keyIsString;
    int hasReferences; // Иначе память пар сборщику просматривать незачем
}

private enum EMPTY = -1;
private enum DELETED = -2;

private void* allocate(size_t size, bool hasReferences) nothrow @nogc
{
    import mono.std.core.abi : ms_alloc, ms_alloc_atomic;
    return hasReferences ? ms_alloc(size) : ms_alloc_atomic(size);
}

// Секрет хеша, новый в каждом запуске. Без него ключи с одинаковым хешем можно подобрать заранее,
// и map из чужих данных (JSON, запрос из сети) из быстрой становится квадратичной.
// Порядок обхода от хеша не зависит: пары лежат в порядке вставки
private __gshared ulong[3] hashSecret = [0x9E3779B97F4A7C15, 0xD6E8FEB86659FD93, 0xA0761D6478BD642F];

version (Windows)
    private extern(C) int rand_s(uint* value) nothrow @nogc;
else
    private extern(C) ptrdiff_t getrandom(void* buffer, size_t size, uint flags) nothrow @nogc;

// Один раз на процесс: в REPL ms_rt_init зовёт каждая строка, а map живут между ними
private void seedHash() nothrow @nogc
{
    __gshared bool seeded;
    if (seeded) return;
    seeded = true;

    ulong[3] random;
    version (Windows)
    {
        foreach (ref part; (cast(uint*) random.ptr)[0 .. 6])
            if (rand_s(&part) != 0) return; // Системе нечего дать: остаётся секрет по умолчанию
    }
    else if (getrandom(random.ptr, random.sizeof, 1 /* GRND_NONBLOCK */) != random.sizeof) return;
    foreach (i; 0 .. random.length) hashSecret[i] = random[i] | 1; // чётный множитель терял бы биты
}

// Обе половины 128-битного произведения. Старшая зависит от всех битов обоих чисел
private ulong mix(ulong a, ulong b) nothrow @nogc
{
    const ulong a0 = cast(uint) a, a1 = a >> 32, b0 = cast(uint) b, b1 = b >> 32;
    const ulong low = a0 * b0;
    const ulong middle = a1 * b0 + (low >> 32);
    const ulong other = a0 * b1 + cast(uint) middle;
    return (a * b) ^ (a1 * b1 + (middle >> 32) + (other >> 32));
}

// Два умножения на секрет. После одного при неудачном секрете ключи вида i * 4096 ложатся кучно
private uint finishHash(ulong word) nothrow @nogc
{
    word ^= word >> 32; // Умножение несёт биты только вверх: без сдвига ключи i << 51 различались бы слабо
    word *= hashSecret[1];
    word ^= word >> 32;
    word *= hashSecret[2];
    return cast(uint) (word ^ (word >> 32));
}

private uint hashKey(const MsMap* map, ulong key) nothrow @nogc
{
    if (!map.keyIsString) return finishHash(key ^ hashSecret[0]);

    // По содержимому, по 8 байт: "a" + "b" должно найти ключ "ab". Длина строки (u64) лежит перед её байтами,
    // поэтому последние 8 байт можно прочитать и у короткой строки: спереди к ним добавятся нули из длины
    auto text = cast(const(ubyte)*) key;
    const ulong length = *cast(const(ulong)*) (text - 8);
    ulong hash = hashSecret[0] ^ (length * hashSecret[2]);
    for (ulong at = 0; at + 8 < length; at += 8)
        hash = mix(hash ^ *cast(const(ulong)*) (text + at), hashSecret[1]);
    return finishHash(hash ^ *cast(const(ulong)*) (text + length - 8));
}

private bool sameKey(const MsMap* map, ulong a, ulong b) nothrow @nogc
{
    if (map.keyIsString)
        return strcmp(cast(const char*) a, cast(const char*) b) == 0;
    return a == b;
}

// Позиция в индексе, где лежит ключ. Если ключа нет, вернёт -1
private int findPosition(const MsMap* map, ulong key, uint hash) nothrow @nogc
{
    if (map.indexSize == 0) return -1;

    const uint mask = map.indexSize - 1;
    for (uint position = hash & mask;; position = (position + 1) & mask)
    {
        const int slot = map.index[position];
        if (slot == EMPTY) return -1;
        if (slot != DELETED && map.entries[slot].hash == hash && sameKey(map, map.entries[slot].key, key))
            return position;
    }
}

// Удалённые пары выбрасываются. Индекс вдвое больше числа пар, поэтому в нём всегда есть EMPTY и поиск заканчивается
private void rebuild(MsMap* map) nothrow @nogc
{
    int capacity = map.count * 2 < 8 ? 8 : map.count * 2;
    int indexSize = 16;
    while (indexSize < capacity * 2) indexSize *= 2;

    auto entries = cast(MapEntry*) allocate(capacity * MapEntry.sizeof, map.hasReferences != 0);
    auto index = cast(int*) GC_malloc_atomic(indexSize * int.sizeof);
    memset(index, 0xff, indexSize * int.sizeof); // Все ячейки EMPTY

    int used = 0;
    const uint mask = indexSize - 1;
    for (int i = 0; i < map.used; i++)
    {
        if (!map.entries[i].live) continue;
        entries[used] = map.entries[i];

        uint position = entries[used].hash & mask;
        while (index[position] != EMPTY) position = (position + 1) & mask;
        index[position] = used;
        used++;
    }

    map.entries = entries;
    map.index = index;
    map.used = used;
    map.capacity = capacity;
    map.indexSize = indexSize;
}

extern(C) void* ms_map_new(int keyIsString, int hasReferences) nothrow @nogc
{
    auto map = cast(MsMap*) GC_malloc(MsMap.sizeof);
    map.keyIsString = keyIsString;
    map.hasReferences = hasReferences;
    return map;
}

// Адрес значения. Ключа нет: программа останавливается
extern(C) void* ms_map_get(MsMap* map, ulong key, int line, MsPanicContext* panic) nothrow @nogc
{
    const int position = findPosition(map, key, hashKey(map, key));
    if (position < 0) { ms_raise("key not found", line, panic); return null; }
    return &map.entries[map.index[position]].value;
}

// Адрес значения для записи. Ключа нет: он создаётся
extern(C) void* ms_map_insert(MsMap* map, ulong key) nothrow @nogc
{
    const uint hash = hashKey(map, key);
    const int position = findPosition(map, key, hash);
    if (position >= 0) return &map.entries[map.index[position]].value;

    if (map.used == map.capacity) rebuild(map);

    const int slot = map.used++;
    map.entries[slot] = MapEntry(key, 0, hash, 1);
    map.count++;
    map.version_++;

    // Удалённую ячейку можно занять: ключа в таблице точно нет
    const uint mask = map.indexSize - 1;
    uint free = hash & mask;
    while (map.index[free] >= 0) free = (free + 1) & mask;
    map.index[free] = slot;

    return &map.entries[slot].value;
}

extern(C) int ms_map_has(MsMap* map, ulong key) nothrow @nogc
{
    return findPosition(map, key, hashKey(map, key)) >= 0;
}

extern(C) void ms_map_del(MsMap* map, ulong key, int line, MsPanicContext* panic) nothrow @nogc
{
    const int position = findPosition(map, key, hashKey(map, key));
    if (position < 0) { ms_raise("key not found", line, panic); return; }

    const int slot = map.index[position];
    // Обнуляем, чтобы сборщик не держал удалённые объекты
    map.entries[slot] = MapEntry(0, 0, 0, 0);
    map.index[position] = DELETED;
    map.count--;
    map.version_++;
}

extern(C) int ms_map_len(MsMap* map) nothrow @nogc
{
    return map.count;
}

extern(C) int ms_map_version(MsMap* map) nothrow @nogc
{
    return map.version_;
}

// Следующий ключ в порядке вставки. Вернёт 0, когда ключи кончились
extern(C) int ms_map_next(MsMap* map, int* position, int version_, int line, ulong* key, MsPanicContext* panic) nothrow @nogc
{
    if (map.version_ != version_) { ms_raise("map changed during iteration", line, panic); return 0; }

    while (*position < map.used)
    {
        auto entry = &map.entries[(*position)++];
        if (entry.live)
        {
            *key = entry.key;
            return 1;
        }
    }
    return 0;
}

extern(C) void* ms_map_copy(MsMap* source) nothrow @nogc
{
    auto map = cast(MsMap*) GC_malloc(MsMap.sizeof);
    *map = *source;
    map.version_ = 0;

    if (source.capacity > 0)
    {
        map.entries = cast(MapEntry*) allocate(source.capacity * MapEntry.sizeof, source.hasReferences != 0);
        map.index = cast(int*) GC_malloc_atomic(source.indexSize * int.sizeof);
        memcpy(map.entries, source.entries, source.used * MapEntry.sizeof);
        memcpy(map.index, source.index, source.indexSize * int.sizeof);
    }
    return map;
}

// --- глубокая копия для spawn и send ---
// Кодген даёт на каждый тип две функции: __ms_deep_copy.<тип> делает поверхностную копию и записывает её сюда,
// __ms_deep_fix.<тип> потом заменяет в копии ссылки на старые объекты ссылками на их копии.
// Каждый объект копируется один раз, поэтому цикл (a.next = a) заканчивается, а общий объект остаётся общим.
// Записи обрабатываются по очереди, без рекурсии: длинный список не переполнит стек
alias CopyFix = extern(C) void function(void* copy, CopyState* state) nothrow @nogc;
alias CopyObject = extern(C) void* function(void* source, CopyState* state) nothrow @nogc;

private struct CopyEntry
{
    void* source;
    void* copy;
    CopyFix fix; // null: внутри нет объектов
}

// Живёт на стеке. Размер знает кодген: deepCopySlots в Objects.cpp
struct CopyState
{
    uint count;
    uint capacity;
    CopyEntry* entries; // null, пока хватает few
    uint* index;        // хеш-таблица: номер записи + 1, 0 это пусто
    CopyEntry[8] few;
    const(char)* refused; // почему что-то внутри нельзя отдать другому потоку
}
static assert(CopyState.sizeof == 224);

private CopyEntry* copyEntries(CopyState* state) nothrow @nogc
{
    return state.entries is null ? state.few.ptr : state.entries;
}

private uint copySlot(const CopyState* state, const void* source) nothrow @nogc
{
    const uint mask = state.capacity * 2 - 1;
    uint slot = cast(uint) (((cast(ulong) source >> 4) * 0x9E3779B97F4A7C15UL) >> 32) & mask;
    while (state.index[slot] != 0 && state.entries[state.index[slot] - 1].source !is source)
        slot = (slot + 1) & mask;
    return slot;
}

extern(C) void ms_copy_begin(CopyState* state) nothrow @nogc
{
    state.count = 0;
    state.capacity = state.few.length;
    state.entries = null;
    state.index = null;
    state.refused = null;
}

// Уже сделанная копия или null
extern(C) void* ms_copy_find(CopyState* state, void* source) nothrow @nogc
{
    if (state.entries !is null)
    {
        const uint found = state.index[copySlot(state, source)];
        return found == 0 ? null : state.entries[found - 1].copy;
    }
    foreach (i; 0 .. state.count)
        if (state.few[i].source is source) return state.few[i].copy;
    return null;
}

extern(C) void ms_copy_add(CopyState* state, void* source, void* copy, CopyFix fix) nothrow @nogc
{
    if (state.count == state.capacity)
    {
        if (state.capacity >= 1u << 30) { ms_panic("out of memory", 0); return; }
        state.capacity *= 2;
        auto entries = cast(CopyEntry*) GC_malloc(cast(size_t) state.capacity * CopyEntry.sizeof);
        memcpy(entries, copyEntries(state), state.count * CopyEntry.sizeof);
        state.entries = entries;
        const size_t size = cast(size_t) state.capacity * 2 * uint.sizeof;
        state.index = cast(uint*) GC_malloc_atomic(size);
        memset(state.index, 0, size);
        foreach (i; 0 .. state.count) state.index[copySlot(state, entries[i].source)] = i + 1;
    }
    const uint position = state.count;
    if (state.entries !is null) state.index[copySlot(state, source)] = position + 1;
    copyEntries(state)[position] = CopyEntry(source, copy, fix);
    state.count = position + 1;
}

// Функция внутри копии трогает изменяемую глобальную: копировать там нечего, делить её нельзя
extern(C) void ms_copy_refuse(CopyState* state, const(char)* message) nothrow @nogc
{
    if (state.refused is null) state.refused = message;
}

// fix может добавить новые записи, поэтому count и entries читаются заново на каждом шаге
extern(C) void ms_copy_finish(CopyState* state, int line, MsPanicContext* panic) nothrow @nogc
{
    for (uint i = 0; i < state.count; i++)
    {
        const entry = copyEntries(state)[i];
        if (entry.fix !is null) entry.fix(cast(void*) entry.copy, state);
    }
    state.entries = null; // Стек не должен держать таблицу дольше, чем нужно
    state.index = null;
    if (state.refused !is null) ms_raise(state.refused, line, panic);
}

// Ключи не трогаем: это числа или неизменяемые строки
extern(C) void ms_map_copy_values(MsMap* map, CopyObject copy, CopyState* state) nothrow @nogc
{
    foreach (i; 0 .. map.used)
        if (map.entries[i].live)
            map.entries[i].value = cast(ulong) copy(cast(void*) map.entries[i].value, state);
}

// --- аргументы программы ---
// Старт (__ms_start) получает argc/argv как C main: от ОС в собранном файле, от ms run в JIT.
// Пишутся один раз до кода пользователя, потом только читаются
private __gshared int programArgc;
private __gshared char** programArgv;

extern(C) void ms_rt_set_args(int argc, char** argv) nothrow @nogc
{
    programArgc = argc;
    programArgv = argv;
}

// os.args(): аргументы без имени программы, каждый раз новый массив
extern(C) MsArray* ms_os_args() nothrow @nogc
{
    import mono.std.core.abi : newArray;
    const int count = programArgc > 1 ? programArgc - 1 : 0;
    auto array = newArray((char*).sizeof, count, true);
    foreach (i; 0 .. count)
        (cast(const(char)**) array.data)[i] = stringFromCString(programArgv[i + 1]);
    return array;
}

// ms test: итог одного теста. Провал это паника или result<void> с ошибкой
private __gshared int testsPassed, testsFailed;

extern(C) void ms_test_report(const char* name, MsPanicContext* panic, MsResultVoid* result) nothrow @nogc
{
    fflush(stdout);
    const bool color = _isatty(1) && getenv("NO_COLOR") is null;
    const(char)* red = color ? "\033[1;31m".ptr : "".ptr, green = color ? "\033[32m".ptr : "".ptr, reset = color ? "\033[0m".ptr : "".ptr;

    if (panic.pending)
    {
        testsFailed++;
        fprintf(stdout, "  %sFAIL%s  %s: %s", red, reset, name, panic.message);
        if (panic.line > 0) fprintf(stdout, " (line %d)", panic.line);
        fprintf(stdout, "\n");
        // stackLimit остаётся: его ставит ms_stack_init один раз на всю программу
        panic.pending = false;
        panic.line = 0;
        panic.message = null;
    }
    else if (result !is null && !result.ok)
    {
        testsFailed++;
        fprintf(stdout, "  %sFAIL%s  %s: error %d: %s\n", red, reset, name, result.code, result.error);
    }
    else
    {
        testsPassed++;
        fprintf(stdout, "  %sok%s    %s\n", green, reset, name);
    }
    fflush(stdout);
}

extern(C) int ms_test_summary() nothrow @nogc
{
    fprintf(stdout, "\n%d passed, %d failed\n", testsPassed, testsFailed);
    fflush(stdout);
    return testsFailed > 0 ? 1 : 0;
}
