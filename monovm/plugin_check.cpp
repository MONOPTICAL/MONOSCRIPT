// Проверяет плагин example/tools.wasm, который собрал ms plugin build.
#include "monovm.h"
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>

static int failures = 0;

static void check(std::string name, bool good, const VmResult& result) {
    std::cout << (good ? "PASS " : "FAIL ") << name << (result.ok ? "" : ": " + result.error) << "\n";
    if (!good) failures++;
}

// Кладём аргументы так, как их ждёт обёртка: подряд, числа младшим байтом вперёд.
static void putI32(std::vector<uint8_t>& input, int32_t value) {
    uint32_t bits = uint32_t(value);
    for (int i = 0; i < 4; i++) input.push_back(uint8_t(bits >> (8 * i)));
}
static void putBytes(std::vector<uint8_t>& input, const std::string& bytes) { // array<u8>
    putI32(input, int32_t(bytes.size()));
    input.insert(input.end(), bytes.begin(), bytes.end());
}
static void putString(std::vector<uint8_t>& input, const std::string& text) { // string
    putBytes(input, text);
    input.push_back(0);
}

int main(int argc, char** argv) {
    std::ifstream file(argc > 1 ? argv[1] : "example/tools.wasm", std::ios::binary);
    std::vector<uint8_t> wasm((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    wasm_engine_t* engine = vmCreateEngine();
    VmResult result;
    wasmtime_module_t* module = vmLoad(engine, wasm, result.error);
    check("load without imports", module != nullptr, result);
    if (module == nullptr) return 1;

    const std::string PAINT = "mvm:paint(string,i32)->result<string>";
    std::vector<uint8_t> input;
    putString(input, "привет");
    putI32(input, 31);
    result = vmCall(engine, module, input, PAINT);
    std::string painted(result.bytes.begin(), result.bytes.end());
    check("paint " + painted, result.ok && painted == "\033[31mпривет\033[0m", result);

    input.clear();
    putString(input, "x");
    putI32(input, 99);
    result = vmCall(engine, module, input, PAINT);
    check("error code from C", !result.ok && result.error == "module returned error -1", result);

    input.clear();
    putBytes(input, std::string("\x01\x02\x00\x06", 4));
    result = vmCall(engine, module, input, "mvm:average(array<u8>)->result<f64>");
    double average = 0;
    if (result.bytes.size() == 8) memcpy(&average, result.bytes.data(), 8);
    check("average", result.ok && average == 2.25, result);

    result = vmCall(engine, module, input, "mvm:reverse(array<u8>)->result<array<u8>>");
    check("reverse with a zero byte", result.ok && result.bytes == std::vector<uint8_t>{6, 0, 2, 1}, result);

    input.clear();
    putBytes(input, "");
    result = vmCall(engine, module, input, "mvm:reverse(array<u8>)->result<array<u8>>");
    check("empty array", result.ok && result.bytes.empty(), result);

    const char* const HOW[] = {"no crash", "exit", "abort", "wild pointer", "error 77"};
    for (int how = 0; how <= 4; how++) {
        input.clear();
        putI32(input, how);
        result = vmCall(engine, module, input, "mvm:crash(i32)->result<void>");
        check(HOW[how], result.ok == (how == 0), result);
    }

    // Объявление поменяли, а модуль старый: функции с такой сигнатурой нет.
    result = vmCall(engine, module, input, "mvm:crash(i64)->result<void>");
    check("changed signature", !result.ok && result.error.find("no proper export") != std::string::npos, result);

    // Кривой вход: длина массива больше, чем пришло байт; лишний байт в конце.
    result = vmCall(engine, module, {255, 255, 255, 255, 1}, "mvm:average(array<u8>)->result<f64>");
    check("broken length", !result.ok && result.bytes.empty(), result);
    result = vmCall(engine, module, {0, 0, 0, 0, 1}, "mvm:average(array<u8>)->result<f64>");
    check("extra byte", !result.ok && result.bytes.empty(), result);

    wasmtime_module_delete(module);
    wasm_engine_delete(engine);
    std::cout << (failures == 0 ? "ALL PASS\n" : "THERE ARE FAILURES\n");
    return failures == 0 ? 0 : 1;
}
