#include "headers/ErrorEngine.h"
#include "../CLI/headers/ui.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdexcept>

void ErrorEngine::report(int line, int column, const std::string& module, const std::string& message, const std::string& errorType) {
    reportWithHint(line, column, module, message, "", errorType);
}

void ErrorEngine::reportWithHint(int line, int column, const std::string&, const std::string& message, const std::string& hint, const std::string&) {
    Diagnostic diagnostic = fromNode(line, column);
    diagnostic.message = message;
    diagnostic.hint = hint;
    fail(diagnostic);
}

void ErrorEngine::warn(int line, int column, const std::string& message, const std::string& hint) {
    Diagnostic diagnostic = fromNode(line, column);
    diagnostic.kind = "warning";
    diagnostic.message = message;
    diagnostic.hint = hint;
    print(diagnostic);
    warningCount++;
}

void ErrorEngine::fail(const Diagnostic& diagnostic) {
    print(diagnostic);
    errorCount++;
    throw std::runtime_error(""); // Текст уже напечатан: main видит пустое сообщение и молчит
}

int ErrorEngine::displayLine(int line) const {
    if (tokens && line >= 0 && line < static_cast<int>(tokens->size()) && !(*tokens)[line].empty())
        return (*tokens)[line].front().line;
    return line + 1;
}

bool ErrorEngine::platformLine(int line) const {
    return tokens && line >= 0 && line < static_cast<int>(tokens->size()) && !(*tokens)[line].empty() &&
           (*tokens)[line].front().platform;
}

const std::vector<std::string>* ErrorEngine::sourceOf(const std::string& file) const {
    if (file.empty()) return nullptr;
    auto cached = sources.find(file);
    if (cached == sources.end()) {
        std::vector<std::string> lines;
        std::ifstream input(file);
        for (std::string text; std::getline(input, text);) {
            if (!text.empty() && text.back() == '\r') text.pop_back();
            lines.push_back(text);
        }
        cached = sources.emplace(file, std::move(lines)).first;
    }
    return cached->second.empty() ? nullptr : &cached->second;
}

Diagnostic ErrorEngine::fromNode(int line, int column) const {
    if (!tokens || line < 0 || line >= static_cast<int>(tokens->size())) {
        Diagnostic diagnostic;
        diagnostic.file = mainFile;
        return diagnostic;
    }
    const std::string file = files && line < static_cast<int>(files->size()) ? (*files)[line] : mainFile;
    return locate(file, (*tokens)[line], column);
}

Diagnostic ErrorEngine::locate(const std::string& file, const std::vector<Token>& lineTokens, int tokenIndex) const {
    Diagnostic diagnostic;
    diagnostic.file = file;
    if (lineTokens.empty()) return diagnostic;
    diagnostic.line = lineTokens.front().line;
    for (const auto& token : lineTokens) diagnostic.fallbackSource += token.value + " ";

    // Колонки лексера неточные: ищем токены по порядку в настоящей строке файла
    const auto* source = sourceOf(file);
    if (!source || diagnostic.line < 1 || diagnostic.line > static_cast<int>(source->size())) {
        // REPL: строки файла нет, подчёркиваем токен в склеенной строке
        int position = 0;
        for (int i = 0; i < static_cast<int>(lineTokens.size()); ++i) {
            if (i == tokenIndex) { diagnostic.column = position; diagnostic.width = static_cast<int>(lineTokens[i].value.size()); }
            position += static_cast<int>(lineTokens[i].value.size()) + 1;
        }
        return diagnostic;
    }
    const std::string& text = (*source)[diagnostic.line - 1];
    std::vector<int> starts, widths;
    size_t position = 0;
    for (const auto& token : lineTokens) {
        // Кусок многострочной строки в файле записан с \\ впереди: подчёркиваем вместе с ним
        const std::string needle = token.type == TokenType::LineString ? "\\\\" + token.value : token.source.empty() ? token.value : token.source;
        const size_t found = text.find(needle, position);
        if (found == std::string::npos) break;
        starts.push_back(static_cast<int>(found));
        widths.push_back(static_cast<int>(needle.size()));
        position = found + needle.size();
    }

    if (tokenIndex >= static_cast<int>(lineTokens.size()) && !starts.empty() && starts.size() == lineTokens.size()) {
        // Узел записал место после своего последнего токена: показываем конец строки
        diagnostic.column = starts.back() + widths.back();
        return diagnostic;
    }
    if (tokenIndex < 0 || tokenIndex >= static_cast<int>(starts.size())) return diagnostic;

    // Звено .name записывает место точки: подчёркиваем имя за ней
    if (lineTokens[tokenIndex].type == TokenType::Dot && tokenIndex + 1 < static_cast<int>(starts.size())) ++tokenIndex;
    diagnostic.column = starts[tokenIndex];
    int last = tokenIndex;
    // Место это первый токен строки после отступа: ошибка про весь оператор, подчёркиваем его до конца
    int first = 0;
    while (first < static_cast<int>(lineTokens.size()) && lineTokens[first].type == TokenType::Pipe) ++first;
    if (tokenIndex == first && starts.size() == lineTokens.size()) last = static_cast<int>(lineTokens.size()) - 1;
    // f(...) подчёркивается целиком, до парной скобки
    else if (lineTokens[tokenIndex].type == TokenType::Identifier && tokenIndex + 1 < static_cast<int>(lineTokens.size())
        && lineTokens[tokenIndex + 1].type == TokenType::LeftParen) {
        int depth = 0;
        for (int i = tokenIndex + 1; i < static_cast<int>(starts.size()); ++i) {
            if (lineTokens[i].type == TokenType::LeftParen) ++depth;
            else if (lineTokens[i].type == TokenType::RightParen && --depth == 0) { last = i; break; }
        }
    }
    diagnostic.width = starts[last] + widths[last] - diagnostic.column;
    return diagnostic;
}

