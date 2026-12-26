// Раннер тестов фронтенда. Каждый .ms с директивой проверки запускается в отдельном процессе,
// чтобы segfault компилятора ронял один тест, а не весь прогон.
//
// Директивы пишутся комментариями в самом .ms:
//   // expect: ok                  код должен быть принят
//   // expect: no-crash            можно принять или отвергнуть, но нельзя упасть
//   // expect-error:               должна быть любая ошибка компиляции
//   // expect-error: текст         в выводе должен быть этот текст
//   // expect-error: 9: текст      ошибка на строке 9 (текст необязателен)
//   // expect-parse: (- (- 10 3) 2) в разборе должно быть это S-выражение, семантика не запускается
//   // expect-output: текст        программа при запуске печатает эту строку, директив может быть несколько,
//                                  строки проверяются по порядку; без LLVM такой тест пропускается
//   // expect-runtime-error: текст программа запускается и останавливается с этим сообщением и кодом 101,
//                                  без LLVM такой тест пропускается
//   // expect-start-error: текст   программу не удаётся запустить: компилятор выходит с этим сообщением и кодом 1,
//                                  без LLVM такой тест пропускается
//   // expect-quiet                на успехе компилятор ничего не печатает
//   // xfail: причина              известный баг: падение не ломает прогон
//   // args: a b                    аргументы программы для запуска (os.args), через пробел
//   // target: windows              проверить для другой ОС: ветки comptime if target.os выбираются под неё,
//                                  программа не запускается, поэтому только с expect: ok или expect-error
//
// Тесты с запуском выполняются дважды: через JIT и через --compile. Код выхода и вывод должны совпасть с ожидаемым.
//
// Файлы без директив считаются вспомогательными (например, импортируемые модули).
// Если xfail-тест вдруг прошёл, это ошибка прогона: баг починен, пометку надо убрать.
#include "headers/test_runner.h"
#include "headers/ast_tools.h"
#include "headers/cli.h"
#include "headers/ui.h"
#include "headers/symantic.h"
#include "../lexer/headers/Lexer.h"
#include "../parser/headers/Parser.h"
#include "../includes/termcolor.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "headers/process.h"

namespace fs = std::filesystem;

// --- Проверка одного файла ---

static std::string show(const std::shared_ptr<ASTNode>& node);

static std::string showRaw(const std::shared_ptr<ASTNode>& node)
{
    if (!node) return "nil";
    if (auto n = std::dynamic_pointer_cast<NumberNode>(node)) return std::to_string(n->value);
    if (auto n = std::dynamic_pointer_cast<FloatNumberNode>(node)) return std::to_string(n->value);
    if (auto n = std::dynamic_pointer_cast<StringNode>(node)) return "\"" + n->value + "\"";
    if (auto n = std::dynamic_pointer_cast<IdentifierNode>(node)) return n->name;
    if (std::dynamic_pointer_cast<NoneNode>(node)) return "none";
    if (std::dynamic_pointer_cast<NullNode>(node)) return "null";
    if (auto n = std::dynamic_pointer_cast<BinaryOpNode>(node))
        return "(" + n->op + " " + show(n->left) + " " + show(n->right) + ")";
    if (auto n = std::dynamic_pointer_cast<UnaryOpNode>(node); n && n->castType)
        return "(cast " + n->castType->toString() + " " + show(n->operand) + ")";
    if (auto n = std::dynamic_pointer_cast<UnaryOpNode>(node))
        return "(" + n->op + " " + show(n->operand) + ")";
    if (auto n = std::dynamic_pointer_cast<CallNode>(node))
    {
        std::string result = "(call " + n->callee;
        for (const auto& arg : n->arguments) result += " " + show(arg);
        return result + ")";
    }
    if (auto n = std::dynamic_pointer_cast<AccessExpression>(node))
    {
        std::string result = "(access " + show(n->expression);
        for (auto next = std::dynamic_pointer_cast<AccessExpression>(n->nextAccess); next;
             next = std::dynamic_pointer_cast<AccessExpression>(next->nextAccess))
            result += " " + show(next->expression);
        return result + ")";
    }
    if (auto n = std::dynamic_pointer_cast<VariableAssignNode>(node))
        return "(var " + n->name + " " + show(n->expression) + ")";
    if (auto n = std::dynamic_pointer_cast<VariableReassignNode>(node))
        return "(set " + n->name + " " + show(n->expression) + ")";
    if (auto n = std::dynamic_pointer_cast<ReturnNode>(node))
        return "(return " + show(n->expression) + ")";
    if (auto n = std::dynamic_pointer_cast<BlockNode>(node))
    {
        std::string result = "(block";
        for (const auto& statement : n->statements) result += " " + show(statement);
        return result + ")";
    }
    return "(?)";
}

