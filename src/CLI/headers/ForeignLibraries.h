#pragma once
#include <llvm/ADT/STLExtras.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/DynamicLibrary.h>
#include "../../loader/headers/loader.h"
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#ifdef _WIN32
#include "process.h"
#else
#include <dlfcn.h>
#endif

namespace ForeignLibraries {
inline std::set<std::string> collect(const llvm::Module& module) {
    std::set<std::string> libraries;
    for (const auto& fn : module)
        if (fn.hasFnAttribute("ms.ffi"))
            libraries.insert(fn.getFnAttribute("ms.ffi").getValueAsString().str());
    return libraries;
}

#ifdef _WIN32
constexpr const char* MONOVM_FILE = "monovm.dll";
#else
constexpr const char* MONOVM_FILE = "libmonovm.so";
#endif

// Программа зовёт плагины .wasm, и ей нужен MonoVM. Остальным он не подключается
inline bool needsMonoVM(const llvm::Module& module) {
    return module.getFunction("ms_monovm_invoke") != nullptr;
}

// Путь к MonoVM или пустая строка, если ms собран без него (ошибка уже напечатана)
inline std::string findMonoVM() {
    const std::string path = loader::findLibraryPath(MONOVM_FILE);
    if (std::filesystem::path(path).is_absolute()) return path;
    std::cerr << "This program calls a .wasm plugin, but " << MONOVM_FILE << " was not found: ms was built without Wasmtime\n";
    return "";
}

inline std::string fileName(const std::string& library) {
#ifdef _WIN32
    if (library == "c" || library == "m") return "ucrtbase.dll";
    return library + ".dll";
#else
    if (library == "c") return "libc.so.6";
    if (library == "m") return "libm.so.6";
    return "lib" + library + ".so";
#endif
}

// LLVM при выходе закрывает все открытые библиотеки, а задачи, которых main не дождался, могут быть внутри них
inline void keepLoaded(const std::string& library) {
#ifdef _WIN32
    pinLibrary(llvm::sys::DynamicLibrary::getPermanentLibrary(library.c_str()).getOSSpecificHandle());
#else
    dlopen(library.c_str(), RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);
#endif
}

inline bool load(const llvm::Module& module) {
    if (needsMonoVM(module)) {
        const std::string path = findMonoVM();
        std::string error;
        if (path.empty()) return false;
        if (llvm::sys::DynamicLibrary::LoadLibraryPermanently(path.c_str(), &error)) {
            std::cerr << "Cannot load " << path << ": " << error << "\n";
            return false;
        }
        keepLoaded(path);
    }
    for (const auto& library : collect(module)) {
        const std::string name = fileName(library);
        std::string error;
        if (llvm::sys::DynamicLibrary::LoadLibraryPermanently(name.c_str(), &error)) {
            std::cerr << "Cannot load " << name << ": " << error << "\n";
            return false;
        }
        keepLoaded(name);
    }
    return true;
}

// Подставляет адреса функций, найденные в указанной библиотеке. Иначе JIT искал бы имя по всему процессу
// компилятора и взял бы первую попавшуюся функцию из LLVM, libgc или нашего рантайма.
// Звать после оптимизации: по имени LLVM узнаёт strlen и подобные
inline bool resolve(llvm::Module& module) {
    for (auto& fn : llvm::make_early_inc_range(module)) {
        // ms_* в extern может объявить только std, и это функции нашего рантайма, а не библиотеки C
        if (!fn.hasFnAttribute("ms.ffi") || fn.getName().starts_with("ms_")) continue;
        const std::string library = fn.getFnAttribute("ms.ffi").getValueAsString().str(), symbol = fn.getName().str();
        std::string error;
        auto handle = llvm::sys::DynamicLibrary::getPermanentLibrary(fileName(library).c_str(), &error);
        void* address = handle.isValid() ? handle.getAddressOfSymbol(symbol.c_str()) : nullptr;
        if (!address) {
            std::cerr << "Library '" << library << "' (" << fileName(library) << ") has no function '" << symbol << "'\n";
            return false;
        }
        auto number = llvm::ConstantInt::get(llvm::Type::getInt64Ty(module.getContext()), reinterpret_cast<uintptr_t>(address));
        fn.replaceAllUsesWith(llvm::ConstantExpr::getIntToPtr(number, fn.getType()));
        fn.eraseFromParent();
    }
    return true;
}
}