// Путь для вывода: от текущей папки, если файл в ней, иначе как есть
static std::string displayPath(const std::string& file) {
    std::error_code error;
    const auto relative = std::filesystem::proximate(file, error);
    if (error || relative.empty()) return file;
    const std::string text = relative.generic_string();
    return text.starts_with("..") ? file : text;
}

void ErrorEngine::note(const std::string& message, int line, int column) {
    auto d = line < 0 ? Diagnostic{} : fromNode(line, column);
    d.kind = "note";
    d.message = message;
    print(d);
}

std::string ErrorEngine::location(int line) const {
    auto d = fromNode(line, 0);
    return (d.file.empty() ? "line " : displayPath(d.file) + ":") + std::to_string(displayLine(line));
}

static void renderDiagnostic(const Diagnostic& diagnostic, const std::vector<std::string>* source) {
    const bool isError = diagnostic.kind == "error";
    const std::string kindColor = ui::style(stderr, ui::BOLD) + ui::style(stderr, isError ? ui::RED : diagnostic.kind == "note" ? ui::CYAN : ui::YELLOW);
    const std::string reset = ui::style(stderr, ui::RESET);
    const std::string dim = ui::style(stderr, ui::DIM);
    const std::string accent = ui::style(stderr, ui::ACCENT);
    const std::string bold = ui::style(stderr, ui::BOLD);

    std::cerr << kindColor << diagnostic.kind << reset << bold << ": " << shownName(diagnostic.message) << reset << "\n";

    // Текст строки: из файла, а в REPL склеенный из токенов
    std::string code;
    if (source && diagnostic.line >= 1 && diagnostic.line <= static_cast<int>(source->size()))
        code = (*source)[diagnostic.line - 1];
    else
        code = diagnostic.fallbackSource;
    for (char& c : code) if (c == '\t') c = ' ';

    const std::string number = diagnostic.line > 0 ? std::to_string(diagnostic.line) : "";
    const std::string gutter(number.size() + 1, ' ');

    if (diagnostic.line > 0) {
        std::cerr << gutter << accent << "--> " << reset;
        if (!diagnostic.file.empty()) std::cerr << displayPath(diagnostic.file) << ":" << diagnostic.line;
        else std::cerr << "line " << diagnostic.line;
        if (diagnostic.column >= 0) std::cerr << ":" << diagnostic.column + 1;
        std::cerr << "\n";
    }

    if (diagnostic.line > 0 && !code.empty()) {
        std::cerr << gutter << dim << "│" << reset << "\n";
        std::cerr << dim << number << " │ " << reset << code << "\n";
        if (diagnostic.column >= 0) {
            const int width = std::max(1, std::min(diagnostic.width, static_cast<int>(code.size()) - diagnostic.column));
            std::cerr << gutter << dim << "│ " << reset << std::string(diagnostic.column, ' ')
                      << kindColor << std::string(width, '^') << reset << "\n";
        }
    }

    if (!diagnostic.hint.empty()) {
        std::cerr << gutter << ui::style(stderr, ui::CYAN) << bold << "= hint: " << reset << shownName(diagnostic.hint) << "\n";
    }
    std::cerr.flush();
}

void ErrorEngine::print(const Diagnostic& diagnostic) {
    if (diagnostic.kind == "error") ui::pipelineStop();
    ui::withDiagnostic([&] { renderDiagnostic(diagnostic, sourceOf(diagnostic.file)); });
}
