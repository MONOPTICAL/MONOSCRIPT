#include "../errors/headers/ErrorEngine.h"
#include <filesystem>
#include "headers/Linker.h"
#include "../parser/headers/Parser.h" 
#include "../includes/ASTDebugger.hpp"
#include "../loader/headers/project.h"
#include "headers/Packages.h"
#include <algorithm>
#include <map>
#include <set>
#include <fstream>
#include <filesystem>
#include <iostream>

std::string moduleNameOf(const std::string& path); // TypeSymbolVisitor/Statements.cpp

Linker::Linker(const std::string& stdLibPath) : stdLibPath(stdLibPath) {}

bool Linker::addModule(const std::string& name, const std::string& path, std::shared_ptr<ProgramNode> ast) {
    if (modules.find(name) != modules.end()) {
        std::cerr << "Error: Module with name " << name << " already exists" << std::endl;
        return false;
    }
    
    ModuleContext module;
    module.name = name;
    module.path = path;
    module.ast = ast;
    
    modules[name] = module;
    return true;
}

void Linker::collectModuleInfo(ModuleContext& module) {
    if (module.processed) return;
    
    // Проходимся по AST модуля и собираем информацию
    for (auto& node : module.ast->body) {
        // Глобальные переменные
        if (auto varNode = std::dynamic_pointer_cast<VariableAssignNode>(node)) {
            VariableInfo info;
            info.node = varNode;
            info.type = varNode->type->toString();
            info.isConst = varNode->isConst;
            info.defined = true;
            module.globals[varNode->name] = info;
        }
        // Функции
        else if (auto funcNode = std::dynamic_pointer_cast<FunctionNode>(node)) {
            FunctionInfo info;
            info.node = funcNode;
            info.returnType = funcNode->returnType->toString();
            
            for (auto& param : funcNode->parameters) {
                info.params.push_back({param.first->toString(), param.second});
            }
            
            info.defined = true;
            module.functions[funcNode->name] = info;
        }
        // Функции namespace: импортируются по полному имени, use mono.core.strings -> strings.reverse
        else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node); ns && !ns->isEnum) {
            if (auto block = std::dynamic_pointer_cast<BlockNode>(ns->body))
                for (const auto& inner : block->statements)
                    if (auto function = std::dynamic_pointer_cast<FunctionNode>(inner); function && function->associated.empty())
                        module.namespaceFunctions.insert(ns->name + "." + function->name);
        }
        // Структуры
        else if (auto structNode = std::dynamic_pointer_cast<StructNode>(node)) {
            StructInfo info;
            info.node = structNode;
            info.defined = true;
            module.structs[structNode->name] = info;
        }
    }
    
    module.processed = true;
}

// Где в исходнике стоит имя из use: строка импорта может быть ниже самого use (блок |>)
Diagnostic Linker::locateImport(const ImportNode& importNode, const std::string& name) {
    Diagnostic diagnostic;
    int where = importNode.line, token = importNode.column;
    for (int line = std::max(importNode.line, 0); line < static_cast<int>(Tokens.size()) && line < importNode.line + 64; ++line) {
        bool found = false;
        for (size_t i = 0; i < Tokens[line].size() && !found; ++i)
            if (Tokens[line][i].value == name) { where = line; token = static_cast<int>(i); found = true; }
        if (found) break;
    }
    if (where >= 0 && where < static_cast<int>(Tokens.size()))
        diagnostic = ErrorEngine::getInstance().locate(TokenFiles[where], Tokens[where], token);
    return diagnostic;
}

