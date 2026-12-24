module mono.std.core.abi;

// Как объекты языка лежат в памяти. Раскладка совпадает с кодгеном (CodeGenContext::getArrayStruct):
// функция на D, которая принимает или возвращает array<T>, работает с этим заголовком
// Explicit per-call panic channel; no process-wide or thread-local error state.
// LLVM layout: { i8 pending, i32 line, ptr message, ptr stackLimit }.
struct MsPanicContext
{
    /** 
     * Вот эта истеричка передаётся в каждую функцию, и она именно та самая которая отвечает за панику
     * pending - Меняеться с помощью ms_raise, он нужен чтобы программа не вылетала к хуям собачим сразу
     *           А только когда паника обрабатываеться
     * line - Номер строки, на которой произошла паника
     * message - Сообщение о панике
     * stackLimit - Ограничение стека, устанавливается один раз через ms_stack_init, сохраняется при пойманных паниках
     *              Проверяется в каждом entry функции, чтобы не выйти за пределы стека
     * entry:
        %0 = getelementptr inbounds nuw { i8, i32, ptr, ptr }, ptr %panic.context, i32 0, i32 3
        %stack.limit = load ptr, ptr %0, align 8
        %sp = call ptr @llvm.stacksave.p0()
        %1 = icmp ult ptr %sp, %stack.limit
        br i1 %1, label %stack.overflow, label %stack.ok
     * Сначала получаем этот самый истеричный контекст из аргументов функции, обычно это MsPanicContext* panic(ptr %panic.context)
     * Потом получаем лимит стека из этого контекста, и сравниваем его с результатом llvm.stacksave, чтобы понять, не вышли ли мы за пределы стека 
     * llvm.stacksave.p0() - сохраняет указатель текущео стека
     * %1 - Сравнивает указатель текущего стека с лимитом стека оператором ult (unsigned less than)
     * Если %1 истинно, значит произошёл stack overflow потому что указатель текущего стека стал меньше лимита стека
     * Стек растёт вниз в сторону меньших адресов
     * 0x9000 - Начало стека
     * 0x8800 - Свободное место
     * 0x8000 - Лимит стека
     */
    bool pending; 
    int line;
    const(char)* message;
    const(void)* stackLimit;
}

struct MsArray
{
    void* data;
    int length;
    int capacity;
}



extern(C) nothrow @nogc
{
    void* GC_malloc(size_t size);
    void* GC_malloc_atomic(size_t size);
    void* GC_malloc_many(size_t size);
    void GC_generic_malloc_many(size_t size, int kind, void** result);
    alias GC_start_callback_proc = void function() nothrow @nogc;
    void GC_set_start_callback(GC_start_callback_proc);
}

// Быстрое выделение мелких объектов: свои списки свободных блоков по размеру, как gc_inline.h.
// Блоки берутся у Boehm пачкой (GC_malloc_many), дальше выделение это снять голову списка, без вызова в libgc.
// Списки общие на программу, поэтому работают только пока поток один. После ms_enter_threaded
// всё идёт напрямую в Boehm: у него свои списки на каждый поток (замер: на 4 потоках общие списки падают).
// shortcut: в многопоточной программе мелкие объекты выделяются ~на 24% медленнее, свои списки на поток вернут скорость
private enum GC_I_PTRFREE = 0;
private enum SMALL_GRANULE = 16;
private enum SMALL_LISTS = 17; // 1..16 гранул: объекты до 256 байт

private __gshared void*[SMALL_LISTS] smallNormal; // в объектах есть ссылки, память обнулена
private __gshared void*[SMALL_LISTS] smallAtomic; // без ссылок, память не обнулена

// Перед каждой сборкой списки сбрасываем: блок без ссылок в нашем списке сборщик не видит
// и мог бы отдать второй раз. Брошенные блоки он просто соберёт
private extern(C) void ms_drop_small_lists() nothrow @nogc
{
    smallNormal[] = null;
    smallAtomic[] = null;
}

void installSmallAllocator() nothrow @nogc
{
    GC_set_start_callback(&ms_drop_small_lists);
}

// Меняется только в единственном потоке до создания второго: pthread_create сам даёт новому потоку увидеть true
private __gshared bool threaded;

// Зовётся перед созданием первого потока, пока поток один. Повторный вызов ничего не делает
extern(C) void ms_enter_threaded() nothrow @nogc
{
    if (threaded) return;
    threaded = true;
    ms_drop_small_lists();
}

