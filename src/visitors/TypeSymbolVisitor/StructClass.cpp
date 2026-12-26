#include "../headers/TypeSymbolVisitor.h"
#include <algorithm>
#include <set>

// Какие структуры обязательно создаются при создании этой: поле такого типа или вызов P() в значении поля
static void collectConstructedStructs(const std::shared_ptr<ASTNode>& expression, Registry& registry, std::vector<std::string>& result) {
    if (auto call = std::dynamic_pointer_cast<CallNode>(expression)) {
        if (registry.findStruct(call->callee)) result.push_back(call->callee);
        for (const auto& argument : call->arguments) collectConstructedStructs(argument, registry, result);
    } else if (auto block = std::dynamic_pointer_cast<BlockNode>(expression)) {
        for (const auto& element : block->statements) collectConstructedStructs(element, registry, result);
    }
}

static bool constructsItself(const std::string& name, const std::string& target, Registry& registry, std::vector<std::string>& visited) {
    if (std::find(visited.begin(), visited.end(), name) != visited.end()) return false;
    visited.push_back(name);

    auto structure = registry.findStruct(name);
    auto body = structure ? std::dynamic_pointer_cast<BlockNode>(structure->body) : nullptr;
    if (!body) return false;

    for (const auto& statement : body->statements) {
        auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement);
        if (!field || field->isLate) continue;

        std::vector<std::string> constructed;
        if (field->type && registry.findStruct(field->type->toString())) constructed.push_back(field->type->toString());
        collectConstructedStructs(field->expression, registry, constructed);

        for (const auto& other : constructed)
            if (other == target || constructsItself(other, target, registry, visited)) return true;
    }
    return false;
}

void TypeSymbolVisitor::instantiateStruct(const std::string& name)
{
    const auto open = name.find('<');
    if (open == std::string::npos) return;
    auto found = genericStructs.find(name.substr(0, open));
    if (found == genericStructs.end() || registry.findStruct(name)) return;
    const auto& generic = found->second;

    // Аргументы до верхней запятой: Pair<map<string, i32>,u8> это map<string, i32> и u8
    std::vector<std::string> arguments;
    int depth = 0;
    std::string current;
    for (char c : name.substr(open + 1, name.size() - open - 2)) {
        if (c == '<') depth++;
        if (c == '>') depth--;
        if (c == ',' && depth == 0) { arguments.push_back(current); current.clear(); continue; }
        current += c;
    }
    arguments.push_back(current);
    if (arguments.size() != generic->typeParameters.size()) {
        LogError("Struct " + generic->name + " expects " + std::to_string(generic->typeParameters.size()) + " type arguments, got " + std::to_string(arguments.size()));
        return;
    }

    checkTemplateLimit(generic->name, name, generic);

    std::map<std::string, std::string> types;
    for (size_t i = 0; i < arguments.size(); i++) types[generic->typeParameters[i]] = arguments[i];
    auto instance = generic->instantiate(types);

    // Поле типа T без значения получает нулевое значение своего типа: ссылка всё равно не бывает пустой
    if (auto block = std::dynamic_pointer_cast<BlockNode>(instance->body))
        for (auto& statement : block->statements) {
            auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement);
            auto none = field ? std::dynamic_pointer_cast<NoneNode>(field->expression) : nullptr;
            if (!none || none->isEmptyLiteral || field->isLate) continue;
            const std::string type = field->type->toString();
            if (isIntegerTypeName(type)) field->expression = std::make_shared<NumberNode>(0, std::make_shared<SimpleTypeNode>("i1"));
            else if (isFloatType(type)) field->expression = std::make_shared<FloatNumberNode>(0.0);
            else if (type == "string") field->expression = std::make_shared<StringNode>("");
            else if (type.starts_with("array<") || type.starts_with("map<")) none->isEmptyLiteral = true;
            else if (registry.findStruct(type) || type.find('<') != std::string::npos) field->expression = std::make_shared<CallNode>(type, std::vector<std::shared_ptr<ASTNode>>{});
            if (field->expression != none) { field->expression->line = field->line; field->expression->column = field->column; }
        }

    // Копия проверяется как структура верхнего уровня, а не внутри того, кто её упомянул
    std::vector<Context> callerContexts(contexts.begin() + 1, contexts.end());
    contexts.resize(1);
    const std::string outerNamespace = contexts[0].currentNamespace, outerScopePath = contexts[0].scopePath;
    contexts[0].currentNamespace = contexts[0].scopePath = "";
    // Методы зовут функции модуля, где написан шаблон, а не того, кто его упомянул
    const std::string outerModule = currentModuleName;
    if (auto module = genericModules.find("struct " + generic->name); module != genericModules.end()) currentModuleName = module->second;
    templateDepth++;
    instance->accept(*this);
    templateDepth--;
    currentModuleName = outerModule;
    contexts[0].currentNamespace = outerNamespace;
    contexts[0].scopePath = outerScopePath;
    contexts.insert(contexts.end(), callerContexts.begin(), callerContexts.end());
    hoistedStructs.push_back(instance); // Кодгену копия нужна как обычная структура верхнего уровня
}

