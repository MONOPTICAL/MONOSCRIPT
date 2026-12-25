#include "headers/Packages.h"
#include "../errors/headers/ErrorEngine.h"
#include "../lexer/headers/Lexer.h"
#include "../loader/headers/project.h"
#include "../parser/headers/EffectNames.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace fs = std::filesystem;
using Row = std::vector<Token>;
using Rows = std::vector<Row>;

namespace {

struct Names {
    std::set<std::string> renamed;   // структуры, enum, namespace и глобальные переменные
    std::set<std::string> functions; // функции верхнего уровня
    std::set<std::string> hidden;    // из них @private
    bool ownNamespace = false;       // [namespace]utils в пакете utils: второй раз имя не приклеиваем
};

bool is(const Row& row, size_t i, TokenType type) { return i < row.size() && row[i].type == type; }

size_t indentOf(const Row& row) {
    size_t indent = 0;
    while (is(row, indent, TokenType::Pipe)) ++indent;
    return indent;
}

// [struct]Item, [enum]Kind, [namespace]json, [extern]libc("c"): что объявляет строка, иначе ""
std::string declares(const Row& row, size_t indent) {
    if (!is(row, indent, TokenType::LeftBracket) || !is(row, indent + 2, TokenType::RightBracket) || !is(row, indent + 3, TokenType::Identifier)) return "";
    const std::string& kind = row[indent + 1].value;
    return kind == "struct" || kind == "enum" || kind == "namespace" || kind == "extern" ? kind : "";
}

// Имя в объявлении переменной или поля: i32 count = 0, x ^= 1, late string name @private. -1: это не объявление
int variableName(const Row& row, size_t indent) {
    if (indent >= row.size() || (row[indent].type != TokenType::Type && row[indent].type != TokenType::Identifier && row[indent].type != TokenType::Keyword)) return -1;
    int last = -1, depth = 0;
    for (size_t i = indent; i < row.size(); ++i) {
        const Token& token = row[i];
        if (token.type == TokenType::Operator && (token.value == "=" || token.value == "^=")) return last;
        if (token.type == TokenType::Label) break;
        if (token.type == TokenType::LeftParen || token.type == TokenType::LeftBracket) return -1; // вызов или индекс
        if (token.type == TokenType::Operator && token.value == "<") ++depth;
        else if (token.type == TokenType::Operator && token.value == ">") --depth;
        else if (token.type == TokenType::Identifier && depth == 0) last = static_cast<int>(i);
    }
    return last > static_cast<int>(indent) ? last : -1;
}

// [i32]count(...) и [T]first<T>(...): место имени функции или -1
int functionName(const Row& row, size_t indent) {
    if (!is(row, indent, TokenType::LeftBracket) || !declares(row, indent).empty()) return -1;
    int depth = 0;
    for (size_t i = indent; i < row.size(); ++i) {
        if (row[i].type == TokenType::LeftBracket) ++depth;
        if (row[i].type == TokenType::RightBracket && --depth == 0)
            return is(row, i + 1, TokenType::Identifier) && i + 2 < row.size() &&
                (row[i + 2].type == TokenType::LeftParen || row[i + 2].value == "<") ? static_cast<int>(i + 1) : -1;
    }
    return -1;
}

bool isImport(const Row& row) {
    return !row.empty() && ((row[0].type == TokenType::Keyword && row[0].value == "use") || row[0].type == TokenType::PipeArrow);
}

void collect(const Rows& rows, const std::string& package, Names& names) {
    for (const auto& row : rows) {
        if (row.empty() || indentOf(row) > 0 || isImport(row)) continue;
        if (const std::string kind = declares(row, 0); !kind.empty()) {
            if (kind == "namespace" && row[3].value == package) names.ownNamespace = true;
            else names.renamed.insert(row[3].value);
        } else if (const int function = functionName(row, 0); function >= 0) {
            names.functions.insert(row[function].value);
            for (const auto& token : row) if (token.value == "@private") names.hidden.insert(row[function].value);
        } else if (const int variable = variableName(row, 0); variable >= 0) names.renamed.insert(row[variable].value);
    }
    // Эти имена даёт сам язык: ? else: echo(error.error)
    for (const char* reserved : {"error", "result", "self"}) names.renamed.erase(reserved);
}

// Имена всего пакета: модуль может упомянуть структуру соседнего модуля
const Names& namesOf(const project::Package& package) {
    static std::map<std::string, Names> known;
    const auto [found, added] = known.try_emplace(package.name);
    if (!added) return found->second;
    for (const auto& folder : package.paths) {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(folder, ec)) {
            if (entry.path().extension() != ".ms") continue;
            std::ifstream file(entry.path());
            std::stringstream text;
            text << file.rdbuf() << "\n";
            Lexer lexer(text.str());
            lexer.sourcePath = entry.path().string();
            lexer.tokenize();
            collect(lexer.getTokens(), package.name, found->second);
        }
    }
    return found->second;
}