static std::string show(const std::shared_ptr<ASTNode>& node)
{
    if (node && node->implicitCastTo)
        return "(cast " + node->implicitCastTo->toString() + " " + showRaw(node) + ")";
    return showRaw(node);
}

// Лексер -> парсер, тела функций печатаются как S-выражения
static int parseOnly(const std::string& file)
{
    Lexer lexer(readSourceCode(file));
    lexer.tokenize();
    Parser parser(lexer.getTokens(), file);
    auto program = parser.parse();

    for (const auto& node : program->body)
    {
        auto function = std::dynamic_pointer_cast<FunctionNode>(node);
        if (!function) continue;
        auto body = std::dynamic_pointer_cast<BlockNode>(function->body);
        if (!body) continue;
        for (const auto& statement : body->statements)
            std::cout << show(statement) << "\n";
    }
    return 0;
}

int checkMain(int argc, char* argv[])
{
    try
    {
        // --target OS выбирает ветки comptime, как у основного ms
        if (argc >= 3 && std::string(argv[1]) == "--target")
        {
            if (!Lexer::knownOS(argv[2]))
            {
                std::cerr << "--target expects linux or windows" << std::endl;
                return 2;
            }
            Lexer::targetOS = argv[2];
            argv += 2;
            argc -= 2;
        }

        if (argc == 3 && std::string(argv[1]) == "--parse-only")
            return parseOnly(argv[2]);

        if (argc != 2)
        {
            std::cerr << "Usage: " << argv[0] << " [--target OS] [--parse-only] FILE" << std::endl;
            return 2;
        }

        std::string file = argv[1];
        auto tokens = tokenizeSource(readSourceCode(file), false, file);
        auto program = parseAndLinkModules(tokens, file, false);
        symanticParseModule(program, false);
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    return 0;
}

// --- Раннер ---

struct TestCase
{
    fs::path path;
    std::string expect;                   // ok, no-crash, error, parse или run
    int errorLine = 0;
    std::string errorText;
    std::vector<std::string> parseChecks;
    std::vector<std::string> outputChecks;
    bool quiet = false;
    std::string xfail;
    std::vector<std::string> args; // // args: a b
    std::string target;            // // target: windows, только для проверки без запуска
};

struct RunResult
{
    int exitCode;
    std::string output;
    bool built = false; // Для runCompiled: файл собрался и запускался, вывод принадлежит программе
};

static std::string trim(const std::string& value)
{
    const std::string whitespace = " \t\r\n";
    size_t first = value.find_first_not_of(whitespace);
    if (first == std::string::npos) return "";
    return value.substr(first, value.find_last_not_of(whitespace) - first + 1);
}

static bool startsWith(const std::string& value, const std::string& prefix)
{
    return value.rfind(prefix, 0) == 0;
}

// Длинное число считается текстом ошибки, а не номером строки
static bool isLineNumber(const std::string& value)
{
    return !value.empty() && value.size() <= 6 &&
           std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isdigit(c); });
}