bool Linker::processImports(ModuleContext& module) {
    
    // Проходимся по AST и обрабатываем импорты
    for (auto& node : module.ast->body) {
        if (auto importNode = std::dynamic_pointer_cast<ImportNode>(node)) {
            // use |> littletest внутри mono/std/_test/ это модуль mono._test.littletest: имя в use
            // переписывается на настоящее, по нему семантика ищет функции модуля
            std::map<std::vector<std::string>, std::string> resolvedPaths;
            for (const auto& [importPath, alias] : importNode->paths) {
                std::vector<std::string> path = importPath;
                if (!path.empty()) {
                    const std::string resolved = resolveModule(path[0], module);
                    if (resolved.empty()) {
                        Diagnostic diagnostic = locateImport(*importNode, path[0]);
                        diagnostic.message = "Module '" + path[0] + "' not found";
                        diagnostic.hint = path[0].starts_with("mono.")
                            ? "standard modules live in mono/std, for example: use |> mono.core.math"
                            : "a module is a file " + path[0] + ".ms next to " + std::filesystem::path(module.path).filename().string()
                              + (project::current() ? " or in a folder from build.paths" : "")
                              + "; standard modules start with mono., for example mono.core.math";
                        ErrorEngine::getInstance().fail(diagnostic);
                    }
                    path[0] = resolved;
                }
                resolvedPaths.insert({path, alias});
            }
            importNode->paths = resolvedPaths;

            for (const auto& [path, alias] : importNode->paths) {
                if (path.empty()) continue;
                
                std::string moduleName = path[0];
                collectModuleInfo(modules[moduleName]);

                // Если путь длиннее 1, значит импортируется конкретный символ
                if (path.size() > 1) {
                    std::string symbolName = path[1];
                    
                    // Проверяем, существует ли символ в модуле
                    if (!symbolExists(moduleName, symbolName)) {
                        // Имя в use: последняя часть пути, её и ищем в строке импорта
                        Diagnostic diagnostic = locateImport(*importNode, symbolName.substr(symbolName.rfind('.') + 1));
                        diagnostic.message = "'" + symbolName + "' is not a function, variable or struct of module '" + moduleName + "'";
                        diagnostic.hint = "check the name, or import the whole module: use " + moduleName;
                        ErrorEngine::getInstance().fail(diagnostic);
                    }
                    
                    // Добавляем импортированный символ
                    SymbolInfo symbol;
                    symbol.name = symbolName;
                    symbol.moduleName = moduleName;
                    symbol.type = getSymbolType(moduleName, symbolName);
                    
                    module.imports.push_back(symbol);
                }
                // Иначе импортируется весь модуль
                else {

                    // Добавляем все функции
                    for (const auto& [funcName, funcInfo] : modules[moduleName].functions) {
                        SymbolInfo symbol;
                        symbol.name = funcName;
                        symbol.moduleName = moduleName;
                        symbol.type = SymbolInfo::Type::FUNCTION;
                        
                        module.imports.push_back(symbol);
                    }
                    
                    // Добавляем все глобальные переменные
                    for (const auto& [varName, varInfo] : modules[moduleName].globals) {
                        SymbolInfo symbol;
                        symbol.name = varName;
                        symbol.moduleName = moduleName;
                        symbol.type = SymbolInfo::Type::VARIABLE;
                        
                        module.imports.push_back(symbol);
                    }
                    
                    // Добавляем все структуры
                    for (const auto& [structName, structInfo] : modules[moduleName].structs) {
                        SymbolInfo symbol;
                        symbol.name = structName;
                        symbol.moduleName = moduleName;
                        symbol.type = SymbolInfo::Type::STRUCT;
                        
                        module.imports.push_back(symbol);
                    }
                }
            }
        }
    }
    
    return true;
}