extern(C) void* ms_alloc(size_t size) nothrow @nogc
{
    const size_t index = (size + SMALL_GRANULE - 1) / SMALL_GRANULE;
    if (threaded || index == 0 || index >= SMALL_LISTS) return GC_malloc(size);
    void* head = smallNormal[index];
    if (head is null)
    {
        head = GC_malloc_many(index * SMALL_GRANULE); // может запустить сборку, она сбросит списки
        if (head is null) return GC_malloc(size);     // нехватку памяти пусть обработает обычный путь
    }
    smallNormal[index] = *cast(void**) head;
    *cast(void**) head = null; // первое слово было ссылкой на следующий, остальное уже обнулено
    return head;
}

extern(C) void* ms_alloc_atomic(size_t size) nothrow @nogc
{
    const size_t index = (size + SMALL_GRANULE - 1) / SMALL_GRANULE;
    if (threaded || index == 0 || index >= SMALL_LISTS) return GC_malloc_atomic(size);
    void* head = smallAtomic[index];
    if (head is null)
    {
        GC_generic_malloc_many(index * SMALL_GRANULE, GC_I_PTRFREE, &head);
        if (head is null) return GC_malloc_atomic(size);
    }
    smallAtomic[index] = *cast(void**) head;
    return head;
}

// Новый массив с готовым местом под элементы.
// hasReferences: в элементах есть ссылки, например строки. Такую память сборщик просматривает, без ссылок нет, и она не обнулена
MsArray* newArray(size_t elementSize, int length, bool hasReferences) nothrow @nogc
{
    auto array = cast(MsArray*) ms_alloc(MsArray.sizeof);
    const size_t bytes = elementSize * length;
    array.data = bytes == 0 ? null
               : hasReferences ? ms_alloc(bytes) : ms_alloc_atomic(bytes);
    array.length = length;
    array.capacity = length;
    return array;
}

// result<T>: функция на D, которая возвращает result<T>, отдаёт указатель на эту структуру.
// Раскладка совпадает с кодгеном (CodeGenContext::getResultStruct). Для result<void> поле value не нужно: используйте MsResultVoid
struct MsResult(T)
{
    bool ok;
    int code;
    const(char)* error;
    T value;
}

struct MsResultVoid
{
    bool ok;
    int code;
    const(char)* error;
}

MsResult!T* resultOk(T)(T value) nothrow @nogc
{
    auto result = cast(MsResult!T*) ms_alloc(MsResult!T.sizeof);
    result.ok = true;
    result.error = stringFromCString("");
    result.value = value;
    return result;
}

MsResult!T* resultErr(T)(int code, const(char)* message) nothrow @nogc
{
    auto result = cast(MsResult!T*) ms_alloc(MsResult!T.sizeof);
    result.ok = false;
    result.code = code;
    result.error = stringFromCString(message);
    return result;
}

MsResultVoid* resultVoidOk() nothrow @nogc
{
    auto result = cast(MsResultVoid*) ms_alloc(MsResultVoid.sizeof);
    result.ok = true;
    result.error = stringFromCString("");
    return result;
}

MsResultVoid* resultVoidErr(int code, const(char)* message) nothrow @nogc
{
    auto result = cast(MsResultVoid*) ms_alloc(MsResultVoid.sizeof);
    result.ok = false;
    result.code = code;
    result.error = stringFromCString(message);
    return result;
}

// A language string points to bytes following a u64 length. The trailing NUL
// preserves interoperability with libc; embedded NUL bytes are rejected.
char* newString(size_t length, MsPanicContext* panic = null) nothrow @nogc
{
    import mono.std.core.rt : ms_raise;
    if (length > int.max) { ms_raise("string is too long", 0, panic); return null; }
    auto allocation = cast(ulong*) ms_alloc_atomic(ulong.sizeof + length + 1);
    *allocation = length;
    auto data = cast(char*) (allocation + 1);
    data[length] = 0;
    return data;
}

char* stringFromBytes(const char* bytes, size_t length, MsPanicContext* panic = null) nothrow @nogc
{
    import core.stdc.string : memcpy, memchr;
    import mono.std.core.rt : ms_raise;
    if (length && memchr(bytes, 0, length) !is null)
        { ms_raise("strings cannot contain a NUL byte", 0, panic); return null; }
    auto data = newString(length, panic);
    if (data is null) return null;
    if (length) memcpy(data, bytes, length);
    return data;
}

char* stringFromCString(const char* text, MsPanicContext* panic = null) nothrow @nogc
{
    import core.stdc.string : strlen;
    return stringFromBytes(text, strlen(text), panic);
}