// false - в файле нет директив проверки, это не тест
static bool loadTest(const fs::path& path, TestCase& test)
{
    test.path = path;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line))
    {
        line = trim(line);
        if (startsWith(line, "// expect: "))
            test.expect = trim(line.substr(11));
        else if (startsWith(line, "// expect-error:"))
        {
            test.expect = "error";
            std::string rest = trim(line.substr(16));
            size_t colon = rest.find(':');
            if (colon != std::string::npos && isLineNumber(rest.substr(0, colon)))
            {
                test.errorLine = std::stoi(rest.substr(0, colon));
                rest = trim(rest.substr(colon + 1));
            }
            else if (isLineNumber(rest))
            {
                test.errorLine = std::stoi(rest);
                rest.clear();
            }
            test.errorText = rest;
        }
        else if (startsWith(line, "// expect-parse: "))
        {
            test.expect = "parse";
            test.parseChecks.push_back(trim(line.substr(17)));
        }
        else if (startsWith(line, "// expect-output: "))
        {
            test.expect = "run";
            test.outputChecks.push_back(trim(line.substr(18)));
        }
        else if (startsWith(line, "// expect-runtime-error: "))
        {
            test.expect = "runtime-error";
            test.errorText = trim(line.substr(25));
        }
        else if (startsWith(line, "// expect-start-error: "))
        {
            test.expect = "start-error";
            test.errorText = trim(line.substr(23));
        }
        else if (line == "// expect-quiet")
            test.quiet = true;
        else if (startsWith(line, "// xfail: "))
            test.xfail = trim(line.substr(10));
        else if (startsWith(line, "// target: "))
            test.target = trim(line.substr(11));
        else if (startsWith(line, "// args: "))
        {
            std::istringstream words(line.substr(9));
            for (std::string word; words >> word;) test.args.push_back(word);
        }
    }
    return !test.expect.empty();
}

// Windows запускает процессы медленнее, а отказ в подключении сама повторяет ещё две секунды
#ifdef _WIN32
#define TEST_SECONDS 40
#else
#define TEST_SECONDS 10
#endif

// Запуск из папки теста: линкер ищет импортируемые модули рядом
static RunResult runInTestDir(const std::vector<std::string>& command, const TestCase& test)
{
    const ProcessResult process = runProcess(command, test.path.parent_path().string(), TEST_SECONDS);
    return RunResult{process.exitCode, process.output};
}

static RunResult runCheck(const std::vector<std::string>& command_, const TestCase& test)
{
    std::vector<std::string> command = command_;
    if (!test.target.empty()) { command.push_back("--target"); command.push_back(test.target); }
    if (test.expect == "parse") command.push_back("--parse-only");
    command.push_back(test.path.filename().string());
    // Аргументы программы идут после файла и только при запуске: без run ms принял бы их за ещё один файл
    if (std::find(command_.begin(), command_.end(), "run") != command_.end())
        command.insert(command.end(), test.args.begin(), test.args.end());
    return runInTestDir(command, test);
}

// Собирает тест через --compile и запускает готовый файл. Если собрать не вышло, в результате ошибка компилятора
static RunResult runCompiled(const std::string& compiler, const TestCase& test, bool offOptimization = false)
{
    const fs::path binary = fs::temp_directory_path() / ("ms_test_" + std::to_string(currentProcessId()) + "_" +
                                                         test.path.stem().string() + (offOptimization ? "_O0" : ""));

    std::vector<std::string> command = {compiler};
    if (offOptimization) command.push_back("--offOptimization");
    command.push_back("--compile");
    command.push_back(binary.string());
    RunResult result = runCheck(command, test);
    if (result.exitCode == 0)
    {
        std::vector<std::string> invocation = {binary.string()};
        invocation.insert(invocation.end(), test.args.begin(), test.args.end());
        result = runInTestDir(invocation, test);
        result.built = true;
    }

    // Если сборка упала, компилятор оставляет промежуточные файлы
    std::error_code ignored;
    for (const char* suffix : {"", ".ll", ".o", ".exe"}) // gcc на Windows сам дописывает .exe
        fs::remove(binary.string() + suffix, ignored);
    return result;
}

