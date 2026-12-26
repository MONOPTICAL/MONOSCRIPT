#include "headers/ForeignLibraries.h"
#include "headers/runner.h"
#include "../runtime/headers/CodeGenContext.h"
#include "../runtime/headers/ASTVisitors.h"
#include "../loader/headers/loader.h"
#include "headers/ui.h"
#include <llvm/Support/FileSystem.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/Support/TargetSelect.h>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <memory>
#include <cstdio>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Support/Program.h>

bool emitExecutable(llvm::Module* module, const std::string& outputPath) {
    // Машинный код выпускаем сами, той же машиной цели, что видел оптимизатор (generic, PIC, O2 кодогенерации).
    // Раньше тут вызывался внешний llc: у пользователя его нет или он другой версии, чем LLVM внутри ms.
    // PIC нужен, потому что gcc по умолчанию собирает PIE, а без него не линкуются строки
    ui::stage("Machine code: writing the object file");
    std::error_code EC;
    const std::string objPath = outputPath + ".o";
    {
        llvm::raw_fd_ostream objFile(objPath, EC, llvm::sys::fs::OF_None);
        if (EC) {
            ui::pipelineStop();
            std::cerr << "Could not open the object file " << objPath << ": " << EC.message() << std::endl;
            return false;
        }
        llvm::legacy::PassManager codegen;
        if (CodeGenContext::targetMachine().addPassesToEmitFile(codegen, objFile, nullptr, llvm::CodeGenFileType::ObjectFile)) {
            ui::pipelineStop();
            std::cerr << "LLVM cannot emit object files for " << CodeGenContext::targetMachine().getTargetTriple().str() << std::endl;
            return false;
        }
        codegen.run(*module);
    }

#if defined(_WIN32)
    // rpath на Windows нет, и DLL пришлось бы класть рядом с каждой программой. Поэтому всё статически:
    // готовый .exe зависит только от системных DLL и запускается где угодно
    const std::string stdlibPath = loader::findLibraryPath("libm_std.a");
    // В установке libgc.a лежит рядом с libm_std.a, при сборке из исходников её даёт MSYS2
    const std::string gcPath = loader::findLibraryPath("libgc.a");
    const std::string gc = std::filesystem::path(gcPath).is_absolute() ? gcPath : "-lgc";
    // Стек 8 МБ как у ms.exe и на Linux: глубина рекурсии до паники не должна зависеть от способа запуска
    std::vector<std::string> linkArgs = {"-o", outputPath, objPath, stdlibPath, "-static", gc, "-Wl,--stack,8388608"};
    // Same Schannel-only static build as m_std.dll. No curl DLL alongside user executables.
    linkArgs.insert(linkArgs.end(), {loader::findLibraryPath("libcurl.a"), "-lws2_32", "-liphlpapi",
                                    "-lbcrypt", "-lcrypt32", "-lsecur32"});
#else
    const std::string stdlibPath = loader::findLibraryPath();
    // Библиотека подключается по полному пути, rpath даёт программе найти её там же при запуске
    const std::string rpath = "-Wl,-rpath," + std::filesystem::path(stdlibPath).parent_path().string();
    std::vector<std::string> linkArgs = {"-g", "-o", outputPath, objPath, stdlibPath, "-lgc", "-lm", "-ldl", rpath};
#endif

#if DEBUG
    std::cout << "Стандартная библиотека: " << stdlibPath << std::endl;
#endif

    for (const auto& name : ForeignLibraries::collect(*module)) {
#if defined(_WIN32)
        if (name == "c") continue; // libc.a в MinGW нет, а UCRT gcc подключает сам
#endif
        linkArgs.push_back("-l" + name);
    }
    if (ForeignLibraries::needsMonoVM(*module)) {
        const std::string path = ForeignLibraries::findMonoVM();
        if (path.empty()) {
            std::remove(objPath.c_str());
            return false;
        }
        linkArgs.push_back(path);
#if !defined(_WIN32)
        linkArgs.push_back("-Wl,-rpath," + std::filesystem::path(path).parent_path().string());
#endif
    }
    auto gcc = llvm::sys::findProgramByName("gcc");
    if (!gcc) {
        ui::pipelineStop();
        std::remove(objPath.c_str());
        std::cerr << "Could not find gcc: " << gcc.getError().message() << std::endl;
        return false;
    }
    std::vector<llvm::StringRef> gccArgs = {*gcc};
    gccArgs.insert(gccArgs.end(), linkArgs.begin(), linkArgs.end());
    ui::stage("gcc: linking the executable");
    int gccRet = llvm::sys::ExecuteAndWait(*gcc, gccArgs);
    if (gccRet != 0) {
        ui::pipelineStop();
        std::remove(objPath.c_str());
        std::cerr << "gcc failed with code " << gccRet << std::endl;
        return false;
    }
    
    std::remove(objPath.c_str());
    
    return true;
}

