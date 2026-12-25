module mono.std.core.plugin;

import mono.std.core.abi;
import core.stdc.string : memchr, memcpy;

// Вызов плагина [extern]name("lib.wasm"). Для каждой такой функции кодген пишет вот это:
//
//   input = ms_plugin_begin(2)             сколько аргументов
//   ms_plugin_array(input, pixels, 1)      по одному вызову на аргумент
//   ms_plugin_number(input, width)
//   return ms_plugin_call(input, ms_monovm_invoke, байты .wasm, их длина, имя функции, что ждём в ответ, потолок памяти в МиБ)
//
// Всё, что нужно плагину, едет к нему одним буфером, а после вызова буфер возвращается:
//
//   байты 0..7         сюда плагин положит ответ-число
//   по 8 байт          аргументы. Число лежит само, у строки и массива тут место в буфере, где их байты
//   дальше             байты строк и массивов, каждый кусок с адреса, кратного 16
//
// Так же его читает обёртка на C, см. src/CLI/plugin.cpp.
// Сам MonoVM живёт в отдельной библиотеке libmonovm: он тянет за собой 30 МБ Wasmtime,
// и программе без плагинов это ни к чему. Поэтому его функция приходит сюда указателем.

private struct Argument
{
    ulong bits;           // число
    const(void)* data;    // или байты
    ulong size;
    bool isBlock;         // data и size, а не bits
    MsArray* array;       // массив, который плагин мог поменять
}

struct PluginInput
{
    int count;
    int capacity;
    Argument* arguments;
}

// Функция ms_monovm_invoke из monovm/bridge.cpp. Возвращает 1 или 0.
// text и error принадлежат ей и живут до следующего вызова в этом же потоке, поэтому сразу копируем
alias Invoke = extern(C) int function(const(ubyte)* wasm, ulong wasmSize, const(char)* name,
    ubyte* buffer, uint size, const(char)** text, ulong* textSize, const(char)** error, uint memoryMiB) nothrow @nogc;

extern(C) nothrow @nogc:

private void* GC_do_blocking(void* function(void*) nothrow @nogc work, void* data);
private int GC_thread_is_registered();

// Аргументы одного вызова invoke: GC_do_blocking передаёт дальше только один указатель
private struct Call
{
    Invoke invoke;
    const(ubyte)* wasm;
    ulong wasmSize;
    const(char)* name;
    ubyte* buffer;
    uint size;
    const(char)* text;
    ulong textSize;
    const(char)* error;
    uint memoryMiB;
    bool ok;
}

private void* invokePlugin(void* data)
{
    auto call = cast(Call*) data;
    call.ok = call.invoke(call.wasm, call.wasmSize, call.name, call.buffer, call.size,
        &call.text, &call.textSize, &call.error, call.memoryMiB) != 0;
    return null;
}

PluginInput* ms_plugin_begin(int count)
{
    auto input = cast(PluginInput*) ms_alloc(PluginInput.sizeof); // память уже обнулена
    input.capacity = count;
    if (count) input.arguments = cast(Argument*) ms_alloc(Argument.sizeof * count);
    return input;
}

void ms_plugin_number(PluginInput* input, ulong bits)
{
    input.arguments[input.count++].bits = bits;
}

void ms_plugin_array(PluginInput* input, MsArray* array, int elementSize)
{
    auto argument = &input.arguments[input.count++];
    argument.isBlock = true;
    argument.array = array;
    argument.data = array.data;
    argument.size = cast(ulong) array.length * elementSize;
}

void ms_plugin_string(PluginInput* input, const(char)* text)
{
    auto argument = &input.arguments[input.count++];
    argument.isBlock = true;
    argument.data = text;
    // Длина строки языка лежит прямо перед её байтами, а сразу за ними стоит ноль. Он нужен C
    argument.size = *(cast(const(ulong)*) text - 1) + 1;
}

// kind: 0 void, 1 string, 11, 12, 14, 18 число в 1, 2, 4, 8 байт
void* ms_plugin_call(PluginInput* input, Invoke invoke, const(ubyte)* wasm, ulong wasmSize, const(char)* name, int kind, uint memoryMiB)
{
    auto arguments = input.arguments[0 .. input.count];
    const ulong slots = 8 * (1 + cast(ulong) input.count);

    // Раскладываем куски. Место каждого запоминаем в bits, его и увидит обёртка
    ulong size = slots;
    foreach (i, ref argument; arguments)
    {
        if (!argument.isBlock) continue;
        // Один массив передали дважды: как и в C, это одна и та же память
        bool same = false;
        if (argument.array !is null)
            foreach (ref earlier; arguments[0 .. i])
                if (earlier.array is argument.array) { argument.bits = earlier.bits; same = true; break; }
        if (same) continue;
        argument.bits = (size + 15) / 16 * 16;
        size = argument.bits + argument.size;
    }

    const(char)* text;
    ulong textSize;
    const(char)* error;
    ubyte* buffer;
    bool ok = false;
    if (size > uint.max || (buffer = cast(ubyte*) ms_alloc_atomic(size)) is null)
        error = "plugin arguments do not fit in its memory";
    else
    {
        *cast(ulong*) buffer = 0;
        foreach (i, ref argument; arguments)
        {
            *cast(ulong*) (buffer + 8 * (i + 1)) = argument.bits;
            if (argument.isBlock && argument.size) memcpy(buffer + argument.bits, argument.data, argument.size);
        }
        auto call = Call(invoke, wasm, wasmSize, name, buffer, cast(uint) size, null, 0, null, memoryMiB);
        // Плагин работает на своём стеке, а сборщик знает только обычный стек потока. Поэтому на время вызова
        // говорим ему: этот поток объектов не трогает, смотри его стек только до этого места.
        // Заодно сборка в другом потоке не ждёт плагин. Внутри invoke выделять память сборщика нельзя.
        // Поток, который создала сишная библиотека, сборщику неизвестен, и он его и так не останавливает
        if (GC_thread_is_registered()) GC_do_blocking(&invokePlugin, &call);
        else invokePlugin(&call);
        ok = call.ok;
        text = call.text;
        textSize = call.textSize;
        error = call.error;
    }
    // Модулю не верим: такой строки в языке быть не может
    if (ok && kind == 1 && textSize > int.max) { ok = false; error = "plugin returned a string that is too long"; }
    if (ok && kind == 1 && textSize && memchr(text, 0, textSize) !is null) { ok = false; error = "plugin returned a string with a NUL byte"; }

    // Плагин мог поменять массивы. После ошибки они остаются как были
    if (ok)
        foreach (ref argument; arguments)
            if (argument.array !is null && argument.size) memcpy(argument.array.data, buffer + argument.bits, argument.size);

    // Поле value у result бывает разного размера, поэтому и структуры разные
    switch (kind)
    {
        case 0: return ok ? resultVoidOk() : resultVoidErr(-1, error);
        case 1: return ok ? resultOk(stringFromBytes(text, textSize)) : resultErr!(char*)(-1, error);
        case 11: return numberResult!ubyte(ok, error, buffer);
        case 12: return numberResult!ushort(ok, error, buffer);
        case 14: return numberResult!uint(ok, error, buffer);   // i32, u32, float
        default: return numberResult!ulong(ok, error, buffer);  // i64, u64, f64
    }
}

private void* numberResult(T)(bool ok, const(char)* error, const(ubyte)* buffer)
{
    if (!ok) return resultErr!T(-1, error);
    T value = *cast(const(T)*) buffer;
    return resultOk(value);
}
