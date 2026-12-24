#pragma once
#include <string>

class FunctionNode;

// Плагин это extern, у которого вместо сишной библиотеки файл .wasm: [extern]tools("tools.wasm").
// Его код работает в MonoVM и до памяти программы не дотягивается, поэтому unsafe для вызова не нужен.
inline bool isPluginLibrary(const std::string& library) { return library.ends_with(".wasm"); }

// Можно ли такую функцию отдать плагину. Пустая строка: можно, иначе текст ошибки.
// Спрашивают и компилятор, и ms plugin build, чтобы правила у них были одни.
std::string pluginSignatureError(const FunctionNode& fn);

// Имя функции внутри .wasm вместе с сигнатурой: "mvm:paint(string,i32)->result<string>"
std::string pluginExportName(const FunctionNode& fn);

// ms plugin build FILE.ms [файлы .c/.cpp и флаги компилятора]
// По объявлению [extern]name("lib.wasm") пишет обёртку на C и собирает lib.wasm для MonoVM.
// Без файлов на C только пишет обёртку: из заголовка видно, какие функции надо реализовать.
int pluginMain(int argc, char* argv[]);