// Место ошибки печатается строкой "--> file.ms:9:5" (в REPL "--> line 9:5"): строка это предпоследнее число
static bool hasErrorOnLine(const std::string& output, int line)
{
    std::istringstream lines(output);
    for (std::string text; std::getline(lines, text);) {
        const size_t arrow = text.find("--> ");
        if (arrow == std::string::npos) continue;
        std::string location = trim(text.substr(arrow + 4));
        if (location.starts_with("line ")) location = ":" + location.substr(5);
        std::vector<std::string> parts;
        for (size_t start = 0, colon; ; start = colon + 1) {
            colon = location.find(':', start);
            parts.push_back(location.substr(start, colon == std::string::npos ? std::string::npos : colon - start));
            if (colon == std::string::npos) break;
        }
        if (parts.size() >= 3 && parts[parts.size() - 2] == std::to_string(line)) return true; // file:9:5
        if (parts.size() == 2 && parts.back() == std::to_string(line)) return true;              // колонка неизвестна: file:9
    }
    return false;
}

// Такой код выхода у программы, остановленной ошибкой выполнения (ms_panic в mono/rt.d)
constexpr int RUNTIME_ERROR_CODE = 101;

// Пустая строка - тест прошёл, иначе причина провала
static std::string evaluate(const TestCase& test, const RunResult& run)
{
    if (run.exitCode == 124) return "hung (" + std::to_string(TEST_SECONDS) + " s timeout)";

    // Программа дошла до конца: код выхода теперь её собственный, это не ошибка компилятора.
    // Строки вывода ищем по порядку: между ними может быть отладочный вывод
    const bool programFinished = run.output.find(" exited with code ") != std::string::npos;
    if (test.expect == "run" && (programFinished || run.exitCode == 0)) {
        std::istringstream programOutput(run.output);
        std::string programLine;
        size_t nextOutputCheck = 0;
        while (nextOutputCheck < test.outputChecks.size() && std::getline(programOutput, programLine))
            if (trim(programLine) == test.outputChecks[nextOutputCheck]) ++nextOutputCheck;
        if (nextOutputCheck < test.outputChecks.size())
            return "output is missing the line: " + test.outputChecks[nextOutputCheck];
        return "";
    }

    if (test.expect == "runtime-error")
    {
        if (run.exitCode != RUNTIME_ERROR_CODE)
            return "expected a runtime error with code " + std::to_string(RUNTIME_ERROR_CODE) + ", exit code " + std::to_string(run.exitCode);
        if (run.output.find(test.errorText) == std::string::npos)
            return "output is missing the text: " + test.errorText;
        return "";
    }

    if (run.exitCode == RUNTIME_ERROR_CODE && test.expect == "run")
        return "unexpected runtime error";

    if (run.exitCode != 0 && run.exitCode != 1)
        return "compiler crashed, exit code " + std::to_string(run.exitCode);

    if (test.expect == "no-crash") return "";

    if (test.expect == "start-error")
    {
        if (run.exitCode == 0) return "expected the program not to start";
        if (run.output.find(test.errorText) == std::string::npos)
            return "output is missing the text: " + test.errorText;
        return "";
    }

    if (test.expect == "error")
    {
        if (run.exitCode == 0) return "expected a compile error, but the code was accepted";
        if (test.errorLine != 0 && !hasErrorOnLine(run.output, test.errorLine))
            return "error is not on line " + std::to_string(test.errorLine);
        if (!test.errorText.empty() && run.output.find(test.errorText) == std::string::npos)
            return "output is missing the text: " + test.errorText;
        return "";
    }

    if (run.exitCode != 0) return "expected success, but the code was rejected";

    for (const auto& check : test.parseChecks)
        if (run.output.find(check) == std::string::npos)
            return "parse output is missing: " + check;

    // В Debug-сборке отладочный вывод разрешён
    if (!DEBUG && test.quiet && !trim(run.output).empty()) return "the compiler printed something on success";
    if (test.expect != "ok" && test.expect != "parse" && test.expect != "run") return "unknown expect directive: " + test.expect;
    return "";
}

static void printOutput(const std::string& output)
{
    std::istringstream stream(output);
    std::string line;
    int shown = 0;
    while (std::getline(stream, line) && shown++ < 15)
        std::cout << "      " << termcolor::grey << "| " << line << termcolor::reset << "\n";
}