// Имена, объявленные внутри блока, ближе глобальных: Kind внутри [namespace]json это json.Kind.
// Возвращает такие имена для каждой строки
std::vector<std::set<std::string>> innerNames(const Rows& rows) {
    std::vector<std::set<std::string>> result(rows.size());
    std::vector<size_t> owners; // строки, внутри которых мы сейчас
    for (size_t i = 0; i < rows.size(); ++i) {
        const size_t indent = indentOf(rows[i]);
        while (!owners.empty() && indentOf(rows[owners.back()]) >= indent) owners.pop_back();
        if (indent > 0 && !owners.empty()) {
            const size_t owner = owners.back();
            std::string name;
            if (!declares(rows[i], indent).empty()) name = rows[i][indent + 3].value;
            else if (declares(rows[owner], indentOf(rows[owner])) == "namespace")
                if (const int variable = variableName(rows[i], indent); variable >= 0) name = rows[i][variable].value;
            if (!name.empty())
                for (size_t row = owner + 1; row < rows.size() && indentOf(rows[row]) >= indent; ++row) result[row].insert(name);
        }
        owners.push_back(i);
    }
    return result;
}

// Внутри зависимости: Item -> utils.Item
void prefixOwn(Rows& rows, const project::Package& package) {
    const Names& names = namesOf(package);
    const auto inner = innerNames(rows);
    std::vector<std::pair<size_t, std::string>> blocks; // отступ и вид объявления: struct, enum, extern
    for (size_t r = 0; r < rows.size(); ++r) {
        Row& row = rows[r];
        const size_t indent = indentOf(row);
        while (!blocks.empty() && blocks.back().first >= indent) blocks.pop_back();
        const std::string block = blocks.empty() || blocks.back().first + 1 != indent ? "" : blocks.back().second;
        const std::string kind = declares(row, indent);
        if (block != "enum") {
            const int field = block == "struct" ? variableName(row, indent) : -1; // к полю обращаются через точку
            const int function = functionName(row, indent);
            const bool import = isImport(row);
            int effects = 0; // глубина скобок внутри @effects(...)
            for (size_t i = indent; i < row.size(); ++i) {
                if (row[i].type == TokenType::Label && row[i].value == "@effects") effects = 1;
                else if (effects && row[i].type == TokenType::RightParen) effects = 0;
                if (row[i].type != TokenType::Identifier || !names.renamed.contains(row[i].value)) continue;
                if (static_cast<int>(i) == field || static_cast<int>(i) == function) continue;
                if (i > 0 && row[i - 1].type == TokenType::Dot) continue;
                if (import && row[i - 1].type != TokenType::Arrow) continue; // имя модуля или alias
                if (effects && (is(row, i + 1, TokenType::Dot) || effectNames.contains(row[i].value))) continue; // fs.read
                if (inner[r].contains(row[i].value)) continue;
                if (names.functions.contains(row[i].value) && is(row, i + 1, TokenType::LeftParen)) continue; // f() рядом с [namespace]f
                row[i].source = row[i].value;
                row[i].value = package.name + "." + row[i].value;
            }
        }
        if (!kind.empty()) blocks.push_back({indent, kind});
    }
}

// Снаружи: utils . Item -> utils.Item, если файл импортирует utils
void joinForeign(Rows& rows, const std::string& file, const project::Package& owner) {
    std::set<std::string> imported;
    for (const auto& row : rows)
        if (isImport(row))
            for (size_t i = 1; i < row.size(); ++i)
                if (owner.dependencies.contains(row[i].value) && (row[i - 1].type == TokenType::Comma || i == 1)) imported.insert(row[i].value);
    if (imported.empty()) return;

    for (auto& row : rows) {
        if (isImport(row)) continue;
        for (size_t i = 0; i + 2 < row.size(); ++i) {
            if (row[i].type != TokenType::Identifier || !imported.contains(row[i].value)) continue;
            if (i > 0 && row[i - 1].type == TokenType::Dot) continue;
            if (row[i + 1].type != TokenType::Dot || row[i + 2].type != TokenType::Identifier) continue;
            const Names& names = namesOf(*owner.dependencies.at(row[i].value));
            const std::string& name = row[i + 2].value;
            const bool hidden = names.hidden.contains(name) && !names.renamed.contains(name);
            if (hidden || (!names.renamed.contains(name) && !names.functions.contains(name))) {
                if (names.ownNamespace) continue; // utils.f это f из [namespace]utils
                Diagnostic diagnostic = ErrorEngine::getInstance().locate(file, row, static_cast<int>(i + 2));
                diagnostic.message = hidden ? "'" + name + "' is private in package '" + row[i].value + "'"
                                            : "Package '" + row[i].value + "' has no '" + name + "'";
                ErrorEngine::getInstance().fail(diagnostic);
            }
            row[i].value += "." + name;
            row.erase(row.begin() + i + 1, row.begin() + i + 3);
        }
    }
}

} // namespace

namespace packages {
void qualify(Rows& rows, const std::string& file, const project::Package* owner) {
    if (!owner) return;
    if (owner->dependency) prefixOwn(rows, *owner);
    if (!owner->dependencies.empty()) joinForeign(rows, file, *owner);
}
}
