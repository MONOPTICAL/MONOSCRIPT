module mono.std.core.bytes_native;
import mono.std.core.abi : MsArray, MsPanicContext, MsResult, newArray, newString, resultOk, resultErr;

// Массив из length нулевых байт: одно выделение и memset, без push по элементу.
// Память под байты atomic (сборщик её не просматривает) и не обнулена, поэтому memset обязателен
extern(C) MsArray* ms_bytes_zeroed(int length, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memset;
    import mono.std.core.rt : ms_raise;

    if (length < 0)
    {
        ms_raise("bytes: negative length", 0, panic);
        return null;
    }
    auto array = newArray(1, length, false);
    if (length > 0)
        memset(array.data, 0, length);
    return array;
}

//resize
extern(C) MsArray* ms_bytes_resize(MsArray* array, int newLength, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memset, memcpy;
    import mono.std.core.rt : ms_raise;

    if (newLength < 0)
    {
        ms_raise("bytes: negative new length", 0, panic);
        return null;
    }
    if (newLength == array.length)
        return array;
    auto result = newArray(1, newLength, false);
    if (newLength > 0)
    {
        auto copyLength = newLength < array.length ? newLength : array.length;
        if (copyLength > 0)
            memcpy(result.data, array.data, copyLength);
        if (newLength > array.length)
            memset(result.data + array.length, 0, newLength - array.length);
    }
    return result;
}

// Дописывает src в конец dst на месте. Ёмкость растёт удвоением, как у push,
// поэтому серия дописываний стоит амортизированно O(добавленных байт).
// src может быть самим dst: указатель и длину берём до роста, старый блок держит сборщик
// Место под needed байт: ёмкость растёт удвоением, как у push. false, если уже паника
private bool reserveBytes(MsArray* dst, long needed, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memcpy;
    import mono.std.core.abi : ms_alloc_atomic;
    import mono.std.core.rt : ms_raise;

    if (needed > int.max)
    {
        ms_raise("bytes: length overflow", 0, panic);
        return false;
    }
    if (needed <= dst.capacity)
        return true;
    long capacity = dst.capacity < 4 ? 4 : cast(long) dst.capacity * 2;
    if (capacity < needed) capacity = needed;
    if (capacity > int.max) capacity = int.max;
    void* data = ms_alloc_atomic(cast(size_t) capacity);
    if (dst.length > 0)
        memcpy(data, dst.data, dst.length);
    dst.data = data;
    dst.capacity = cast(int) capacity;
    return true;
}

extern(C) void ms_bytes_append(MsArray* dst, MsArray* src, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memcpy;

    const int added = src.length;
    if (added == 0)
        return;
    const void* from = src.data;
    const long needed = cast(long) dst.length + added;
    if (!reserveBytes(dst, needed, panic))
        return;
    memcpy(dst.data + dst.length, from, added);
    dst.length = cast(int) needed;
}

// Числа: size байт (от 1 до 8) по смещению, bigEndian это сетевой порядок.
// bytes.ms проверяет границы сам и возвращает err, но эти функции можно позвать и напрямую, поэтому здесь паника
private bool checkUint(int length, int offset, int size, MsPanicContext* panic) nothrow @nogc
{
    import mono.std.core.rt : ms_raise;

    if (size >= 1 && size <= 8 && offset >= 0 && offset <= length - size)
        return true;
    ms_raise("bytes: number out of bounds", 0, panic);
    return false;
}

private void storeUint(ubyte* to, int size, ulong value, bool bigEndian) nothrow @nogc
{
    foreach (i; 0 .. size)
    {
        const int index = bigEndian ? size - 1 - i : i;
        to[index] = cast(ubyte) (value >> (8 * i));
    }
}

extern(C) ulong ms_bytes_read_uint(MsArray* array, int offset, int size, bool bigEndian, MsPanicContext* panic) nothrow @nogc
{
    if (!checkUint(array.length, offset, size, panic))
        return 0;
    const ubyte* from = cast(const ubyte*) array.data + offset;
    ulong value = 0;
    foreach (i; 0 .. size)
    {
        const int index = bigEndian ? i : size - 1 - i;
        value = (value << 8) | from[index];
    }
    return value;
}

extern(C) void ms_bytes_write_uint(MsArray* array, int offset, int size, ulong value, bool bigEndian, MsPanicContext* panic) nothrow @nogc
{
    if (!checkUint(array.length, offset, size, panic))
        return;
    storeUint(cast(ubyte*) array.data + offset, size, value, bigEndian);
}

extern(C) void ms_bytes_append_uint(MsArray* dst, int size, ulong value, bool bigEndian, MsPanicContext* panic) nothrow @nogc
{
    if (!checkUint(size, 0, size, panic)) // места ещё нет, проверяем только сам size
        return;
    const long needed = cast(long) dst.length + size;
    if (!reserveBytes(dst, needed, panic))
        return;
    storeUint(cast(ubyte*) dst.data + dst.length, size, value, bigEndian);
    dst.length = cast(int) needed;
}


