#include "CLI/headers/cli.h"
#include "lexer/headers/Lexer.h"
#include "CLI/headers/ast_tools.h"
#include "CLI/headers/runner.h"
#include "CLI/headers/symantic.h"
#include "CLI/headers/compile.h"
#include "CLI/headers/test_runner.h"
#include "CLI/headers/ui.h"
#include "CLI/headers/repl.h"
#include "CLI/headers/plugin.h"
#include "CLI/headers/project.h"
#include "errors/headers/ErrorEngine.h"
#include "loader/headers/loader.h"
#include "runtime/headers/CodeGenContext.h"
#include <gc/gc.h>
#include <iostream>
#include <chrono>
#include <filesystem>

void verifyContracts(const ProgramNode& program, const CLIOptions& options);

int main(int argc, char* argv[]) {
    // Сборщик мусора запускается первым, до любого выделения памяти программой
    GC_INIT();
    ui::initConsole();

    // Служебный режим: так -run_tests запускает сам себя на каждый тест
    if (argc > 1 && std::string(argv[1]) == "--check-file") {
        return checkMain(argc - 1, argv + 1);
    }
    if (argc > 1 && std::string(argv[1]) == "--repl-compile") {
        return replCompileMain(argc, argv);
    }
    if (argc > 1 && std::string(argv[1]) == "plugin") {
        return pluginMain(argc, argv);
    }

    try {
        // Команда проекта либо уже выполнена, либо превращена в обычный вызов с файлом
        std::vector<std::string> arguments(argv + 1, argv + argc);
        int exitCode = 0;
        if (projectCommand(arguments, exitCode)) return exitCode;
        std::vector<char*> rewritten = {argv[0]};
        for (auto& argument : arguments) rewritten.push_back(argument.data());

        // Парсинг аргументов
        CLIOptions options = parseArgs(static_cast<int>(rewritten.size()), rewritten.data());
        setProgramArguments(options.inputFile, options.programArgs);
        CodeGenContext::TestMode = options.testMode;
        if (!options.target.empty()) Lexer::targetOS = options.target;
        // Пока --target только проверяет: рантайм и сборщик мусора собраны под хост
        if (Lexer::targetOS != Lexer::hostOS() && (options.runJIT || options.compileExecutable || options.runTests)) {
            std::cerr << "Error: --target " << Lexer::targetOS << " only checks the program on " << Lexer::hostOS()
                      << "; running and building for another OS is not supported yet." << std::endl;
            return 1;
        }

        // Тесты фронтенда
        if (options.verify && (options.runTests || (options.inputFile.empty() && ui::isTerminal(stdin))))
            ErrorEngine::getInstance().fail({.message = "--verify expects a program file or piped source"});
        if (options.runTests) {
            std::string self = loader::getExecutableDir() + "/" + std::filesystem::path(argv[0]).filename().string();
            return runFrontendTests({self, "--check-file"}, {self, "run"}, loader::findTestsPath(), options.verbose, options.inputFile);
        }

        // Без файла в терминале: интерактивная сессия. Ввод из конвейера по-прежнему читается как программа
        if (options.inputFile.empty() && !options.compileExecutable && ui::isTerminal(stdin)) {
            return runRepl();
        }

        // Сколько всего стадий, зависит от режима: см. вызовы ui::stage
        const int stageCount = options.runJIT ? 8 : options.compileExecutable ? 9 : 5;
        ui::pipelineBegin(stageCount + (options.verify ? 3 : 0), options.compileExecutable);
        if (options.showTimings) ui::printTimingsAtExit();

        // Чтение кода
        std::string sourceCode = readSourceCode(options.inputFile);
        
        // Токенизация
        auto tokens = tokenizeSource(sourceCode, options.showTokens, options.inputFile);

        // Парсинг и линковка
        auto combinedAST = parseAndLinkModules(tokens, options.inputFile, options.showAST);

        // Семантический анализ
        combinedAST = symanticParseModule(combinedAST, options.showSymantic, options);
        if (options.verify || options.compileExecutable) warnPluginMemory(*combinedAST);
        if (options.verify) verifyContracts(*combinedAST, options);
        
        // Выполнение только если указан флаг --run или run
        if (options.runJIT) {
            std::string currentFilePath = std::filesystem::current_path().string();
            int exitCode = runProgram(combinedAST, currentFilePath, options.showAST, options.offOptimization);
            return exitCode == RUN_FAILED ? 1 : exitCode;
        }

        if (options.compileExecutable) {
            // Компиляция в исполняемый файл
            std::string outputFile = options.ExecutableFile.empty() ? "output" : options.ExecutableFile;
            if (!compileToExecutable(combinedAST, outputFile, options.offOptimization)) {
                return 1;
            }
            ui::pipelineStop();
            std::cout << ui::style(stdout, ui::ACCENT) << "Build finished." << ui::style(stdout, ui::RESET)
                      << " Executable: " << ui::style(stdout, ui::BOLD) << outputFile << ui::style(stdout, ui::RESET) << std::endl;
            return 0;
        }
        
        ui::pipelineStop();

        if (options.effectsJson || options.effects || options.fixEffects) return 0;
        // Если --run не указан, просто завершаем работу после анализа
        std::cout << ui::style(stdout, ui::ACCENT) << "Analysis finished." << ui::style(stdout, ui::RESET)
                  << " Use run to execute the program." << std::endl;
        
    } catch (const std::exception& e) {
        ui::pipelineStop();

        // Ошибки компиляции уже напечатаны, у них пустой текст
        if (e.what()[0] != '\0') std::cerr << ui::style(stderr, ui::RED) << e.what() << ui::style(stderr, ui::RESET) << std::endl;
        return 1;
    }
    
    return 0;
}