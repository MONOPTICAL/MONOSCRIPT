#include "headers/cli.h"
#include "headers/ui.h"
#include "../lexer/headers/Lexer.h"
#include <filesystem>
#include <iostream>
#include <fstream>

void printHelp(const char* programName) {
    const std::string name = std::filesystem::path(programName).filename().string();
    const std::string bold = ui::style(stdout, ui::WHITE) + ui::style(stdout, ui::BOLD), accent = ui::style(stdout, ui::ACCENT), dim = ui::style(stdout, ui::DIM), reset = ui::style(stdout, ui::RESET);

    auto option = [&](const std::string& flag, const std::string& text) {
        std::cout << "  " << accent << flag << reset << std::string(flag.size() < 24 ? 24 - flag.size() : 1, ' ') << text << "\n";
    };

    ui::printBanner(stdout);
    std::cout << "\n" << bold << "USAGE" << reset << "\n"
              << "  " << name << " [OPTIONS] [FILE]\n\n"
              << bold << "RUN" << reset << "\n";
    option("run FILE", "Run a program through the JIT");
    option("--compile OUT FILE", "Build a native executable");
    option("test FILE", "Run the @test functions of a program");
    option("plugin build FILE", "Wrap a C library into a .wasm plugin by its extern declaration");
    option("--offOptimization", "Run or build without LLVM optimization");
    option("--target OS", "Check the program for linux or windows");
    option("--timings", "Show how long each compiler stage took");
    std::cout << "\n" << bold << "PROJECT" << reset << "\n";
    option("new NAME", "Create a project in a new folder");
    option("init", "Make a project of the current folder");
    option("run [-- ARGS]", "Run the project");
    option("build", "Build the project into build/");
    option("test", "Run all @test functions of the project");
    option("check", "Check the project without running it");
    option("clean", "Delete build/");
    std::cout << "\n" << bold << "INSPECT" << reset << "\n";
    option("--effects", "Show effect inference and missing declarations");
    option("--effects-strict", "Require explicit effect declarations in the input file");
    option("--effects-json", "Print machine-readable effects");
    option("--fix-effects", "Add missing effect declarations to the input file");
    option("--verify", "MONOSAFE: check contracts, loops and buffer bounds with CFG + Z3");
    option("--verify-strict", "Also reject possible violations and unresolved checks");
    std::cout << "  " << dim << "ms --verify run FILE   |   ms --verify --compile OUT FILE\n"
              << "  --verbose lists findings, --timings shows the analysis stages" << reset << "\n";
    option("--tokens", "Show tokens");
    option("--ast", "Show AST");
    option("--semantic", "Show semantic analysis");
    std::cout << "\n" << bold << "TEST" << reset << "\n";
    option("--run_tests [FILTER]", "Run the test suite, FILTER selects tests by path");
    option("--verbose", "Show every test or MONOSAFE finding");
    std::cout << "\n" << bold << "OTHER" << reset << "\n";
    option("--version", "Show the version");
    std::cout << "\n" << dim << "  Without FILE: an interactive session in a terminal, otherwise the source is read from standard input." << reset << "\n" << std::endl;
}

CLIOptions parseArgs(int argc, char* argv[]) {
    CLIOptions options;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        // После файла программы всё принадлежит ей, как у go run и python: флаги компилятора пишут до файла
        if (!options.inputFile.empty() && options.runJIT && !options.testMode) {
            options.programArgs.push_back(arg);
            continue;
        }
        if (arg == "--help") {
            printHelp(argv[0]);
            exit(0);
        } else if (arg == "--version") {
            std::cout << "monoscript " << MS_VERSION << std::endl;
            exit(0);
        } else if (arg == "--effects") {
            options.effects = true;
        } else if (arg == "--effects-strict") {
            options.effectsStrict = true;
        } else if (arg == "--effects-json") {
            options.effectsJson = true;
        } else if (arg == "--fix-effects") {
            options.fixEffects = true;
        } else if (arg == "--verify") {
            options.verify = true;
        } else if (arg == "--verify-strict") {
            options.verifyStrict = options.verify = true;
        } else if (arg == "--not-verify") {
            options.verify = false;
        } else if (arg == "--tokens") {
            options.showTokens = true;
        } else if (arg == "--ast") {
            options.showAST = true;
        } else if (arg == "--semantic" || arg == "--symantic") {
            options.showSymantic = true;
        } else if (arg == "--run" || arg == "run") {
            options.runJIT = true;
        } else if (arg == "test") {
            options.testMode = options.runJIT = true;
        } else if (arg == "--compile") {
            options.compileExecutable = true;
            if (i + 1 < argc) {
                options.ExecutableFile = argv[++i];
            } else {
                std::cerr << "Error: --compile requires an output file name." << std::endl;
                exit(1);
            }
        } else if (arg == "--target") {
            if (i + 1 >= argc || !Lexer::knownOS(argv[i + 1])) {
                std::cerr << "Error: --target expects linux or windows." << std::endl;
                exit(1);
            }
            options.target = argv[++i];
        } else if (arg == "--offOptimization") {
            options.offOptimization = true;
        } else if (arg == "--timings") {
            options.showTimings = true;
        } else if (arg == "--run_tests") {
            options.runTests = true;
        } else if (arg == "--verbose") {
            options.verbose = true;
        } else if (arg[0] != '-') {
            options.inputFile = arg;
        } else {
            std::cerr << "Unknown option: " << arg << std::endl;
            exit(1);
        }
    }
    
    if (!options.showTokens && !options.showAST && !options.showSymantic) {
        options.showTokens = options.showAST = options.showSymantic = false;
    }

    if ((options.effectsJson || options.fixEffects) && (options.runJIT || options.compileExecutable ||
        options.showTokens || options.showAST || options.showSymantic || options.runTests ||
        (options.effectsJson && options.fixEffects)))
        throw std::runtime_error("Use --effects-json or --fix-effects in standalone analysis mode");
    if (options.fixEffects && options.inputFile.empty())
        throw std::runtime_error("--fix-effects requires a file");
    return options;
}

std::string readSourceCode(const std::string& inputFile) {
    std::string sourceCode;
    ui::stage("Reading the source file");
    
    if (!inputFile.empty()) {
        std::ifstream file(inputFile);
        if (!file) {
            std::cerr << "Error: could not open file " << inputFile << std::endl;
            exit(1);
        }
        std::string line;
        while (std::getline(file, line)) {
            sourceCode += line + "\n";
        }
    } else {
        std::string line;
        while (std::getline(std::cin, line)) {
            sourceCode += line + "\n";
        }
    }
    
    return sourceCode;
}