#pragma once
#include <llvm/IR/Module.h>
#include <llvm/Support/DynamicLibrary.h>
#include <iostream>
#include <set>
#include <string>

namespace ForeignLibraries {
inline std::set<std::string> collect(const llvm::Module& module) {
    std::set<std::string> libraries;
    for (const auto& fn : module)
        if (fn.hasFnAttribute("ms.ffi"))
            libraries.insert(fn.getFnAttribute("ms.ffi").getValueAsString().str());
    return libraries;
}

inline bool load(const llvm::Module& module) {
    for (auto name : collect(module)) {
#ifdef _WIN32
        name += ".dll";
#else
        if (name == "c") name = "libc.so.6";
        else if (name == "m") name = "libm.so.6";
        else name = "lib" + name + ".so";
#endif
        std::string error;
        if (llvm::sys::DynamicLibrary::LoadLibraryPermanently(name.c_str(), &error)) {
            std::cerr << "Cannot load " << name << ": " << error << "\n";
            return false;
        }
    }
    return true;
}
}
