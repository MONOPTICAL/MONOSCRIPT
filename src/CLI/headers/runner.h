#pragma once
#include "../../parser/headers/AST.h"
#include <climits>
#include <memory>
#include <string>
#include <vector>

namespace llvm {
    namespace orc { class LLJIT; }
    class Module;
    class LLVMContext;
}

// Программа не запустилась. Отдельное значение, чтобы не путать с кодом, который вернула сама программа
constexpr int RUN_FAILED = INT_MIN;

// Аргументы для os.args(): путь к программе и всё, что после него в командной строке ms run
void setProgramArguments(const std::string& programPath, const std::vector<std::string>& arguments);
// Символы, которые JIT на этой платформе ждёт от CRT (на Windows __main)
void addPlatformSymbols(llvm::orc::LLJIT& jit);

// Загружает m_std один раз на процесс, false - не нашлась (сообщение уже напечатано)
bool loadStandardLibrary();

int executeModule(std::unique_ptr<llvm::Module> module, std::unique_ptr<llvm::LLVMContext> context, std::string mainFunction, bool offOptimization);
int runProgram(std::shared_ptr<ProgramNode> combinedAST, const std::string& currentFilePath, bool showAST, bool offOptimization = false);