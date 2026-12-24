// Запуск любого модуля из консоли:
//   ./demo number guest/sum.wat   "abc"    напечатает 294
//   ./demo bytes  guest/upper.wat "abc"    напечатает ABC
//
// number и bytes говорят, как показать ответ. Модуль в обоих случаях отдаёт байты.
#include "monovm.h"
#include <fstream>  // чтение файла
#include <iostream> // печать
#include <iterator> // istreambuf_iterator, чтобы прочитать файл целиком

int main(int argc, char** argv) {
    // argv[0] это имя самой программы, поэтому трём аргументам соответствует argc == 4.
    if (argc != 4 || (std::string(argv[1]) != "number" && std::string(argv[1]) != "bytes")) {
        std::cerr << "usage: demo number|bytes module.wasm text\n";
        return 2;
    }
    std::string kind = argv[1]; // как показать ответ
    std::string path = argv[2]; // какой модуль
    std::string text = argv[3]; // что дать ему на вход

    // ---- 1. Читаем файл модуля в память.

    // binary: читать байты как есть. Иначе на Windows переводы строк были бы испорчены.
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    // Вектор от начала файла до конца. Пустой istreambuf_iterator<char>() означает "конец файла".
    // Лишние скобки вокруг первого аргумента нужны, иначе C++ решит, что это объявление функции.
    std::vector<uint8_t> wasm((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    // .wat это тот же wasm, но текстом. Нужен только чтобы примеры можно было читать глазами.
    // Настоящие модули приходят как .wasm, и для них этот кусок пропускается.
    if (path.size() > 4 && path.substr(path.size() - 4) == ".wat") {
        wasm_byte_vec_t binary; // сюда Wasmtime положит обычный wasm

        // Переводим текст в байты. wat2wasm читается как "wat to wasm".
        wasmtime_error_t* problem = wasmtime_wat2wasm((const char*)wasm.data(), wasm.size(), &binary);
        if (problem != nullptr) {
            wasmtime_error_delete(problem);
            std::cerr << "bad .wat file\n";
            return 1;
        }

        // Заменяем текст на готовые байты и освобождаем то, что выделил Wasmtime.
        wasm.assign(binary.data, binary.data + binary.size);
        wasm_byte_vec_delete(&binary);
    }

    // ---- 2. Проверяем и компилируем. Чужой код тут ещё не работает.

    wasm_engine_t* engine = vmCreateEngine();
    std::string error;
    wasmtime_module_t* module = vmLoad(engine, wasm, error);
    if (module == nullptr) {
        std::cerr << "load error: " << error << "\n";
        wasm_engine_delete(engine);
        return 1;
    }

    // ---- 3. Вызываем. Весь путь туда и обратно происходит внутри vmCall.

    // Модуль принимает байты, поэтому копируем текст в вектор байтов.
    std::vector<uint8_t> input(text.begin(), text.end());
    VmResult result = vmCall(engine, module, input);

    // ---- 4. Модуль и движок больше не нужны. result остаётся: в нём наша копия.

    // Удаляем в обратном порядке: сначала модуль, потом движок, который его создал.
    wasmtime_module_delete(module);
    wasm_engine_delete(engine);

    // ---- 5. Показываем ответ.

    if (!result.ok) {
        std::cerr << "call error: " << result.error << "\n";
        return 1;
    }
    if (kind == "number") {
        // Собираем число из 4 байтов.
        int32_t number = 0;
        if (!vmReadNumber(result.bytes, number)) {
            std::cerr << "call error: expected 4 bytes\n";
            return 1;
        }
        std::cout << number << "\n";
    } else {
        // Печатаем байты как текст. write, а не <<, потому что в ответе могут быть нули,
        // а << остановился бы на первом.
        std::cout.write((const char*)result.bytes.data(), result.bytes.size());
        std::cout << "\n";
    }
    return 0;
}
