#ifndef LOADER_H
#define LOADER_H

#include <string>
#include <fstream>
#include <vector> 

// Платформенные заголовки только в loader.cpp: windows.h объявляет TokenType и ломает лексер

namespace loader {
std::string getExecutableDir();
std::string getExecutablePath(); // сам ms, чтобы запустить его ещё раз

std::string findTomlPath();

std::string findStdDir();

// Имя файла стандартной библиотеки на этой платформе
#if defined(_WIN32)
constexpr const char* STDLIB_FILE = "m_std.dll";
#else
constexpr const char* STDLIB_FILE = "libm_std.so";
#endif

// Полный путь, если файл нашёлся, иначе голое имя: его ищет системный загрузчик
std::string findLibraryPath(const std::string& Default_LIB = STDLIB_FILE);

std::string findTestsPath();

} 

#endif // LOADER_H