// Модуль проекта: рядом с импортирующим файлом, в папках из build.paths или в зависимости.
// Нашёлся в двух местах, значит ошибка: иначе порядок папок молча решал бы, какой config взять
std::string Linker::findInProject(const std::string& name, const std::string& nearby, const project::Package& owner) {
    std::vector<std::filesystem::path> found;
    const auto look = [&](const std::filesystem::path& file, const project::Package& package) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec)) return;
        // Ссылка наружу вывела бы код зависимости из-под её прав
        if (project::ownerOf(file) != &package)
            throw std::runtime_error("Module '" + name + "' leads outside of package '" + package.name + "': " + file.string());
        for (const auto& known : found) if (std::filesystem::equivalent(known, file, ec)) return;
        found.push_back(file);
    };
    look(std::filesystem::path(nearby) / (name + ".ms"), owner);
    for (const auto& folder : owner.paths) look(folder / (name + ".ms"), owner);

    // use utils это utils.ms в пакете utils, use utils.text это text.ms в нём же
    const size_t dot = name.find('.');
    if (auto dependency = owner.dependencies.find(name.substr(0, dot)); dependency != owner.dependencies.end())
        for (const auto& folder : dependency->second->paths)
            look(folder / ((dot == std::string::npos ? name : name.substr(dot + 1)) + ".ms"), *dependency->second);

    if (found.empty()) return "";
    if (found.size() > 1)
        throw std::runtime_error("Module '" + name + "' is ambiguous: " + found[0].string() + " and " + found[1].string() + ". Rename one of them");
    return found[0].string();
}

// Имя из use -> настоящее имя модуля (как его назовёт семантика), модуль загружается при первом use.
// mono.a.b ищется только в библиотеке, короткое имя только рядом с импортирующим модулем
std::string Linker::resolveModule(const std::string& name, const ModuleContext& importer) {
    std::string filePath;
    if (name.starts_with("mono.")) {
        std::string relative = name.substr(std::string("mono.").size());
        std::replace(relative.begin(), relative.end(), '.', '/');
        filePath = stdLibPath + "/" + relative + ".ms";
    } else {
        std::string dirPath = std::filesystem::path(importer.path).parent_path().string();
        if (dirPath.empty()) dirPath = "."; // ms run main.ms: модуль рядом, в текущей папке
        filePath = dirPath + "/" + name + ".ms";
        if (auto owner = project::ownerOf(importer.path)) filePath = findInProject(name, dirPath, *owner);
    }
    if (filePath.empty() || !std::filesystem::exists(filePath)) return "";

    const std::string resolved = moduleNameOf(filePath);
    // tests/util.ms и src/util.ms для разных импортирующих это разные файлы, а имя модуля у них одно
    if (auto known = modules.find(resolved); known != modules.end() && !std::filesystem::equivalent(known->second.path, filePath))
        throw std::runtime_error("Two different files are the module '" + resolved + "': " + known->second.path + " and " + filePath + ". Rename one of them");
    if (!modules.count(resolved) && !loadModule(resolved, filePath)) return "";
    return resolved;
}

bool Linker::loadModule(const std::string& moduleName, const std::string& filePath) {
    std::string moduleContent;
    
    // Чтение файла модуля
    std::ifstream file(filePath);
    if (!file) {
        std::cerr << "Error: could not open module file " << filePath << std::endl;
        return false;
    }
    
    // Чтение содержимого
    std::string line;
    while (std::getline(file, line)) {
        moduleContent += line + "\n";
    }
    
    try {
        // Лексический анализ
        Lexer lexer(moduleContent);
        lexer.sourcePath = filePath;
        lexer.tokenize();
        auto tokens = lexer.getTokens();
        packages::qualify(tokens, filePath, project::ownerOf(filePath));

        // Строки модуля продолжают общую таблицу: номер строки в узле AST однозначно даёт файл и строку в нём
        const int startLine = static_cast<int>(Tokens.size());
        std::vector<std::vector<Token>> placed(startLine);
        placed.insert(placed.end(), tokens.begin(), tokens.end());
        for (const auto& tokenVec : tokens) {
            this->Tokens.push_back(tokenVec);
            this->TokenFiles.push_back(filePath);
        }
        
        // Парсинг в AST
        Parser parser(placed, moduleName, startLine, true);
        parser.sourcePath = filePath;
        // Имя mono.* даёт только файл, который на самом деле лежит в папке std, см. moduleNameOf
        parser.trusted = moduleName.starts_with("mono.");
        auto moduleAST = parser.parse();
        
        if (!moduleAST) {
            std::cerr << "Error: failed to parse module " << moduleName << std::endl;
            return false;
        }
        
        return addModule(moduleName, filePath, moduleAST);
        
    } catch (const std::exception& e) {
        if (e.what()[0] == '\0') throw; // Ошибка в модуле уже напечатана с его файлом и строкой
        std::cerr << "Error loading module " << moduleName << ": " << e.what() << std::endl;
        return false;
    }
}

