module mono.std.core.plugin;

import mono.std.core.abi;
import core.stdc.string : memcpy, strlen;

// Вызов плагина [extern]name("lib.wasm"). Для каждой такой функции кодген пишет вот это:
//
//   input = ms_plugin_begin()
//   ms_plugin_string(input, text)          по одному вызову на аргумент
//   ms_plugin_number(input, color, 4)
//   return ms_plugin_call(input, ms_monovm_invoke, байты .wasm, их длина, имя функции, что ждём в ответ)
//
// Аргументы складываются в байты так, как их читает обёртка на C (см. src/CLI/plugin.cpp).
// Сам MonoVM живёт в отдельной библиотеке libmonovm: он тянет за собой 30 МБ Wasmtime,
// и программе без плагинов это ни к чему. Поэтому его функция приходит сюда указателем.

private enum WINDOW_SIZE = 65536; // то же число, что в monovm.h

// Вход, который собираем
struct PluginInput
{
    ubyte* data;
    uint size;
    uint capacity;
    bool tooBig; // не влез в окно, плагин звать нельзя
}

// Функция ms_monovm_invoke из monovm/bridge.cpp. Возвращает длину ответа или число меньше нуля.
// output и error принадлежат ей и живут до следующего вызова в этом же потоке, поэтому сразу копируем
alias Invoke = extern(C) int function(const(ubyte)* wasm, ulong wasmSize, const(char)* name,
    const(ubyte)* input, uint inputSize, const(ubyte)** output, const(char)** error, int* code) nothrow @nogc;

// Дописывает байты в конец входа
private void put(PluginInput* input, const(void)* bytes, size_t count) nothrow @nogc
{
    if (input.tooBig || count > WINDOW_SIZE - input.size) { input.tooBig = true; return; }
    if (count == 0) return;
    if (input.size + count > input.capacity)
    {
        uint capacity = input.capacity ? input.capacity : 64;
        while (capacity < input.size + count) capacity *= 2;
        auto data = cast(ubyte*) ms_alloc_atomic(capacity);
        if (input.size) memcpy(data, input.data, input.size);
        input.data = data;
        input.capacity = capacity;
    }
    memcpy(input.data + input.size, bytes, count);
    input.size += cast(uint) count;
}

extern(C) nothrow @nogc:

PluginInput* ms_plugin_begin()
{
    return cast(PluginInput*) ms_alloc(PluginInput.sizeof); // память уже обнулена
}

// size: сколько младших байт из bits занимает число
void ms_plugin_number(PluginInput* input, ulong bits, int size)
{
    put(input, &bits, size);
}

void ms_plugin_bytes(PluginInput* input, const(MsArray)* array)
{
    const uint length = array is null ? 0 : array.length;
    put(input, &length, length.sizeof);
    if (length) put(input, array.data, length);
}

void ms_plugin_string(PluginInput* input, const(char)* text)
{
    // Длина строки языка лежит прямо перед её байтами
    const ulong length = text is null ? 0 : *(cast(const(ulong)*) text - 1);
    if (length > WINDOW_SIZE) { input.tooBig = true; return; }
    const uint size = cast(uint) length;
    const ubyte zero = 0;
    put(input, &size, size.sizeof);
    put(input, text, size);
    put(input, &zero, 1);
}

// kind: 0 void, 1 string, 2 array<u8>, 11, 12, 14, 18 число в 1, 2, 4, 8 байт
void* ms_plugin_call(PluginInput* input, Invoke invoke, const(ubyte)* wasm, ulong wasmSize, const(char)* name, int kind)
{
    const(ubyte)* output;
    const(char)* error;
    int code = -1; // -1: сломался сам вызов. Больше нуля: код, который вернул автор плагина
    int size = -1;
    if (input.tooBig) error = "plugin input is bigger than 64 KiB";
    else size = invoke(wasm, wasmSize, name, input.data, input.size, &output, &error, &code);

    // Модулю не верим: длина ответа должна подходить к объявленному типу
    if (size >= 0)
    {
        if (kind == 0 && size != 0 || kind > 10 && size != kind - 10)
            { size = -1; code = -1; error = "plugin answer has a wrong size"; }
        if (kind == 1)
        {
            import core.stdc.string : memchr;
            if (size && memchr(output, 0, size) !is null)
                { size = -1; code = -1; error = "plugin returned a string with a NUL byte"; }
        }
    }

    // Поле value у result бывает разного размера, поэтому и структуры разные
    switch (kind)
    {
        case 0:
            return size < 0 ? resultVoidErr(code, error) : resultVoidOk();
        case 1:
            return size < 0 ? resultErr!(char*)(code, error) : resultOk(stringFromBytes(cast(const(char)*) output, size));
        case 2:
        {
            if (size < 0) return resultErr!(MsArray*)(code, error);
            auto array = newArray(1, size, false);
            if (size) memcpy(array.data, output, size);
            return resultOk(array);
        }
        case 11: return numberResult!ubyte(size, code, error, output);
        case 12: return numberResult!ushort(size, code, error, output);
        case 14: return numberResult!uint(size, code, error, output);   // i32, u32, float
        default: return numberResult!ulong(size, code, error, output);  // i64, u64, f64
    }
}

private void* numberResult(T)(int size, int code, const(char)* error, const(ubyte)* output)
{
    if (size < 0) return resultErr!T(code, error);
    T value;
    memcpy(&value, output, T.sizeof);
    return resultOk(value);
}