// --- Отчёт ---

enum class TestStatus { Passed, KnownBug, Fixed, Failed, Skipped };

struct ReportEntry
{
    std::string name;
    TestStatus status;
    std::string reason;
    std::string location;
    std::string failure;
    std::string output;
};

// "описание, Lexer.cpp:144" -> описание и место в коде
static void splitReason(const std::string& xfail, std::string& reason, std::string& location)
{
    size_t comma = xfail.rfind(", ");
    if (comma != std::string::npos && xfail.find(".cpp", comma) != std::string::npos)
    {
        reason = xfail.substr(0, comma);
        location = xfail.substr(comma + 2);
    }
    else
        reason = xfail;
}

// Ширина в символах, а не байтах: в именах может быть кириллица
static size_t displayWidth(const std::string& value)
{
    return std::count_if(value.begin(), value.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; });
}

static std::string padRight(const std::string& value, size_t width)
{
    size_t current = displayWidth(value);
    return current >= width ? value : value + std::string(width - current, ' ');
}

static std::string groupTitle(const std::string& group)
{
    static const std::map<std::string, std::string> titles = {
        {"crash", "Compiler crashes"},
        {"parser", "Parser"},
        {"lexer", "Lexer"},
        {"types", "Type checks"},
        {"lib", "Standard library"},
        {"rejected_valid", "Valid code accepted"},
        {"unfinished", "Unfinished"},
        {"modules", "Modules"},
        {"diagnostics", "Diagnostics"},
        {"examples", "Examples"},
        {"ok", "Control: already works"},
        {"run", "Running programs"},
        {"stress", "Stress: load and optimization levels"},
    };
    auto it = titles.find(group);
    if (it != titles.end()) return it->second;
    return group.empty() ? "Ungrouped" : group;
}

static void printGroup(const std::string& group, const std::vector<ReportEntry>& entries, bool verbose)
{
    size_t nameWidth = 0, locationWidth = 0;
    int passed = 0, skipped = 0;
    for (const auto& entry : entries)
    {
        if (entry.status == TestStatus::Skipped) { ++skipped; continue; }
        if (entry.status == TestStatus::Passed) { ++passed; if (!verbose) continue; }
        nameWidth = std::max(nameWidth, displayWidth(entry.name));
        locationWidth = std::max(locationWidth, displayWidth(entry.location));
    }

    if (skipped == static_cast<int>(entries.size()))
    {
        std::cout << "\n" << termcolor::grey << "- " << groupTitle(group) << "  " << skipped
                  << " skipped: needs a build with LLVM, run ./ms --run_tests" << termcolor::reset << "\n";
        return;
    }

    const bool allPassed = passed + skipped == static_cast<int>(entries.size());
    std::cout << "\n";
    if (allPassed) std::cout << termcolor::color<141> << "✓ ";
    else std::cout << termcolor::color<183> << "▲ ";
    std::cout << termcolor::bold << groupTitle(group) << termcolor::reset << termcolor::grey << "  "
              << passed << " of " << entries.size() << " passed" << termcolor::reset << "\n";

    for (const auto& entry : entries)
    {
        switch (entry.status)
        {
            case TestStatus::Skipped:
                continue;
            case TestStatus::Passed:
                if (!verbose) continue;
                std::cout << "  " << termcolor::color<141> << "✓ " << termcolor::reset << entry.name << "\n";
                break;
            case TestStatus::KnownBug:
                std::cout << "  " << termcolor::color<183> << "• " << termcolor::reset << padRight(entry.name, nameWidth)
                          << "  " << termcolor::color<183> << padRight(entry.location, locationWidth) << termcolor::reset
                          << "  " << entry.reason << "\n";
                break;
            case TestStatus::Fixed:
                std::cout << "  " << termcolor::color<141> << "★ " << padRight(entry.name, nameWidth)
                          << "  fixed, remove the xfail mark" << termcolor::reset << "\n";
                break;
            case TestStatus::Failed:
                std::cout << "  " << termcolor::red << "✗ " << padRight(entry.name, nameWidth)
                          << "  " << entry.failure << termcolor::reset << "\n";
                printOutput(entry.output);
                break;
        }

        if (verbose && entry.status == TestStatus::KnownBug)
        {
            std::cout << "      " << termcolor::grey << entry.failure << termcolor::reset << "\n";
            printOutput(entry.output);
        }
    }
}

