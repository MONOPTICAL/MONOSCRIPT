#pragma once
#include <string>
#include <vector>

struct CLIOptions {
    bool effects = false, effectsJson = false, effectsStrict = false, fixEffects = false;
    bool verify = false;
    bool verifyStrict = false;
    bool showTokens = false;
    bool showAST = false;
    bool showSymantic = false;
    bool runJIT = false; // LLVM JIT
    bool offOptimization = false; // LLVM Optimization
    bool compileExecutable = false; // LLVM Compile
    bool testMode = false; // ms test FILE: запускает @test функции вместо main
    bool runTests = false; // Тесты фронтенда, inputFile тогда работает как фильтр по имени
    bool verbose = false; // Подробный вывод тестов
    bool showTimings = false; // Сколько заняла каждая стадия компилятора
    std::string target; // --target linux|windows: какие ветки comptime if target.os выбрать
    std::string ExecutableFile;
    std::string inputFile;
    std::vector<std::string> programArgs; // Всё после файла программы: ms run app.ms a b -> os.args() = [a, b]
};

void printHelp(const char* programName);
CLIOptions parseArgs(int argc, char* argv[]);
std::string readSourceCode(const std::string& inputFile);