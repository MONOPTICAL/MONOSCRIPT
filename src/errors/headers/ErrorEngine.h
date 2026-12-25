#pragma once

#include <string>
#include <vector>
#include <map>
#include <iostream> // Многие файлы получают iostream через этот заголовок
#include <memory>
#include "../../lexer/headers/Token.h"

// Внутреннее имя своей функции, если имя занято рантаймом: substr становится "own ::substr".
// Пробел не даёт совпасть ни с модулем, ни с функцией. Пользователю метку не показываем, её убирает shownName
inline const std::string OWN_PREFIX = "own ::";
inline std::string shownName(std::string text) {
    for (size_t at; (at = text.find(OWN_PREFIX)) != std::string::npos;) text.erase(at, OWN_PREFIX.size());
    return text;
}

// Одна ошибка или предупреждение, уже в координатах файла
struct Diagnostic {
    std::string kind = "error";  // error или warning
    std::string message;
    std::string hint;            // = hint: под кодом, пустая - без подсказки
    std::string file;            // путь файла, пустой в REPL
    int line = 0;                // настоящий номер строки в файле, 0 - неизвестен
    int column = -1;             // колонка символа с 0, -1 - неизвестна
    int width = 1;               // сколько символов подчеркнуть
    std::string fallbackSource;  // текст строки, если файл не прочитать (REPL)
};

// Печатает ошибки компилятора в стиле rustc:
//   error: Type mismatch: expected i32, got string
//     --> app.ms:5:13
//      │
//    5 │ |   i32 x = "str"
//      │             ^^^^^
//      = hint: ...
// Узлы AST хранят номер строки в общей таблице токенов всех файлов и номер токена в ней.
// Отсюда движок находит файл, настоящую строку и колонку: токены сверяются с текстом файла
class ErrorEngine {
public:
    ErrorEngine(const ErrorEngine&) = delete;
    ErrorEngine& operator=(const ErrorEngine&) = delete;

    static ErrorEngine& getInstance() {
        static ErrorEngine instance;
        return instance;
    }

    // tokens - строки токенов: сначала главного файла, потом модулей. files - файл каждой строки
    void initialize(const std::vector<std::vector<Token>>& tokensParam, const std::vector<std::string>& filesParam, const std::string& mainFileParam) {
        tokens = &tokensParam;
        files = &filesParam;
        mainFile = mainFileParam;
        errorCount = 0;
        warningCount = 0;
    }

    // Без исходника: ошибки печатаются без строки кода
    void initialize() {
        tokens = nullptr;
        files = nullptr;
        errorCount = 0;
        warningCount = 0;
    }

    // line и column из узла AST: строка общей таблицы и номер токена в ней. Печатает и бросает пустой runtime_error
    [[noreturn]] void report(int line, int column, const std::string& module, const std::string& message, const std::string& errorType = "Error");
    [[noreturn]] void reportWithHint(int line, int column, const std::string& module, const std::string& message, const std::string& hint, const std::string& errorType = "Error");
    // Предупреждение не останавливает компиляцию
    void warn(int line, int column, const std::string& message, const std::string& hint = "");

    // Печать готовой ошибки и остановка: так ошибаются парсер и линкер, у которых ещё нет общей таблицы
    [[noreturn]] void fail(const Diagnostic& diagnostic);
    void print(const Diagnostic& diagnostic);
    void note(const std::string& message, int line = -1, int column = -1);
    std::string location(int line) const;
    std::string fileOf(int line) const { return files && line >= 0 && line < static_cast<int>(files->size()) ? (*files)[line] : ""; }
    // Место токена tokenIndex в строке lineTokens файла file: настоящая строка, колонка и ширина
    Diagnostic locate(const std::string& file, const std::vector<Token>& lineTokens, int tokenIndex) const;

    // Настоящий номер строки в файле по номеру строки из узла AST
    int displayLine(int line) const;
    // Строка узла взята из comptime if
    bool platformLine(int line) const;

    int getErrorCount() const { return errorCount; }
    int getWarningCount() const { return warningCount; }

private:
    ErrorEngine() = default;

    const std::vector<std::vector<Token>>* tokens = nullptr;
    const std::vector<std::string>* files = nullptr;
    std::string mainFile;
    mutable std::map<std::string, std::vector<std::string>> sources; // Прочитанные файлы по пути
    int errorCount = 0;
    int warningCount = 0;

    Diagnostic fromNode(int line, int column) const;
    const std::vector<std::string>* sourceOf(const std::string& file) const;
};
