#include "headers/ast_tools.h"
#include "../lexer/headers/Lexer.h"
#include "../parser/headers/Parser.h"
#include "../linker/headers/Linker.h"
#include "../loader/headers/loader.h"
#include "../loader/headers/project.h"
#include "../linker/headers/Packages.h"
#include "../includes/ASTDebugger.hpp"
#include "../errors/headers/ErrorEngine.h"
#include "headers/ui.h"
#include <string>
#include <vector>
#include <set>
#include <functional>
#include <iostream>
#include <filesystem>

std::vector<std::vector<Token>> tokenizeSource(const std::string& sourceCode, bool showTokens, const std::string& path) {
    ui::stage("Lexer: splitting the source into tokens");
    Lexer lexer(sourceCode);
    lexer.sourcePath = path;
    lexer.tokenize();
    
    if (showTokens) {
        std::cout << "\n--- Tokens ---\n";
        lexer.printTokens();
        std::cout << "--- End of tokens ---\n\n";
    }
    
    return lexer.getTokens();
}

std::shared_ptr<ProgramNode> parseAndLinkModules(
    const std::vector<std::vector<Token>>& source, 
    const std::string& inputFile, 
    bool showAST
) {
    project::openFor(inputFile);
    auto tokens = source;
    packages::qualify(tokens, inputFile, project::ownerOf(inputFile));

    ui::stage("Parser: building the syntax tree");
    Parser parser(tokens, inputFile);
    auto program = parser.parse();

    ui::stage("Linker: resolving modules and imports");
    
    Linker linker(loader::findStdDir());
    linker.setMainTokens(tokens, inputFile);
    
    // Добавляем основной модуль
    const std::string mainModule = std::filesystem::path(inputFile).stem().string();
    if (!linker.addModule(mainModule, inputFile, program)) {
        throw std::runtime_error("Could not add the module");
    }
    
    if (!linker.linkModules()) {
        throw std::runtime_error("Could not link the modules");
    }
    
    // Создаем объединенный AST из всех модулей
    std::shared_ptr<ProgramNode> combinedAST = std::make_shared<ProgramNode>();
    combinedAST->moduleName = program->moduleName;
    
#if DEBUG

    std::cout << "--- Модули ---" << std::endl;
#endif     
    // Сначала то, что импортируют, потом импортирующий: json.Value из mono.json должен быть известен раньше,
    // чем его увидит чужая сигнатура, а глобальные библиотеки раньше тех, кто их читает
    std::vector<std::string> order;
    std::set<std::string> placed;
    const std::function<void(const std::string&)> place = [&](const std::string& name) {
        auto found = linker.getModules().find(name);
        if (found == linker.getModules().end() || !placed.insert(name).second) return;
        if (found->second.ast)
            for (const auto& node : found->second.ast->body)
                if (auto import = std::dynamic_pointer_cast<ImportNode>(node))
                    for (const auto& [path, alias] : import->paths) if (!path.empty()) place(path[0]);
        order.push_back(name);
    };
    place(mainModule);
    for (const auto& [name, module] : linker.getModules()) place(name);

    // Выводим информацию о связанных модулях
    for (const auto& name : order) {
        const auto& module = linker.getModules().at(name);
#if DEBUG
        std::cout << "Модуль: " << name << " (" << module.path << ")" << std::endl;
        std::cout << "  Функции: " << module.functions.size() << std::endl;
        std::cout << "  Глобальные переменные: " << module.globals.size() << std::endl;
        std::cout << "  Импортировано: " << module.imports.size() << " символов" << std::endl;
#endif
        // Копируем все узлы из текущего модуля в объединенный AST
        if (module.ast) {
            bool first = true;
            for (const auto& node : module.ast->body) {
                // Добавляем метку модуля в объединенный AST
                auto newModuleMark = std::make_shared<ModuleMark>(module.path);
                newModuleMark->foreign = name != mainModule;
                if (first) newModuleMark->typeMentions = module.ast->typeMentions;
                first = false;
                combinedAST->body.push_back(newModuleMark);

                // Импорты тоже оставляем: по ним семантика решает, что видно этому модулю
                combinedAST->body.push_back(node);
            }
        }
    }

#if DEBUG
    std::cout << "--- Конец модулей ---\n";
#endif    

    if (showAST && combinedAST) {
        std::cout << "\n--- Combined AST ---\n";
        ASTDebugger::debug(combinedAST);
        std::cout << "--- End of combined AST ---\n";
    }

    
    // Ошибки ищут файл и строку по общей таблице токенов: главный файл, за ним модули
    auto* allTokens = new std::vector<std::vector<Token>>(linker.getTokens());
    auto* lineFiles = new std::vector<std::string>(linker.getTokenFiles());
    ErrorEngine::getInstance().initialize(*allTokens, *lineFiles, inputFile);

    return combinedAST;
}