static void printSummary(int total, int passed, int knownBugs, int failed, int fixed, int skipped)
{
    const int barWidth = 40;
    const int filled = total > 0 ? passed * barWidth / total : 0;

    std::cout << "\n" << termcolor::grey << std::string(barWidth, '-') << termcolor::reset << "\n";
    std::cout << termcolor::color<141>;
    for (int i = 0; i < filled; ++i) std::cout << "█";
    std::cout << termcolor::color<60>;
    for (int i = filled; i < barWidth; ++i) std::cout << "░";
    std::cout << termcolor::reset << "  " << passed << " of " << total << "\n\n";

    std::cout << "  " << termcolor::color<141> << "Passed:      " << passed << termcolor::reset << "\n";
    std::cout << "  " << termcolor::color<183> << "Known bugs:  " << knownBugs << termcolor::reset << "\n";
    if (skipped > 0) std::cout << "  " << termcolor::grey << "Skipped:     " << skipped << " (needs a build with LLVM)" << termcolor::reset << "\n";
    if (fixed > 0) std::cout << "  " << termcolor::color<141> << "Fixed:       " << fixed << " (remove xfail)" << termcolor::reset << "\n";
    if (failed > 0) std::cout << "  " << termcolor::red << "Failed:      " << failed << termcolor::reset << "\n";

    std::cout << "\n";
    if (total == 0) std::cout << termcolor::red << termcolor::bold << "No tests found";
    else if (failed > 0 || fixed > 0) std::cout << termcolor::red << termcolor::bold << "Unexpected results";
    else std::cout << termcolor::color<141> << termcolor::bold << "No unexpected results";
    std::cout << termcolor::reset << std::endl;
}