// Новый массив с копией байт [start, end)
extern(C) MsArray* ms_bytes_slice(MsArray* array, int start, int end, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memcpy;
    import mono.std.core.rt : ms_raise;

    if (start < 0 || end > array.length || start > end)
    {
        ms_raise("bytes: slice out of bounds", 0, panic);
        return null;
    }
    const int length = end - start;
    auto result = newArray(1, length, false);
    if (length > 0)
        memcpy(result.data, array.data + start, length);
    return result;
}

extern(C) bool ms_bytes_eq(MsArray* a, MsArray* b) nothrow @nogc
{
    import core.stdc.string : memcmp;
    if (a.length != b.length) return false;
    return a.length == 0 || memcmp(a.data, b.data, a.length) == 0;
}

// Индекс первого байта value или -1
extern(C) int ms_bytes_index_of_byte(MsArray* array, ubyte value) nothrow @nogc
{
    import core.stdc.string : memchr;
    if (array.length == 0) return -1;
    auto found = memchr(array.data, value, array.length);
    return found is null ? -1 : cast(int) (found - array.data);
}

version (Windows) {
    // В UCRT нет memmem. Вызывающий проверил, что needle не пуст и не длиннее haystack
    private const(void)* memmem(const void* haystack, size_t haystackLength,
                                const void* needle, size_t needleLength) nothrow @nogc
    {
        import core.stdc.string : memchr, memcmp;
        auto at = cast(const(ubyte)*) haystack;
        const end = at + (haystackLength - needleLength) + 1;
        while (at < end) {
            at = cast(const(ubyte)*) memchr(at, *cast(const(ubyte)*) needle, end - at);
            if (at is null || !memcmp(at, needle, needleLength)) return at;
            ++at;
        }
        return null;
    }
} else
    private extern(C) void* memmem(const void* haystack, size_t haystackLength,
                                   const void* needle, size_t needleLength) nothrow @nogc;

// Индекс первого вхождения needle или -1. Пустой needle находится в начале
extern(C) int ms_bytes_index_of(MsArray* array, MsArray* needle) nothrow @nogc
{
    if (needle.length == 0) return 0;
    if (needle.length > array.length) return -1;
    auto found = memmem(array.data, array.length, needle.data, needle.length);
    return found is null ? -1 : cast(int) (found - array.data);
}

// Байты строки без завершающего нуля
extern(C) MsArray* ms_bytes_from_string(const char* str) nothrow @nogc
{
    import core.stdc.string : memcpy;
    import mono.std.core.rt : ms_str_len;
    const int length = ms_str_len(str);
    auto result = newArray(1, length, false);
    if (length > 0)
        memcpy(result.data, str, length);
    return result;
}

// Сколько байт с начала это правильный UTF-8. Отвергает и длинные записи короткого символа (C0 AF вместо "/"):
// ими обходят проверки по байтам. Ещё суррогаты и всё, что больше U+10FFFF
package(mono.std) size_t validUtf8(const(ubyte)* s, size_t length) nothrow @nogc
{
    size_t i = 0;
    while (i < length)
    {
        const ubyte first = s[i];
        if (first < 0x80) { i++; continue; }

        size_t size;
        ubyte low = 0x80, high = 0xBF; // Границы второго байта, у остальных они всегда 80..BF
        if (first >= 0xC2 && first <= 0xDF) size = 2;
        else if (first >= 0xE0 && first <= 0xEF)
        {
            size = 3;
            if (first == 0xE0) low = 0xA0;
            if (first == 0xED) high = 0x9F;
        }
        else if (first >= 0xF0 && first <= 0xF4)
        {
            size = 4;
            if (first == 0xF0) low = 0x90;
            if (first == 0xF4) high = 0x8F;
        }
        else return i;

        if (length - i < size || s[i + 1] < low || s[i + 1] > high) return i;
        foreach (k; 2 .. size)
            if ((s[i + k] & 0xC0) != 0x80) return i;
        i += size;
    }
    return length;
}

// Строка из байт. Ошибка 1: нулевой байт, строка в языке его хранить не может
extern(C) MsResult!(char*)* ms_bytes_to_string(MsArray* array, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.string : memchr, memcpy;
    if (array.length > 0 && memchr(array.data, 0, array.length) !is null)
        return resultErr!(char*)(1, "bytes contain a NUL byte");
    const size_t valid = validUtf8(cast(const(ubyte)*) array.data, array.length);
    if (valid < array.length)
    {
        import core.stdc.stdio : snprintf;
        char[64] message;
        snprintf(message.ptr, message.length, "invalid UTF-8 at byte %d", cast(int) valid);
        return resultErr!(char*)(1, message.ptr);
    }
    auto str = newString(array.length, panic);
    if (str is null) return null;
    if (array.length > 0)
        memcpy(str, array.data, array.length);
    return resultOk!(char*)(str);
}

// Биты числа с плавающей точкой как целое и обратно
extern(C) ulong ms_f64_bits(double value) nothrow @nogc { return *cast(ulong*) &value; }
extern(C) double ms_f64_from_bits(ulong bits) nothrow @nogc { return *cast(double*) &bits; }
extern(C) uint ms_f32_bits(float value) nothrow @nogc { return *cast(uint*) &value; }
extern(C) float ms_f32_from_bits(uint bits) nothrow @nogc { return *cast(float*) &bits; }
