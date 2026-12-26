#pragma once
#include <string>

class FunctionNode;
class ProgramNode;

// Плагин это extern, у которого вместо сишной библиотеки файл .wasm: [extern]tools("tools.wasm").
// Его код работает в MonoVM и до памяти программы не дотягивается, поэтому unsafe для вызова не нужен.
inline bool isPluginLibrary(const std::string& library) { return library.ends_with(".wasm"); }

// Можно ли такую функцию отдать плагину. Пустая строка: можно, иначе текст ошибки.
// Спрашивают и компилятор, и ms plugin build, чтобы правила у них были одни.
std::string pluginSignatureError(const FunctionNode& fn);

// Есть ли среди аргументов массив. Плагин получает его копию, но после вызова копия возвращается обратно,
// поэтому такая функция не чистая
bool pluginChangesArguments(const FunctionNode& fn);

// Имя функции внутри .wasm вместе с сигнатурой: "mvm2:paint(string,i32)->result<string>"
std::string pluginExportName(const FunctionNode& fn);

// Предупреждает о плагинах, которым манифест разрешил больше 64 МиБ. Зовут при сборке и при --verify
void warnPluginMemory(const ProgramNode& program);

// ms plugin build FILE.ms файлы .c/.cpp [флаги компилятора]
// Собирает библиотеку на C в lib.wasm для MonoVM. Какие функции отдать, сказано в [extern]name("lib.wasm")
int pluginMain(int argc, char* argv[]);