int runFrontendTests(const std::vector<std::string>& checkCommand, const std::vector<std::string>& runCommand, const std::string& testsDirPath, bool verbose, const std::string& filter)
{
    const fs::path testsDir = fs::absolute(testsDirPath);
    if (!fs::is_directory(testsDir))
    {
        std::cerr << "Error: tests directory not found: " << testsDir.string() << std::endl;
        return 1;
    }

    std::vector<TestCase> tests;
    for (const auto& entry : fs::recursive_directory_iterator(testsDir))
    {
        if (!entry.is_regular_file() || entry.path().extension() != ".ms") continue;
        TestCase test;
        if (!loadTest(entry.path(), test)) continue;
        // На Windows путь с обратными косыми, а lib/ должен работать везде
        if (!filter.empty() && fs::relative(entry.path(), testsDir).generic_string().find(fs::path(filter).generic_string()) == std::string::npos) continue;
        tests.push_back(test);
    }
    std::sort(tests.begin(), tests.end(), [](const TestCase& a, const TestCase& b) { return a.path < b.path; });

    std::map<std::string, std::vector<ReportEntry>> groups;
    int passed = 0, knownBugs = 0, failed = 0, fixed = 0, skipped = 0;

    for (const auto& test : tests)
    {
        const fs::path relative = fs::relative(test.path, testsDir);
        ui::showProgress(passed + knownBugs + failed + fixed + skipped, static_cast<int>(tests.size()), failed + fixed, relative.string());
        const std::string group = relative.has_parent_path() ? relative.begin()->string() : "";

        ReportEntry entry;
        entry.name = relative.stem().string();

        const bool needsRun = test.expect == "run" || test.expect == "runtime-error" || test.expect == "start-error";
        if (needsRun && runCommand.empty())
        {
            entry.status = TestStatus::Skipped;
            ++skipped;
            groups[group].push_back(entry);
            continue;
        }

        const RunResult run = runCheck(needsRun ? runCommand : checkCommand, test);
        entry.failure = evaluate(test, run);
        entry.output = run.output;

        // Собранный файл должен вести себя так же, как JIT
        if (entry.failure.empty() && needsRun)
        {
            RunResult compiled = runCompiled(runCommand[0], test);
            const RunResult compiledRaw = compiled;
            entry.output = compiled.output;

            // Собранный файл не печатает строку о завершении, её печатает только ms run
            if (run.output.find(" exited with code ") != std::string::npos)
                compiled.output += "\n[ exited with code " + std::to_string(compiled.exitCode) + "]\n";

            if (compiled.exitCode != run.exitCode)
                entry.failure = "--compile: exit code " + std::to_string(compiled.exitCode) + ", through JIT " + std::to_string(run.exitCode);
            else if (const std::string failure = evaluate(test, compiled); !failure.empty())
                entry.failure = "--compile: " + failure;

            // Без оптимизаций программа обязана вести себя так же: иначе O2 что-то маскирует
            // (так прятался баг, где размер структуры и смещения полей считались по разным раскладкам)
            if (entry.failure.empty())
            {
                std::vector<std::string> unoptimized = {runCommand[0], "--offOptimization"};
                unoptimized.insert(unoptimized.end(), runCommand.begin() + 1, runCommand.end());
                const RunResult jitO0 = runCheck(unoptimized, test);
                entry.output = jitO0.output;
                if (jitO0.exitCode != run.exitCode)
                    entry.failure = "JIT --offOptimization: exit code " + std::to_string(jitO0.exitCode) + ", with O2 " + std::to_string(run.exitCode);
                else if (const std::string failure = evaluate(test, jitO0); !failure.empty())
                    entry.failure = "JIT --offOptimization: " + failure;
            }

            // Два собранных файла сравниваются целиком: в них нет отладочного вывода компилятора,
            // поэтому любая разница в выводе это разница в поведении программы
            if (entry.failure.empty())
            {
                const RunResult compiledO0 = runCompiled(runCommand[0], test, true);
                entry.output = compiledO0.output;
                if (compiledO0.exitCode != compiledRaw.exitCode)
                    entry.failure = "--compile --offOptimization: exit code " + std::to_string(compiledO0.exitCode) +
                                    ", with O2 " + std::to_string(compiledRaw.exitCode);
                // Если сборка не удалась, в выводе сообщения компилятора: они честно разные (стадии оптимизатора)
                else if (compiledO0.built != compiledRaw.built)
                    entry.failure = std::string("--compile --offOptimization: the build ") +
                                    (compiledO0.built ? "succeeded" : "failed") + ", with O2 it " + (compiledRaw.built ? "succeeded" : "failed");
                else if (compiledO0.built && compiledO0.output != compiledRaw.output)
                    entry.failure = "--compile --offOptimization: output differs from the O2 build";
            }
        }

        splitReason(test.xfail, entry.reason, entry.location);

        if (entry.failure.empty() && test.xfail.empty()) { entry.status = TestStatus::Passed; ++passed; }
        else if (entry.failure.empty()) { entry.status = TestStatus::Fixed; ++fixed; }
        else if (!test.xfail.empty()) { entry.status = TestStatus::KnownBug; ++knownBugs; }
        else { entry.status = TestStatus::Failed; ++failed; }

        groups[group].push_back(entry);
    }

    ui::clearProgress();

    std::cout << "\n" << termcolor::bold << "MONOSCRIPT: tests" << termcolor::reset << "\n";

    std::vector<std::string> order = {"crash", "parser", "lexer", "types", "lib", "examples", "rejected_valid", "unfinished", "modules", "diagnostics", "ok"};
    for (const auto& [group, entries] : groups)
        if (std::find(order.begin(), order.end(), group) == order.end())
            order.push_back(group);

    for (const auto& group : order)
    {
        auto it = groups.find(group);
        if (it != groups.end()) printGroup(group, it->second, verbose);
    }

    printSummary(static_cast<int>(tests.size()), passed, knownBugs, failed, fixed, skipped);

    return (failed == 0 && fixed == 0 && !tests.empty()) ? 0 : 1;
}