bool Linker::symbolExists(const std::string& moduleName, const std::string& symbolName) {
    if (modules.find(moduleName) == modules.end()) return false;
    
    const auto& module = modules[moduleName];
    
    return module.functions.find(symbolName) != module.functions.end() ||
           module.namespaceFunctions.count(symbolName) ||
           module.globals.find(symbolName) != module.globals.end() ||
           module.structs.find(symbolName) != module.structs.end();
}

SymbolInfo::Type Linker::getSymbolType(const std::string& moduleName, const std::string& symbolName) {
    if (modules.find(moduleName) == modules.end()) 
        return SymbolInfo::Type::FUNCTION; // По умолчанию
    
    const auto& module = modules[moduleName];
    
    if (module.functions.find(symbolName) != module.functions.end())
        return SymbolInfo::Type::FUNCTION;
    
    if (module.globals.find(symbolName) != module.globals.end())
        return SymbolInfo::Type::VARIABLE;
    
    if (module.structs.find(symbolName) != module.structs.end())
        return SymbolInfo::Type::STRUCT;
    
    return SymbolInfo::Type::FUNCTION; // По умолчанию
}

bool Linker::validateImports() {
    // processImports may insert modules and invalidate unordered_map iterators.
    std::set<std::string> seen;
    std::vector<std::string> pending;
    auto enqueue = [&] {
        for (const auto& [name, module] : modules)
            if (seen.insert(name).second) pending.push_back(name);
    };
    enqueue();
    for (size_t i = 0; i < pending.size(); ++i) {
        auto& module = modules.at(pending[i]);
        collectModuleInfo(module);
        if (!processImports(module)) return false;
        if (modules.size() > seen.size()) enqueue();
    }
    return true;
}

void Linker::debugModules() const {
#if DEBUG
    std::cout << "\n-----------------------\n";
    for (const auto& [name, module] : modules) {
        std::cout << "Модуль: " << name << " (Путь: " << module.path << ")\n";
        
        std::cout << "  Функции (" << module.functions.size() << "):\n";
        for (const auto& [funcName, info] : module.functions) {
            std::cout << "    " << info.returnType << " " << funcName << "(";
            for (size_t i = 0; i < info.params.size(); ++i) {
                std::cout << info.params[i].first << " : " << info.params[i].second;
                if (i < info.params.size() - 1) std::cout << ", ";
            }
            std::cout << ")\n";
        }
        
        std::cout << "  Глобальные переменные (" << module.globals.size() << "):\n";
        for (const auto& [varName, info] : module.globals) {
            std::cout << "    " << info.type << " " << varName << (info.isConst ? " (const)" : "") << "\n";
        }
        
        std::cout << "  Импорты (" << module.imports.size() << "):\n";
        for (const auto& import : module.imports) {
            std::cout << "    " << import.name << " из " << import.moduleName << " (";
            switch(import.type) {
                case SymbolInfo::Type::FUNCTION: std::cout << "функция"; break;
                case SymbolInfo::Type::VARIABLE: std::cout << "переменная"; break;
                case SymbolInfo::Type::STRUCT: std::cout << "структура"; break;
            }
            std::cout << ")\n";
        }
    }
    std::cout << "-----------------------\n\n";
#endif
}

bool Linker::linkModules() {
    return validateImports();
}

std::vector<std::shared_ptr<ProgramNode>> Linker::getLinkedASTs() {
    std::vector<std::shared_ptr<ProgramNode>> result;
    for (auto& [name, module] : modules) {
        result.push_back(module.ast);
    }
    return result;
}