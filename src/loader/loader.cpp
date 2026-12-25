#include "headers/loader.h"

#if defined(__linux__)
    #include <unistd.h>
    #include <limits.h>
#elif defined(__APPLE__)
    #include <mach-o/dyld.h>
    #include <limits.h>
    #include <stdlib.h>
#elif defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #define NOMINMAX
    #include <windows.h>
    #ifndef PATH_MAX
        #define PATH_MAX MAX_PATH
    #endif
#endif
#include <iostream>
#include <filesystem>

namespace loader {

std::string getExecutableDir() {
    std::vector<char> path_buf;
    path_buf.resize(PATH_MAX + 1, '\0');

#if defined(_WIN32) || defined(_WIN64)
    if (GetModuleFileNameA(NULL, path_buf.data(), static_cast<DWORD>(path_buf.size() -1)) == 0) {
        // Ошибка
        return "";
    }
    std::string exe_path_str(path_buf.data());
    size_t last_slash = exe_path_str.find_last_of("\\/");
    if (std::string::npos != last_slash) {
        return exe_path_str.substr(0, last_slash);
    }
#elif defined(__linux__)
    ssize_t len = ::readlink("/proc/self/exe", path_buf.data(), path_buf.size() - 1);
    if (len != -1) {
        path_buf[len] = '\0'; 
        std::string exe_path_str(path_buf.data());
        size_t last_slash_idx = exe_path_str.rfind('/');
        if (std::string::npos != last_slash_idx) {
            return exe_path_str.substr(0, last_slash_idx);
        }
    }
#elif defined(__APPLE__)
    uint32_t size = static_cast<uint32_t>(path_buf.size());
    if (_NSGetExecutablePath(path_buf.data(), &size) == 0) {
        std::vector<char> real_path_buf(PATH_MAX + 1, '\0');
        if (realpath(path_buf.data(), real_path_buf.data()) != NULL) {
            std::string exe_path_str(real_path_buf.data());
            size_t last_slash_idx = exe_path_str.rfind('/');
            if (std::string::npos != last_slash_idx) {
                return exe_path_str.substr(0, last_slash_idx);
            }
        }
    } else {
        path_buf.resize(size + 1, '\0');
        if (_NSGetExecutablePath(path_buf.data(), &size) == 0) {
            std::vector<char> real_path_buf(PATH_MAX + 1, '\0');
             if (realpath(path_buf.data(), real_path_buf.data()) != NULL) {
                std::string exe_path_str(real_path_buf.data());
                size_t last_slash_idx = exe_path_str.rfind('/');
                if (std::string::npos != last_slash_idx) {
                    return exe_path_str.substr(0, last_slash_idx);
                }
            }
        }
    }
#else
    return "."; 
#endif
    return "";
}


std::string getExecutablePath() {
#if defined(_WIN32)
    std::vector<char> path(PATH_MAX + 1, '\0');
    const DWORD size = GetModuleFileNameA(NULL, path.data(), static_cast<DWORD>(path.size() - 1));
    return std::string(path.data(), size);
#elif defined(__linux__)
    std::error_code ec;
    return std::filesystem::read_symlink("/proc/self/exe", ec).string();
#else
    return getExecutableDir() + "/ms";
#endif
}

// Это тупо где искать файлы языка:
//   <exe>/../lib/monoscript  установка: <prefix>/bin/ms и <prefix>/lib/monoscript
//   <exe>/mono               сборка из исходников: ms лежит в корне репозитория
//   <exe>                    переносимый архив: всё в одной папке с ms
// Пути, зашитые при сборке (STDLIB_*), проверяются последними: после переноса они уже никуда не ведут
static const std::vector<std::filesystem::path>& dataDirs() {
    static const std::vector<std::filesystem::path> dirs = [] {
        std::vector<std::filesystem::path> result;
        const std::string exe = getExecutableDir();
        if (exe.empty()) return result;
        const std::filesystem::path dir(exe);
        result.push_back(dir / ".." / "lib" / "monoscript");
        result.push_back(dir / "mono");
        result.push_back(dir);
        return result;
    }();
    return dirs;
}

static std::string firstExisting(const std::string& name, const char* builtIn) {
    std::error_code ec;
    for (const auto& dir : dataDirs())
        if (std::filesystem::exists(dir / name, ec))
            return std::filesystem::weakly_canonical(dir / name, ec).string();
    if (builtIn && std::filesystem::exists(builtIn, ec)) return builtIn;
    return "";
}

std::string findTomlPath() {
#ifdef STDLIB_TOML_PATH
    static const std::string path = firstExisting("mono.toml", STDLIB_TOML_PATH);
#else
    static const std::string path = firstExisting("mono.toml", nullptr);
#endif
    if (path.empty()) std::cerr << "Warning: mono.toml not found." << std::endl;
    return path;
}

std::string findStdDir() {
#ifdef STDLIB_MS_PATH
    static const std::string path = firstExisting("std", STDLIB_MS_PATH);
#else
    static const std::string path = firstExisting("std", nullptr);
#endif
    return path;
}

std::string findLibraryPath(const std::string& Default_LIB) {
#ifdef STDLIB_SO_PATH
    // Зашитый путь ведёт к самой библиотеке, а рядом с ней лежат и её варианты (libm_std.a на Windows)
    const std::string builtIn = (std::filesystem::path(STDLIB_SO_PATH).parent_path() / Default_LIB).string();
    const std::string path = firstExisting(Default_LIB, builtIn.c_str());
#else
    const std::string path = firstExisting(Default_LIB, nullptr);
#endif
    return path.empty() ? Default_LIB : path;
}


std::string findTestsPath() {

#ifdef FRONTEND_TESTS_PATH
    if (std::ifstream(std::string(FRONTEND_TESTS_PATH) + "/ok/hello.ms").good()) {
        return FRONTEND_TESTS_PATH;
    }
#endif
    return getExecutableDir() + "/tests/frontend";
}

}