void TypeSymbolVisitor::visit(StructNode& node) {
    if (!node.typeParameters.empty()) return; // Проверяются только копии шаблона
    // Проверяем, существует ли структура в реестре
    // Сбор объявлений уже положил сюда эту же структуру, повтор это другая структура с тем же именем
    auto existingStruct = registry.findStruct(node.name);
    if (existingStruct && existingStruct->body != node.body) {
        LogError("Struct already defined: " + node.name, node.shared_from_this());
    }

    // Создаем новый контекст для структуры
    Context structContext = {
        .labels = {},
        .variables = {},
        .functions = {},
        .currentFunctionName = node.name,
        .returnType = nullptr
    };
    structContext.isStruct = true;

    std::string path = contexts.back().scopePath;
    // Структуру верхнего уровня и namespace collectDeclarations уже назвал полным именем
    const bool local = contexts.size() > 1;
    std::string fullName = local && !path.empty() ? path + "." + node.name : node.name;
    if (local && contexts.back().structsFullName.count(node.name)) LogError("Struct already defined: " + node.name);
    // Локальные P в соседних блоках (if и else) это разные структуры: вторая получает имя main.P#2
    if (local) {
        const std::string first = fullName;
        for (int i = 2; registry.findStruct(fullName) && registry.findStruct(fullName)->body != node.body; ++i)
            fullName = first + "#" + std::to_string(i);
    }

    if (local) contexts.back().structsFullName.emplace(node.name, fullName);
    node.name = fullName;

#if DEBUG
    std::cout << "Processing struct: " << fullName << std::endl;
    std::cout << "Current context: " << contexts.back().currentFunctionName << std::endl;
#endif
    contexts.push_back(structContext);

    auto effectScope = analysis.enter(analysis.initializer(node));
    node.module = moduleNameOf(currentModuleName);
    registry.addStruct(fullName, std::static_pointer_cast<StructNode>(node.shared_from_this()));

    // Обрабатываем тело структуры
    if (auto blockNode = std::dynamic_pointer_cast<BlockNode>(node.body)) {
        // Символ метода строится из полного имени: иначе get у P из разных функций это одна функция LLVM
        for (const auto& statement : blockNode->statements)
            if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement)) method->associated = fullName;

        // Цепочка ищет член структуры по имени, поэтому имена не должны повторяться
        std::set<std::string> members, overloadedMethods;
        for (const auto& statement : blockNode->statements) {
            std::string member;
            if (auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement)) member = field->name;
            // Перегрузки метода push(i32) и push(string) это один член push, парсер уже проверил их сигнатуры
            else if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement)) {
                member = method->name.substr(0, method->name.find('('));
                if (method->name.find('(') != std::string::npos && !overloadedMethods.insert(member).second) continue;
            }
            if (!member.empty() && !members.insert(member).second)
                LogError("Struct '" + node.name + "' already has a member named '" + member + "'", statement);
        }

        for (const auto& statement : blockNode->statements) {
            // Конструкторов пока нет, поэтому значение полю взять неоткуда. [] и {} это значение
            auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement);
            if (node.reprC && field) {
                field->type->accept(*this);
                if (!isCScalar(field->type)) LogError("C fields must have scalar or pointer types", field);
                field->inferredType = field->type;
                continue;
            }
            if (field && field->isLate) {
                field->type->accept(*this);
                const auto type = field->type->toString();
                if (type == "void" || type == "auto" || type == "none" || type == "null")
                    LogError("A late field requires a concrete value type", field);
                field->inferredType = field->type;
                continue;
            }
            auto noValue = field ? std::dynamic_pointer_cast<NoneNode>(field->expression) : nullptr;
            if (noValue && !noValue->isEmptyLiteral) {
                LogError("Field '" + field->name + "' of struct '" + node.name + "' must have a default value", statement);
            }

            statement->accept(*this);
        }
    }

    // Ссылка не бывает пустой, поэтому такую структуру создать невозможно: создание никогда не закончится.
    // Массив с пустым значением по умолчанию это не цикл: array<Node> kids = []
    std::vector<std::string> visited;
    if (constructsItself(node.name, node.name, registry, visited)) {
        LogError("Struct '" + node.name + "' cannot be created: its fields always create another " + node.name, node.shared_from_this());
    }

    // Добавляем структуру в реестр
    //registry.addType(node.name, std::make_shared<GenericTypeNode>(node.name, std::vector<std::shared_ptr<TypeNode>>{}));

#if DEBUG
    debugContexts();
#endif
    // Возвращаемся к предыдущему контексту
    contexts.pop_back();

    if (contexts.size() > 1 || !contexts.back().currentNamespace.empty()) hoistedStructs.push_back(node.shared_from_this());
}