bool compileToExecutable(std::shared_ptr<ProgramNode> combinedAST, const std::string& outputFile, bool offOptimization) {
    CodeGenContext context(outputFile);
    ASTGen codeGen(context);
    ui::stage("Code generation: building LLVM IR");
    combinedAST->accept(codeGen);

    if (context.TheModule != nullptr) {
#if DEBUG
        std::cerr << "\n--- LLVM IR ---" << std::endl;
        context.TheModule->print(llvm::outs(), nullptr);
        std::cerr << "--- END LLVM IR ---\n" << std::endl;
#endif
        // Без оптимизаций тесты ловят то, что O2 случайно маскирует: так прятался баг с раскладкой структур
        if (offOptimization) ui::stage("Optimizer: skipped");
        else {
            ui::stage("Optimizer: running LLVM O2 passes");
            llvm::PassBuilder passBuilder(&CodeGenContext::targetMachine()); // без машины цели O2 не знает стоимость инструкций и почти не векторизует
            llvm::LoopAnalysisManager LAM;
            llvm::FunctionAnalysisManager FAM;
            llvm::CGSCCAnalysisManager CGAM;
            llvm::ModuleAnalysisManager MAM;
        
            // АНАЛизаторы
            passBuilder.registerModuleAnalyses(MAM); // АНАЛизирует на уровне всего модуля(llvm::Module)
            passBuilder.registerCGSCCAnalyses(CGAM); // АНАЛизирует на вызовы функций(llvm::CallInst)
            passBuilder.registerFunctionAnalyses(FAM); // АНАЛизирует на уровне функций(llvm::Function)
            passBuilder.registerLoopAnalyses(LAM); // АНАЛизирует на уровне циклов
            passBuilder.crossRegisterProxies(LAM, FAM, CGAM, MAM); // Связываем анализаторы друг с другом
        
            llvm::ModulePassManager MPM = passBuilder.buildPerModuleDefaultPipeline(llvm::OptimizationLevel::O2);
        
            // Прогоняем *оптимизейшен*
            MPM.run(*context.TheModule, MAM);
        }
#if DEBUG
        std::cerr << "\n--- LLVM IR(O2) ---" << std::endl;
        context.TheModule->print(llvm::outs(), nullptr);
        std::cerr << "--- END LLVM IR(O2) ---\n" << std::endl;
#endif
        if (!context.TheModule->getFunction("main")) {
            ui::pipelineStop();
            std::cerr << "Error: entry function not found: " << CodeGenContext::findEntryName(*combinedAST) << ", add main or mark a function with @entry" << std::endl;
            return false;
        }
        if (!emitExecutable(context.TheModule.get(), outputFile)) {
            std::cerr << "Could not build the executable." << std::endl;
            return false;
        }
        return true;
    } else {
        std::cerr << "Error: could not get the LLVM module to compile." << std::endl;
        return false;
    }
}
