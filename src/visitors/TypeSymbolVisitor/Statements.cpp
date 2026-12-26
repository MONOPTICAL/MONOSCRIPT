#include <algorithm>
#include "../headers/TypeSymbolVisitor.h"
#include "../../CLI/headers/ui.h"
#include "../../CLI/headers/plugin.h"
#include "../../errors/headers/ErrorEngine.h"
#include <iostream>
#include <memory>

std::shared_ptr<ASTNode> toStringHandler(std::shared_ptr<ASTNode>& node, TypeSymbolVisitor& visitor);
std::shared_ptr<TypeNode> functionTypeOf(const FunctionNode& function);
bool isLiteralExpression(const std::shared_ptr<ASTNode>& node);

// Упоминается ли имя в типе: T в array<map<string,T>>
// Глобальная константа скалярного типа или строка: значение не меняется и не делится изменяемым объектом,
// поэтому @pure функции и контракты могут её читать. Константные массивы и структуры защищены лишь сверху
static bool isImmutableGlobal(const std::shared_ptr<ASTNode>& node) {
    auto var = std::dynamic_pointer_cast<VariableAssignNode>(node);
    if (!var || !var->isConst || var->isDeferred) return false;
    auto type = var->inferredType ? var->inferredType : var->type;
    if (!type) return false;
    const std::string name = type->toString();
    return isIntegerTypeName(name) || name == "float" || name == "f64" || name == "char" || name == "string"
        || enumTypeNames().contains(name);
}

static bool typeMentions(const std::shared_ptr<TypeNode>& type, const std::string& name) {
    if (auto simple = std::dynamic_pointer_cast<SimpleTypeNode>(type)) return simple->name == name;
    if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type))
        for (const auto& parameter : generic->typeParameters)
            if (typeMentions(parameter, name)) return true;
    return false;
}

// Тип литерала без контекста: i32, а не наименьший подходящий, иначе id(1) было бы i1. Вещественный это f64
static std::shared_ptr<TypeNode> widenLiteralType(const std::shared_ptr<TypeNode>& type) {
    if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type)) {
        auto widened = std::make_shared<GenericTypeNode>(generic->baseName);
        for (const auto& parameter : generic->typeParameters)
            widened->typeParameters.push_back(widenLiteralType(parameter));
        return widened;
    }
    const std::string name = type->toString();
    if (name == "i1" || name == "i8" || name == "i16") return std::make_shared<SimpleTypeNode>("i32");
    if (name == "float") return std::make_shared<SimpleTypeNode>("f64");
    return type;
}

// Тип литерала коллекции для вывода T. Ничего не меняет в узлах: приведёт уже проверка вызова с готовым типом
static std::shared_ptr<TypeNode> literalCollectionType(const std::shared_ptr<BlockNode>& block, TypeSymbolVisitor& visitor);

static std::shared_ptr<TypeNode> literalValueType(const std::shared_ptr<ASTNode>& value, TypeSymbolVisitor& visitor) {
    if (auto block = std::dynamic_pointer_cast<BlockNode>(value)) return literalCollectionType(block, visitor);
    if (auto none = std::dynamic_pointer_cast<NoneNode>(value); none && none->isEmptyLiteral) return nullptr;
    value->accept(visitor);
    return value->implicitCastTo ? value->implicitCastTo : value->inferredType;
}

// Настоящий тип важнее литералов, среди литералов берём более широкий
static std::shared_ptr<TypeNode> mergeElementType(const std::shared_ptr<TypeNode>& current, const std::shared_ptr<TypeNode>& next, bool nextIsLiteral, bool& haveValue) {
    if (!next) return current;
    if (!nextIsLiteral) {
        if (!haveValue) { haveValue = true; return next; }
        return current;
    }
    if (haveValue) return current;
    auto widened = widenLiteralType(next);
    if (!current) return widened;
    const std::string a = current->toString(), b = widened->toString();
    if (a == "f64" || b == "f64") return std::make_shared<SimpleTypeNode>("f64");
    if (a == "i64" || b == "i64") return std::make_shared<SimpleTypeNode>("i64");
    return current;
}

// Сопоставляет тип параметра с типом аргумента и находит T. Несовпадение остального проверит обычная проверка вызова
static void unifyTypes(const std::shared_ptr<TypeNode>& parameter, const std::shared_ptr<TypeNode>& argument,
                       const std::vector<std::string>& names, std::map<std::string, std::string>& bindings,
                       bool fromLiteral, std::string& conflict) {
    if (!parameter || !argument) return;

    if (auto simple = std::dynamic_pointer_cast<SimpleTypeNode>(parameter)) {
        if (std::find(names.begin(), names.end(), simple->name) == names.end()) return;

        auto bound = bindings.find(simple->name);
        if (bound == bindings.end())
            bindings[simple->name] = argument->toString();
        else if (!fromLiteral && bound->second != argument->toString())
            conflict = simple->name + " is both " + bound->second + " and " + argument->toString();
        return;
    }

    auto generic = std::dynamic_pointer_cast<GenericTypeNode>(parameter);
    auto other = std::dynamic_pointer_cast<GenericTypeNode>(argument);
    if (generic && other && generic->baseName == other->baseName && generic->typeParameters.size() == other->typeParameters.size())
        for (size_t i = 0; i < generic->typeParameters.size(); i++)
            unifyTypes(generic->typeParameters[i], other->typeParameters[i], names, bindings, fromLiteral, conflict);
}

static std::shared_ptr<TypeNode> literalCollectionType(const std::shared_ptr<BlockNode>& block, TypeSymbolVisitor& visitor) {
    if (!block || block->statements.empty()) return nullptr;

    if (std::dynamic_pointer_cast<KeyValueNode>(block->statements[0])) {
        std::shared_ptr<TypeNode> key, value;
        bool haveKey = false, haveValue = false;
        for (const auto& statement : block->statements) {
            auto pair = std::dynamic_pointer_cast<KeyValueNode>(statement);
            if (!pair) return nullptr;
            key = mergeElementType(key, literalValueType(pair->key, visitor), isLiteralExpression(pair->key), haveKey);
            value = mergeElementType(value, literalValueType(pair->value, visitor), isLiteralExpression(pair->value), haveValue);
        }
        if (!key || !value) return nullptr;
        auto map = std::make_shared<GenericTypeNode>("map");
        map->typeParameters = {key, value};
        return map;
    }

    std::shared_ptr<TypeNode> element;
    bool haveValue = false;
    for (const auto& statement : block->statements) {
        element = mergeElementType(element, literalValueType(statement, visitor), isLiteralExpression(statement), haveValue);
    }
    if (!element) return nullptr;
    auto array = std::make_shared<GenericTypeNode>("array");
    array->typeParameters = {element};
    return array;
}

// Выбор перегрузки по стоимости приведения аргументов: точное совпадение 0, расширение тем дороже, чем дальше тип,
// целое в float дороже любого целого. Целый литерал дешевле всего идёт в i32, дробный в f64: f(5) при f(i32) и f(i64) это f(i32).
// Литерал с явным кастом это уже не литерал, а значение своего типа: f(5->u64) это f(u64)
std::string TypeSymbolVisitor::resolveOverload(const std::string& name, const std::vector<std::shared_ptr<FunctionNode>>& candidates,
                                               CallNode& call, const std::vector<std::shared_ptr<TypeNode>>& argTypes, size_t skip)
{
    // misfit дороже любого другого: такую перегрузку берём, только если других нет, чтобы ошибка назвала число и тип
    constexpr int impossible = -1, toFloat = 10, misfit = 1000;
    auto cost = [&](const std::shared_ptr<ASTNode>& argument, const std::shared_ptr<TypeNode>& argumentType, const std::string& parameter) {
        auto unary = std::dynamic_pointer_cast<UnaryOpNode>(argument);
        const bool negative = unary && unary->op == "neg";
        auto literal = negative ? unary->operand : argument;
        if (argument->implicitCastTo || literal->implicitCastTo) literal = nullptr;
        if (auto number = std::dynamic_pointer_cast<NumberNode>(literal); number && !number->isCharLiteral && !number->isBoolLiteral) {
            if (isIntegerTypeName(parameter))
                return checkIntLimits(parameter, negative ? -number->value : number->value) ? std::abs(getTypeRank(parameter) - getTypeRank("i32")) : misfit;
            return isFloatType(parameter) ? toFloat : impossible;
        }
        if (std::dynamic_pointer_cast<FloatNumberNode>(literal)) return parameter == "f64" ? 0 : parameter == "float" ? 1 : impossible;
        if (!argumentType) return (parameter.starts_with("array<") || parameter.starts_with("map<")) ? 0 : impossible; // [] или {}
        const std::string type = argumentType->toString();
        if (type == parameter) return 0;
        if (isIntegerTypeName(type) && isIntegerTypeName(parameter))
            return isLosslessInt(type, parameter) ? getTypeRank(parameter) - getTypeRank(type) + 1 : impossible;
        if (isIntegerTypeName(type) && isFloatType(parameter)) return toFloat;
        if (type == "float" && parameter == "f64") return 1;
        return impossible;
    };

    std::vector<std::shared_ptr<FunctionNode>> best;
    int bestCost = 0;
    for (const auto& candidate : candidates) {
        if (candidate->parameters.size() != call.arguments.size() + skip) continue;
        int total = 0;
        for (size_t i = 0; i < call.arguments.size() && total != impossible; i++) {
            const int c = cost(call.arguments[i], argTypes[i], candidate->parameters[i + skip].first->toString());
            total = c == impossible ? impossible : total + c;
        }
        if (total == impossible) continue;
        if (best.empty() || total < bestCost) { bestCost = total; best = {candidate}; }
        else if (total == bestCost) best.push_back(candidate);
    }

    std::string given;
    for (const auto& type : argTypes) given += (given.empty() ? "" : ", ") + (type ? type->toString() : std::string("[]"));
    if (best.empty())
        LogError("No overload of " + name + " accepts (" + given + ")", call.shared_from_this());
    if (best.size() > 1)
        LogError("Call of overloaded " + name + "(" + given + ") is ambiguous: " + best[0]->name + " and " + best[1]->name + " fit equally, use ->", call.shared_from_this());
    return best[0]->name;
}

std::vector<std::shared_ptr<FunctionNode>> TypeSymbolVisitor::findMethods(const std::shared_ptr<StructNode>& structure, const std::string& name)
{
    std::vector<std::shared_ptr<FunctionNode>> methods;
    if (auto body = std::dynamic_pointer_cast<BlockNode>(structure->body))
        for (const auto& statement : body->statements)
            if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement); method && (method->name == name || method->name.starts_with(name + "(")))
                methods.push_back(method);
    return methods;
}

void TypeSymbolVisitor::checkTemplateLimit(const std::string& name, const std::string& arguments, const std::shared_ptr<ASTNode>& usage)
{
    constexpr int MAX_DEPTH = 64, MAX_COPIES = 10000;
    constexpr size_t MAX_NAME = 4096; // Pair<T, T> удваивает имя типа на каждом шаге, глубины 64 он не дождётся
    if (templateDepth < MAX_DEPTH && ++templateCopies <= MAX_COPIES && arguments.size() <= MAX_NAME) return;
    templateLimitHit = true;
    LogError("Template " + name + " keeps creating copies of itself with new types", usage,
             "a generic function or struct cannot use itself with a type that grows every time, like T -> array<T>");
}

std::string TypeSymbolVisitor::instantiateGeneric(const std::shared_ptr<FunctionNode>& generic, CallNode& call,
                                                  const std::vector<std::shared_ptr<TypeNode>>& argTypes)
{
    if (call.arguments.size() != generic->parameters.size()) {
        LogError("Function " + generic->name + " expects " + std::to_string(generic->parameters.size()) + " arguments, got " + std::to_string(call.arguments.size()), call.shared_from_this());
    }

    // Сначала значения с настоящим типом, потом литералы: в max(big, 1) при i64 big литерал подстроится
    std::map<std::string, std::string> bindings;
    std::string conflict;
    for (size_t i = 0; i < call.arguments.size(); i++) {
        if (!isLiteralExpression(call.arguments[i]) && !isCollectionLiteral(call.arguments[i]))
            unifyTypes(generic->parameters[i].first, argTypes[i], generic->typeParameters, bindings, false, conflict);
    }
    if (!conflict.empty()) {
        LogError("Cannot call " + generic->name + ": " + conflict, call.shared_from_this());
    }
    for (size_t i = 0; i < call.arguments.size(); i++) {
        std::shared_ptr<TypeNode> literalType;
        if (auto block = std::dynamic_pointer_cast<BlockNode>(call.arguments[i])) {
            literalType = literalCollectionType(block, *this);
        } else if (isLiteralExpression(call.arguments[i])) {
            literalType = argTypes[i];
        }
        if (literalType)
            {
            auto number = std::dynamic_pointer_cast<NumberNode>(call.arguments[i]);
            // i1 у сравнения или and/or это bool, а не маленькое число: его не расширяем
            const bool exact = call.arguments[i]->implicitCastTo || (number ? number->isBoolLiteral : literalType->toString() == "i1"); // 5->u8 это уже u8
            unifyTypes(generic->parameters[i].first, exact ? literalType : widenLiteralType(literalType),
                       generic->typeParameters, bindings, true, conflict);
        }
    }

    std::string suffix;
    for (const auto& name : generic->typeParameters) {
        auto bound = bindings.find(name);
        if (bound == bindings.end()) {
            LogError("Cannot infer type " + name + " of " + generic->name + " from its arguments", call.shared_from_this());
        }
        suffix += (suffix.empty() ? "" : ",") + bound->second;
    }
    suffix.erase(std::remove(suffix.begin(), suffix.end(), ' '), suffix.end());

    const std::string instanceName = generic->name + "<" + suffix + ">";
    if (declaredFunctions.count(instanceName)) return instanceName;
    checkTemplateLimit(generic->name, suffix, call.shared_from_this());

    auto instance = generic->instantiate(bindings);
    instance->name = instanceName;
    instance->inferredType = instance->returnType;
    // Метку @pure у функции std снимаем, если с этими типами она не подходит: возвращает сами элементы-объекты
    // или сравнивает структуры с нечистым оператором
    auto losesPurity = [&](const auto& bound) {
        const std::string& type = bound.second;
        auto structure = registry.findStruct(type);
        if (!structure && !type.starts_with("array<") && !type.starts_with("map<") && !type.starts_with("result<")) return false;
        if (instance->returnType->toString().find(type) != std::string::npos) return true;
        return structure && std::any_of(operatorMethods.begin(), operatorMethods.end(), [&](const auto& op) {
            const auto methods = findMethods(structure, op.second);
            return std::any_of(methods.begin(), methods.end(), [](const auto& method) { return !hasLabel(method, "@pure"); });
        });
    };
    if (instance->trusted && std::any_of(bindings.begin(), bindings.end(), losesPurity)) std::erase(instance->labels, "@pure");
    declaredFunctions[instanceName] = instance; // До проверки тела: копия может вызывать сама себя
    genericInstances.push_back(instance);

    // Тело проверяется как функция верхнего уровня, а не как часть той функции, откуда вызвали
    std::vector<Context> callerContexts(contexts.begin() + 1, contexts.end());
    contexts.resize(1);
    const int outerLoopDepth = loopDepth;
    const bool outerInMethod = insideMethod;
    const bool outerIndexedString = lastAccessIndexedString;
    const std::string outerModule = currentModuleName;
    loopDepth = 0;
    insideMethod = false;
    if (auto module = genericModules.find(generic->name); module != genericModules.end())
        currentModuleName = module->second;
    // Копия видит соседей по своему namespace, а не по namespace того, кто её вызвал
    const std::string outerNamespace = contexts[0].currentNamespace;
    const std::string outerScopePath = contexts[0].scopePath;
    const auto ownNamespace = genericNamespaces.find(generic->name);
    contexts[0].currentNamespace = contexts[0].scopePath = ownNamespace != genericNamespaces.end() ? ownNamespace->second : "";

    templateDepth++;
    try {
        instance->accept(*this);
    } catch (const std::exception&) {
        templateDepth--;
        if (templateLimitHit && templateDepth > 0) throw; // Десятки одинаковых шагов не печатаем, только самый первый вызов
        // Ошибка в теле уже напечатана: добавляем, откуда взялись такие типы
        std::string description;
        for (const auto& name : generic->typeParameters)
            description += (description.empty() ? "" : ", ") + name + " = " + bindings[name];
        std::cerr << "    in generic function " << generic->name << " with " << description
                  << ", called at line " << ErrorEngine::getInstance().displayLine(call.line) << std::endl;
        throw;
    }
    templateDepth--;

    contexts[0].currentNamespace = outerNamespace;
    contexts[0].scopePath = outerScopePath;
    contexts.insert(contexts.end(), callerContexts.begin(), callerContexts.end());
    loopDepth = outerLoopDepth;
    insideMethod = outerInMethod;
    lastAccessIndexedString = outerIndexedString;
    currentModuleName = outerModule;
    return instanceName;
}
#include "../../includes/ASTDebugger.hpp"
#include "../../loader/headers/project.h"
#include <string_view>
#include <filesystem>
#include <utility>

// Путь файла -> имя модуля, как в use: mono/std/a/b.ms -> std.a.b, dir/lib.ms -> lib.
// Уже готовое имя (std.a.b, lib) возвращается как есть
std::string moduleNameOf(const std::string& path) {
    if (!path.ends_with(".ms") && path.find('/') == std::string::npos) return path;
    const auto file = std::filesystem::weakly_canonical(path);
    const auto std = std::filesystem::weakly_canonical(loader::findStdDir());
    auto relative = file.lexically_relative(std);
    if (!relative.empty() && *relative.begin() != "..") {
        std::string name = relative.replace_extension().generic_string();
        std::replace(name.begin(), name.end(), '/', '.');
        return "mono." + name;
    }
    // Модуль зависимости: utils.ms в пакете utils это utils, text.ms это utils.text
    if (auto package = project::ownerOf(file); package && package->dependency && file.stem() != package->name)
        return package->name + "." + file.stem().string();
    return file.stem().string();
}

// strings.f(i32) -> strings, utils.strings.f -> utils.strings
static std::string namespaceOf(const std::string& function) {
    const std::string name = function.substr(0, function.find('('));
    const size_t dot = name.rfind('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

bool hasLabel(const std::shared_ptr<FunctionNode>& function, const std::string& label) {
    return std::find(function->labels.begin(), function->labels.end(), label) != function->labels.end();
}

void TypeSymbolVisitor::collectDeclarations(ProgramNode &node)
{
    using Scope = std::unordered_map<std::string, std::shared_ptr<FunctionNode>>;

    const std::string mainModule = moduleNameOf(node.moduleName);
    std::string module = mainModule;
    std::unordered_map<std::string, Scope> ownFunctions;
    std::unordered_map<std::string, Scope> namespaceFunctions; // модуль -> strings.reverse -> функция, для use mod -> ns.f
    std::vector<std::pair<std::string, std::shared_ptr<ImportNode>>> imports;
    std::vector<std::pair<std::string, std::shared_ptr<ModuleMark>>> marks;
    std::vector<std::pair<std::string, std::shared_ptr<StructNode>>> structures; // namespace -> структура

    // У шаблона каждый тип должен выводиться из аргументов: при вызове тип не пишется
    const auto checkGenericParameters = [&](const std::shared_ptr<FunctionNode>& function) {
        if (function->typeParameters.empty()) return;
        if (hasLabel(function, "@entry") || function->name == "main")
            LogError("Entry function " + function->name + " cannot be generic", function);
        for (const auto& name : function->typeParameters) {
            bool mentioned = false;
            for (const auto& parameter : function->parameters)
                mentioned = mentioned || typeMentions(parameter.first, name);
            if (!mentioned)
                LogError("Type " + name + " of generic function " + function->name + " must appear in its parameters", function);
        }
    };

    std::map<std::string, std::vector<std::shared_ptr<FunctionNode>>> sameName; // перегрузки: f с разными параметрами

    for (const auto& statement : node.body) {
        if (auto mark = std::dynamic_pointer_cast<ModuleMark>(statement)) {
            module = moduleNameOf(mark->moduleName);
            if (!mark->typeMentions.empty()) marks.push_back({module, mark});
        }
        else if (auto import = std::dynamic_pointer_cast<ImportNode>(statement)) {
            imports.push_back({module, import});
            for (const auto& [path, alias] : import->paths) if (!path.empty()) importedModules[module].insert(path[0]);
        }
        else if (auto structure = std::dynamic_pointer_cast<StructNode>(statement)) {
            // Шаблон сам не структура: копии Stack<i32> появятся при первом упоминании типа
            if (!structure->typeParameters.empty()) {
                if (genericStructs.count(structure->name)) LogError("Struct already defined: " + structure->name, structure);
                genericStructs[structure->name] = structure;
                genericModules["struct " + structure->name] = module;
            }
            // Структуру можно использовать выше её определения
            else if (!registry.findStruct(structure->name)) {
                structure->module = module;
                registry.addStruct(structure->name, structure);
                structures.push_back({"", structure});
            }
        }
        else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(statement)) {
            // namespace и его функции видны выше объявления, как обычные функции
            if (registry.findNamespace(ns->name))
                LogError("Namespace already defined: " + ns->name, ns);
            registry.addNamespace(ns->name, ns);
            // [enum]Color верхнего уровня это тип, как структура: они пока общие на всю программу
            if (!ns->isEnum) namespaceModules[ns->name] = module;
            if (ns->isEnum) registry.addBuiltinType(ns->name, std::make_shared<SimpleTypeNode>(ns->name)); // Color это тип
            if (auto block = std::dynamic_pointer_cast<BlockNode>(ns->body))
                for (const auto& inner : block->statements)
                    // [enum]Kind внутри [namespace]json: парсер уже назвал его json.Kind
                    if (auto nested = std::dynamic_pointer_cast<NamespaceNode>(inner); nested && nested->isEnum) {
                        if (registry.findNamespace(nested->name))
                            LogError("Namespace already defined: " + nested->name, nested);
                        registry.addNamespace(nested->name, nested);
                        registry.addBuiltinType(nested->name, std::make_shared<SimpleTypeNode>(nested->name));
                    }
                    // Структура namespace называется a.P: она не мешает ни P верхнего уровня, ни b.P
                    else if (auto structure = std::dynamic_pointer_cast<StructNode>(inner); structure && structure->typeParameters.empty()) {
                        namespaceStructs[structure->name].push_back(ns->name + "." + structure->name);
                        structure->name = ns->name + "." + structure->name;
                        if (registry.findStruct(structure->name)) LogError("Struct already defined: " + structure->name, structure);
                        structure->module = module;
                        registry.addStruct(structure->name, structure);
                        structures.push_back({ns->name, structure});
                    }
                    else if (auto function = std::dynamic_pointer_cast<FunctionNode>(inner); function && function->associated.empty()) {
                        checkGenericParameters(function);
                        function->name = ns->name + "." + function->name;
                        namespaceFunctions[module].emplace(function->name, function); // первая перегрузка, группу найдёт вызов
                        sameName[function->name].push_back(function);
                        declaredFunctions.emplace(function->name, function);
                        if (!function->typeParameters.empty()) {
                            genericModules[function->name] = module;
                            genericNamespaces[function->name] = ns->name;
                        }
                    }
        }
        else if (auto function = std::dynamic_pointer_cast<FunctionNode>(statement); function && function->associated.empty()) {
            checkGenericParameters(function);
            if (auto package = project::dependencyOfModule(module); package && module != mainModule && hasLabel(function, "@entry")) {
                currentModuleName = module;
                LogError("Package '" + package->name + "' is a dependency and cannot choose the entry point", function, "move @entry to a file that other packages do not import");
            }

            ownFunctions[module].emplace(function->name, function);

            // Внутреннее имя, чтобы одинаковые функции разных модулей не мешали друг другу.
            // Своя substr в программе тоже получает его: иначе её вызывала бы std вместо встроенной
            if (module != mainModule) function->name = module + "::" + function->name;
            else if (isRuntimeName(function->name)) function->name = OWN_PREFIX + function->name;
            sameName[function->name].push_back(function);
            declaredFunctions.emplace(function->name, function);
            if (!function->typeParameters.empty()) genericModules[function->name] = module;
        }
    }

    // Перегрузка: у каждой своё внутреннее имя f(i32,string), а вызов выбирает по типам аргументов
    for (auto& [name, functions] : sameName) {
        if (functions.size() < 2) continue;
        std::set<std::string> signatures;
        for (const auto& function : functions) {
            if (!function->typeParameters.empty())
                LogError("Generic function " + name + " cannot be overloaded", function);
            if (hasLabel(function, "@entry") || name == "main")
                LogError("Entry function " + name + " cannot be overloaded", function);
            std::string signature;
            for (const auto& parameter : function->parameters)
                signature += (signature.empty() ? "" : ",") + parameter.first->toString();
            if (!signatures.insert(signature).second)
                LogError("Function " + name + "(" + signature + ") is already defined", function);
            function->name = name + "(" + signature + ")";
            declaredFunctions[function->name] = function;
        }
        declaredFunctions.erase(name);
        overloads[name] = functions;
    }

    moduleScopes = ownFunctions;

    for (const auto& [importer, import] : imports) {
        this->currentModuleName = importer;
        Scope& scope = moduleScopes[importer];

        const auto addImport = [&](const std::string& name, const std::shared_ptr<FunctionNode>& function) {
            auto existing = scope.find(name);
            if (existing == scope.end()) {
                scope[name] = function;
                return;
            }
            if (existing->second == function) return;

            auto own = ownFunctions[importer].find(name);
            if (own != ownFunctions[importer].end() && hasLabel(own->second, "@overwrite")) return;

            LogError("Imported function '" + name + "' conflicts with another function, import it with an alias or mark your function with @overwrite");
        };

        for (const auto& [path, alias] : import->paths) {
            // use mono.core.strings -> strings.reverse : rev. Без alias имя в коде короткое: reverse
            if (path.size() > 1 && path[1].find('.') != std::string::npos) {
                auto members = namespaceFunctions.find(path[0]);
                auto member = members == namespaceFunctions.end() ? nullptr
                            : members->second.count(path[1]) ? members->second.at(path[1]) : nullptr;
                if (!member) continue; // Линкер уже сообщил о неизвестном имени
                if (hasLabel(member, "@private"))
                    LogError("Function '" + path[1] + "' is private in module '" + path[0] + "'", import);
                if (!member->typeParameters.empty())
                    LogError("Generic function '" + path[1] + "' cannot be imported by name yet, import the whole module: use " + path[0], import);
                addImport(alias.empty() ? path[1].substr(path[1].rfind('.') + 1) : alias, member);
                continue;
            }

            auto source = ownFunctions.find(path[0]);
            if (source == ownFunctions.end()) continue;

            if (path.size() > 1) {
                auto symbol = source->second.find(path[1]);
                if (symbol == source->second.end()) continue; // Не функция: переменная или структура

                if (hasLabel(symbol->second, "@private"))
                    LogError("Function '" + path[1] + "' is private in module '" + path[0] + "'");

                addImport(alias.empty() ? path[1] : alias, symbol->second);
            }
            else {
                // Функции зависимости видны с именем пакета: utils.trim
                const auto package = project::dependencyOfModule(path[0]);
                const std::string prefix = package && package != project::dependencyOfModule(importer) ? package->name + "." : "";
                for (const auto& [name, function] : source->second) {
                    if (!hasLabel(function, "@private"))
                        addImport(prefix + name, function);
                }
            }
        }
    }

    for (const auto& [importer, mark] : marks) {
        currentModuleName = importer;
        for (const auto& mention : mark->typeMentions) {
            auto place = std::make_shared<IdentifierNode>(mention.space);
            place->line = mention.line; place->column = mention.column;
            checkNamespaceVisible(mention.space, place);
        }
    }

    // Поле P и метод [P]next() внутри namespace a говорят об a.P. Имена нужны до обхода: тип поля читают и раньше
    const auto qualifyFunction = [&](const std::shared_ptr<FunctionNode>& function) {
        qualifyStructNames(function->returnType);
        for (const auto& parameter : function->parameters) qualifyStructNames(parameter.first);
    };
    for (const auto& [space, structure] : structures) {
        contexts[0].currentNamespace = space;
        if (auto body = std::dynamic_pointer_cast<BlockNode>(structure->body))
            for (const auto& member : body->statements) {
                if (auto field = std::dynamic_pointer_cast<VariableAssignNode>(member)) qualifyStructNames(field->type);
                else if (auto method = std::dynamic_pointer_cast<FunctionNode>(member)) qualifyFunction(method);
            }
    }
    for (const auto& [name, declared] : declaredFunctions)
        if (auto function = std::dynamic_pointer_cast<FunctionNode>(declared); function && function->typeParameters.empty()) {
            const std::string space = namespaceOf(name);
            contexts[0].currentNamespace = namespaceModules.count(space) ? space : "";
            qualifyFunction(function);
        }
    contexts[0].currentNamespace = "";

    // Сигнатуры видны выше определения функции: Box<i32> из них нужен до её обхода. Шаблоны уже собраны
    for (const auto& [name, declared] : declaredFunctions)
        if (auto function = std::dynamic_pointer_cast<FunctionNode>(declared); function && function->typeParameters.empty()) {
            instantiateStruct(function->returnType->toString());
            for (const auto& parameter : function->parameters) instantiateStruct(parameter.first->toString());
        }
}

void TypeSymbolVisitor::checkNamespaceVisible(const std::string& name, const std::shared_ptr<ASTNode>& node) {
    auto owner = namespaceModules.find(name);
    if (owner == namespaceModules.end()) return;
    const std::string here = moduleNameOf(currentModuleName);
    if (here == owner->second || importedModules[here].contains(owner->second)) return;
    LogError("Namespace '" + name + "' is not imported in this module", node, "add: use " + owner->second);
}

void TypeSymbolVisitor::checkNotPrivate(const std::string& name, const std::shared_ptr<ASTNode>& node) {
    auto owner = namespaceModules.find(namespaceOf(name));
    auto declared = declaredFunctions.find(name);
    if (owner == namespaceModules.end() || declared == declaredFunctions.end()) return;
    auto function = std::dynamic_pointer_cast<FunctionNode>(declared->second);
    if (!function || !hasLabel(function, "@private") || moduleNameOf(currentModuleName) == owner->second) return;
    LogError("Function '" + name.substr(0, name.find('(')) + "' is private in module '" + owner->second + "'", node);
}

void TypeSymbolVisitor::visit(ProgramNode &node)
{
    this->program = std::make_shared<ProgramNode>(node);

    // Сначала собираем объявления, чтобы функцию можно было вызвать выше её определения
    collectDeclarations(node);
    auto startupScope = analysis.enterProgram();

    for (const auto& statement : node.body) {
        currentStatement = statement;
        statement->accept(*this);
    }

    // Кодгену копии шаблонов нужны как обычные функции
    node.body.insert(node.body.end(), genericInstances.begin(), genericInstances.end());
    node.body.insert(node.body.begin(), hoistedStructs.begin(), hoistedStructs.end());
}

void TypeSymbolVisitor::visit(NamespaceNode &node)
{
    // Добавляем пространство имён в текущий контекст
    contexts.back().namespaces[node.name] = node.shared_from_this();

    // Внутри namespace можно объявить только enum: его значения это константы, у них нет своей области видимости
    const bool nestedEnum = node.isEnum && contexts.size() == 1 && !contexts.back().currentNamespace.empty();
    if(!contexts.back().scopePath.empty() && !nestedEnum)
        LogError("Only an enum can be declared inside a namespace");

    // Уже зарегистрирован в collectDeclarations
    const std::string outerScopePath = contexts.back().scopePath, outerNamespace = contexts.back().currentNamespace;
    contexts.back().scopePath = node.name;
    contexts.back().currentNamespace = node.name;
    // Проходим по телу пространства имён
    node.body->accept(*this);
    contexts.back().scopePath = outerScopePath; // Возвращаем внешний namespace после обработки тела
    contexts.back().currentNamespace = outerNamespace;
}

// Функция C так, как её видит компоновщик: знак числа и тип под указателем не важны
static std::string cSignature(const FunctionNode& function) {
    auto shape = [](const std::shared_ptr<TypeNode>& type) -> std::string {
        std::string name = type->toString();
        if (name == "char") return "i8";
        if (isUnsignedTypeName(name)) return "i" + name.substr(1);
        return name == "string" || name == "cstr" || name.starts_with("ptr<") ? "ptr" : name;
    };
    std::string result = shape(function.returnType) + "(";
    for (const auto& [type, name] : function.parameters) result += shape(type) + ",";
    return result;
}

void TypeSymbolVisitor::visit(FunctionNode &node)
{
    if (!node.typeParameters.empty()) return; // Проверяются только копии шаблона
    auto effectScope = analysis.enter(node);
    ui::stageDetail(node.name);
    std::string visibleName = node.name;
    const std::string parent = contexts.back().scopePath;
    // Функция namespace получает полное имя ns.f, как структура в StructClass.cpp. Обычно его уже дал collectDeclarations
    if (contexts.size() == 1 && node.associated.empty() && !parent.empty()) {
        if (node.name.starts_with(parent + ".")) visibleName = node.name.substr(parent.size() + 1);
        else node.name = parent + "." + node.name;
    }
    // Проверяем, существует ли функция в реестре(в текущем контексте или глобальном)
    // Если вызов выше определения уже положил сюда эту же функцию, это не повтор
    auto existingFunction = contexts.back().functions.find(node.name);
    if(node.associated.empty() && existingFunction != contexts.back().functions.end() && existingFunction->second != node.shared_from_this()) {
        if(contexts[0].functions.find(node.name) != contexts[0].functions.end()) {
            LogError("Function already defined in global context: " + node.name);
        }
        LogError("Function already defined: " + node.name);
    }

    // У каждой локальной функции свой символ LLVM, иначе одноимённые в разных функциях сольются в одну
    static int localFunctions = 0;
    if (contexts.size() > 1 && node.associated.empty())
        node.name += "::local " + std::to_string(++localFunctions); // С пробелом: helper::local1 это ещё и local1 из модуля helper

    std::vector<std::string> labels = contexts.back().labels;
    labels.insert(labels.end(), node.labels.begin(), node.labels.end()); // Добавляем метки функции в текущий контекст

    std::unordered_map<std::string, std::shared_ptr<TypeNode>> args = {};

    // Простой тип возврата может быть void, которого нет в реестре типов. Box<i32> это копия шаблона: её надо создать
    // Короткое имя структуры из namespace (Addr) тоже надо переписать на полное
    if (node.returnType->toString() != "void") {
        node.returnType->accept(*this);
    }

    // Проходим по параметрам функции
    for (const auto& param : node.parameters) {
        param.first->accept(*this); // Проверяем тип параметра
        // Тут типы параметров не проверяются, так как они могут быть разными и это нормально

        /* TODO: Проверь перекрытие имён
        if(std::find(labels.begin(), labels.end(), "@pure") == labels.end()) { // Если функция не является чистой
            if (contexts.back().variables.find(param.second) != contexts.back().variables.end()) {
                LogError("Parameter already defined: " + param.second);
            }
        }
        */

        if (std::find(node.labels.begin(), node.labels.end(), param.second) != node.labels.end()) {
            LogError("Parameter cannot have the same name as a label: " + param.second);
        }

        if (args.find(param.second) != args.end()) {
            LogError("Parameter already defined: " + param.second, node.shared_from_this());
        }

        // Добавляем параметр в реестр
        args[param.second] = param.first;
    }

    // Если функция не является чистой, то хуярим ей все предыдущие переменные
    std::unordered_map<std::string, std::shared_ptr<ASTNode>> variables = {};
    std::unordered_map<std::string, std::shared_ptr<ASTNode>> functions = {};

    if(std::find(labels.begin(), labels.end(), "@pure") == labels.end())
    {
        // Только глобальные: локальная функция живёт в своём кадре стека и чужие alloca читать не может
        variables = contexts[0].variables;
        functions = node.associated.empty() ? contexts.back().functions : contexts[0].functions;
    }
    else
    {
        for (const auto& [name, global] : contexts[0].variables)
            if (isImmutableGlobal(global)) variables[name] = global;
        for (const auto& func : contexts.back().functions) {
            if (auto funcNode = std::dynamic_pointer_cast<FunctionNode>(func.second)) {
                if (std::find(funcNode->labels.begin(), funcNode->labels.end(), "@pure") != funcNode->labels.end()) { // Если функция является чистой
                    functions[func.first] = func.second;
                }
            }
        }
    }
    
    // Метод с именем main это обычный метод
    const bool isEntry = node.associated.empty() && (std::find(labels.begin(), labels.end(), "@entry") != labels.end() || node.name == "main");
    if(isEntry)
        if(node.returnType->toString() != "i32" && node.returnType->toString() != "void")
            LogError("Function " + node.name + " must return i32 or void");

    // Аргументов программы пока нет: параметры пришлось бы заполнять нулями, а пустая ссылка это падение
    if(isEntry && !node.parameters.empty())
        LogError("Entry function " + node.name + " cannot have parameters yet", node.shared_from_this());

    // Тест зовёт раннер ms test: аргументов ему взять неоткуда, а провал виден по панике или result с ошибкой
    if (std::find(node.labels.begin(), node.labels.end(), "@test") != node.labels.end()) {
        if (!node.associated.empty() || contexts.size() > 1 || !node.typeParameters.empty())
            LogError("Test " + node.name + " must be a top-level non-generic function", node.shared_from_this());
        if (isEntry)
            LogError("Test " + node.name + " cannot be an entry function", node.shared_from_this());
        if (!node.parameters.empty())
            LogError("Test " + node.name + " cannot have parameters", node.shared_from_this());
        const std::string returned = node.returnType->toString();
        if (returned != "void" && returned != "result<void>")
            LogError("Test " + node.name + " must return void or result<void>", node.shared_from_this());
    }

    // Если не вывилась ошибка, добавляем функцию в реестр
    Context currentFunction = {
        .labels = labels, // Добавляем метки функции
        .variables = variables, // Добавляем переменные текущего контекста
        .functions = functions, // Добавляем функции текущего контекста
        .currentFunctionName = node.name,       // Имя функции 
        .currentNamespace = contexts.back().currentNamespace,
        .returnType = node.returnType,          // Тип возвращаемого значения
        .returnedValue = false                  // Возвращаемое значение
    };
    currentFunction.scopePath = parent.empty() ? visibleName : parent + "." + visibleName;

#if DEBUG
    std::cout << "Current scope path: " << currentFunction.scopePath << std::endl;
#endif
    // Добавляем параметры функции в текущий контекст
    for (const auto& param : args) {
        auto varNode = std::make_shared<VariableAssignNode>(
            param.first, false, std::dynamic_pointer_cast<TypeNode>(param.second), nullptr);
        
        varNode->inferredType = varNode->type; // <-- инициализация inferredType

        // Добавляем переменную в реестр
        currentFunction.variables[param.first] = varNode;
    }

    // Захваченное лямбдой видно как константа: это копия значения на момент создания
    for (const auto& [type, name] : node.captures) {
        auto captured = std::make_shared<VariableAssignNode>(name, false, type, nullptr);
        captured->isCaptured = true;
        captured->isConst = node.constCaptures.count(name) != 0;
        captured->inferredType = type;
        currentFunction.variables[name] = captured;
    }
    for (const auto& [type, name] : node.unassignedFinals) {
        auto captured = std::make_shared<VariableAssignNode>(name, false, type, nullptr);
        captured->isCaptured = captured->isDeferred = true; // checkFinalAssigned не найдёт присваивания и не даст прочитать
        captured->inferredType = type;
        deferredFinals.push_back(captured);
        currentFunction.variables[name] = captured;
    }

    // Если функция находится в глобальном контексте, то добавляем ее в глобальный реестр(глобальный контекст - это первый элемент в векторе)
    // Если функция не является методом класса, то добавляем ее в глобальный реестр
    // Метод вызывается только через объект, как функция он не виден
    if(node.associated.empty()) {
        if(contexts.size() == 1) // снаружи функция namespace видна только по полному имени
            contexts[0].functions[node.name] = node.shared_from_this();
        else {
            contexts.back().functions[node.name] = node.shared_from_this();
            contexts.back().functions[visibleName] = node.shared_from_this();
        }

        currentFunction.functions[node.name] = node.shared_from_this(); // Добавляем функцию в текущий контекст
        currentFunction.functions[visibleName] = node.shared_from_this();
    }
    
    if (!node.pluginPath.empty()) {
        if (const std::string error = pluginSignatureError(node); !error.empty()) LogError(error, node.shared_from_this());
        return;
    }
    if (!node.foreignLibrary.empty()) {
        if (node.returnType->toString() != "void" && !isCScalar(node.returnType))
            LogError("C return type must be a scalar, pointer or void", node.shared_from_this());
        for (auto& param : node.parameters)
            if (!isCScalar(param.first) && param.first->toString() != "string")
                LogError("C parameter must be a scalar, pointer or cstr", node.shared_from_this());
        // Имена C одни на всю программу: компоновщик не различает библиотеки
        if (registry.builtinFunctions.contains(node.foreignSymbol) || node.foreignSymbol == "scat_n")
            LogError("'" + node.foreignSymbol + "' is already a function of the MONOSCRIPT runtime, it cannot come from library '" +
                     node.foreignLibrary + "'", node.shared_from_this());
        const auto [first, added] = foreignSymbols.emplace(node.foreignSymbol, std::static_pointer_cast<FunctionNode>(node.shared_from_this()));
        if (!added && first->second->foreignLibrary != node.foreignLibrary)
            LogError("C function '" + node.foreignSymbol + "' is already declared from library '" + first->second->foreignLibrary +
                     "', it cannot also come from '" + node.foreignLibrary + "'", node.shared_from_this());
        else if (!added && cSignature(*first->second) != cSignature(node))
            LogError("C function '" + node.foreignSymbol + "' is already declared with another signature", node.shared_from_this());
        return;
    }
    // Добавляем функцию в реестр
    contexts.push_back(currentFunction);

    // Проверяем тело функции
    const bool outerInMethod = insideMethod;
    insideMethod = !node.associated.empty();
    if (!node.contracts.pre.empty() || !node.contracts.post.empty()) {
        // Separate scope: contracts can read parameters and immutable globals, never body locals or mutable globals.
        auto& scope = contexts.back();
        scope.labels.push_back("@pure");
        scope.labels.push_back("$contract");
        std::erase_if(scope.variables, [&](const auto& v) {
            if (args.count(v.first)) return false;
            auto global = contexts[0].variables.find(v.first);
            return global == contexts[0].variables.end() || global->second != v.second || !isImmutableGlobal(v.second);
        });
        auto bind = [&](const std::string& name, std::shared_ptr<TypeNode> type) {
            auto var = std::make_shared<VariableAssignNode>(name, true, type, nullptr);
            var->inferredType = type;
            contexts.back().variables[name] = var;
        };
        auto check = [&](const auto& expr) {
            expr->accept(*this);
            auto type = expr->implicitCastTo ? expr->implicitCastTo : expr->inferredType;
            if (!type || type->toString() != "i1")
                LogError("Contract must be a boolean expression (i1)", expr);
        };
        for (auto& expr : node.contracts.pre) check(expr);
        for (auto& [name, expr] : node.contracts.snapshots) {
            expr->accept(*this);
            auto type = expr->implicitCastTo ? expr->implicitCastTo : expr->inferredType;
            auto t = type ? type->toString() : "";
            if (!isIntegerTypeName(t) && !isFloatType(t) && t != "char")
                LogError("old() requires a scalar value", expr);
            bind(name, type);
        }
        if (node.returnType->toString() != "void") bind("result", node.returnType);
        else contexts.back().variables.erase("result");
        for (auto& expr : node.contracts.post) check(expr);
        contexts.back() = currentFunction;
    }
    auto outerResults = std::exchange(localResults, {});
    node.body->accept(*this);
    // r ^= save() без чтения r теряет ошибку так же молча, как save() без переменной
    for (const auto& [variable, declaration] : localResults)
        if (!readVariables.contains(variable))
            LogError("Result '" + variable->name + "' is never checked, its error would be lost", declaration,
                     "use " + variable->name + ".ok or " + variable->name + "?, or write _ ^= ... to ignore it on purpose");
    localResults = std::move(outerResults);
    insideMethod = outerInMethod;

    if(contexts.back().returnedValue == false && contexts.back().returnType->toString() != "void") {
        LogError("Function " + node.name + " must return a value of type " + contexts.back().returnType->toString(), node.shared_from_this(),
                 "add a return at the end: some path through " + node.name + " ends without one");
    }

    contexts.pop_back(); // Убираем текущий контекст
    
    node.inferredType = node.returnType; // Устанавливаем тип функции
}

void TypeSymbolVisitor::checkCallArguments(std::vector<std::shared_ptr<ASTNode>>& arguments,
                                           const std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>>& parameters,
                                           size_t firstParameter, const std::string& name)
{
    for (size_t i = 0; i < arguments.size(); ++i) {
        const auto& parameter = parameters[i + firstParameter].first;
        const std::string paramType = parameter->toString();

        // Литерал сам не знает свой тип, его задаёт параметр
        if (std::dynamic_pointer_cast<BlockNode>(arguments[i])) {
            validateCollectionElements(parameter, arguments[i], false);
            arguments[i]->inferredType = parameter;
            continue;
        }
        if (auto none = std::dynamic_pointer_cast<NoneNode>(arguments[i]);
            none && none->isEmptyLiteral && (paramType.starts_with("array<") || paramType.starts_with("map<")))
            arguments[i]->inferredType = parameter;

        checkConversion(arguments[i], paramType, name + ", argument " + std::to_string(i + 1) + ": ");
    }
}

// Чем заканчивается инструкция, после которой дальше по блоку не идут. Пустая строка: идут.
// `while true` не считаем: после него компилятор сам просит return
static std::string leavesBlock(const std::shared_ptr<ASTNode>& node) {
    if (!node) return "";
    std::string how;
    if (std::dynamic_pointer_cast<ReturnNode>(node)) how = "return";
    else if (std::dynamic_pointer_cast<BreakNode>(node)) how = "break";
    else if (std::dynamic_pointer_cast<ContinueNode>(node)) how = "continue";
    else if (auto call = std::dynamic_pointer_cast<CallNode>(node); call && call->callee == "panic") how = "panic";
    else if (auto block = std::dynamic_pointer_cast<BlockNode>(node)) {
        if (block->unreachable) return "match";
        for (const auto& statement : block->statements)
            if (auto inner = leavesBlock(statement); !inner.empty()) return inner;
        return "";
    } else if (auto branch = std::dynamic_pointer_cast<IfNode>(node); branch && branch->elseBlock) {
        const auto a = leavesBlock(branch->thenBlock), b = leavesBlock(branch->elseBlock);
        if (a.empty() || b.empty()) return "";
        return a == "panic" || b == "panic" ? "panic" : "if";
    }
    // return под одну ОС не делает мёртвым код для другой
    return !how.empty() && ErrorEngine::getInstance().platformLine(node->line) ? "" : how;
}

static bool fromMatch(const std::shared_ptr<ASTNode>& node) {
    auto block = std::dynamic_pointer_cast<BlockNode>(node);
    return block && block->match;
}

void TypeSymbolVisitor::warnDeadCode(const BlockNode& block) {
    std::string how;
    std::shared_ptr<ASTNode> exit;
    for (const auto& statement : block.statements) {
        if (!statement || std::dynamic_pointer_cast<FunctionNode>(statement) || std::dynamic_pointer_cast<StructNode>(statement)) continue;
        if (how.empty()) {
            how = leavesBlock(statement);
            exit = statement;
            continue;
        }
        // После panic компилятор сам просит return в конце функции
        if (how == "panic" && std::dynamic_pointer_cast<ReturnNode>(statement) && statement == block.statements.back()) return;
        if (statement->line < 0 || !deadLines.insert(statement->line).second) return;
        ErrorEngine::getInstance().warn(statement->line, statement->column, how == "if"
            ? std::string("This code never runs: every branch of the ") + (fromMatch(exit) ? "match" : "if") + " above leaves"
            : "Code after " + how + " never runs",
            "remove it, or move it above line " + std::to_string(ErrorEngine::getInstance().displayLine(exit->line)));
        return;
    }
}

// Ветки match подходят к типу значения, не повторяются и разбирают все случаи
void TypeSymbolVisitor::checkMatch(MatchInfo& match, const std::shared_ptr<ASTNode>& node) {
    if (contexts.back().currentFunctionName.empty()) LogError("match outside of function", node);
    match.subject->accept(*this);
    const std::string type = match.subject->inferredType ? match.subject->inferredType->toString() : "";
    match.type = type;
    const bool isResult = type.starts_with("result<");
    if (!isResult && !enumTypeNames().count(type))
        LogError("match works on an enum or result<T>, got " + type, match.subject);
    if (isResult != match.onResult)
        LogError(isResult ? "The branches of a match on " + type + " are ok(name) and err(name)"
                          : "ok and err branches need a result<T>, got " + type, match.arms.front().place);

    if (isResult) {
        for (const auto& arm : match.arms) {
            const bool empty = arm.member == "ok" && type == "result<void>";
            if (empty && !arm.binding.empty()) LogError("result<void> has no value: write ok()", arm.place);
            if (!empty && arm.binding.empty())
                LogError("Name the " + std::string(arm.member == "ok" ? "value" : "error") + ": " + arm.member + "(name), or "
                    + arm.member + "(_) to ignore it on purpose", arm.place);
        }
        if (match.arms.size() == 1 && !match.hasElse)
            LogError("match does not handle " + std::string(match.arms[0].member == "ok" ? "err" : "ok") + ": add the branch or else", node);
        return;
    }

    // Имя члена -> число: у двух членов оно может быть общим, и тогда одна ветка закрывает оба
    std::vector<std::pair<std::string, int64_t>> members;
    auto declared = std::dynamic_pointer_cast<NamespaceNode>(registry.findNamespace(type));
    if (auto body = declared ? std::dynamic_pointer_cast<BlockNode>(declared->body) : nullptr)
        for (const auto& statement : body->statements)
            if (auto member = std::dynamic_pointer_cast<VariableAssignNode>(statement))
                if (auto number = std::dynamic_pointer_cast<NumberNode>(member->expression))
                    members.emplace_back(member->name.substr(member->name.rfind('.') + 1), number->value); // после обхода имя уже полное: Color.Red
    std::map<int64_t, std::string> handled;
    for (const auto& arm : match.arms) {
        auto member = std::find_if(members.begin(), members.end(), [&](const auto& m) { return m.first == arm.member; });
        if (member == members.end()) LogError("Enum " + type + " has no member named " + arm.member, arm.place);
        auto [first, added] = handled.emplace(member->second, arm.member);
        if (!added) LogError(first->second == arm.member ? "Duplicate " + arm.member + " branch in match"
            : "This branch never runs: " + arm.member + " has the same value as " + first->second, arm.place);
    }
    if (match.hasElse) return;
    std::string missing;
    for (const auto& [name, value] : members)
        if (!handled.count(value)) missing += (missing.empty() ? "" : ", ") + type + "." + name;
    if (!missing.empty()) LogError("match does not handle " + missing + ": add the branches or else", node);
}

void TypeSymbolVisitor::visit(BlockNode &node)
{
    warnDeadCode(node);
    if (node.unsafeBlock) {
        analysis.add(node, "mem.unsafe");
        // A @pure function may use unsafe too: it can call only @pure extern functions there
        if (contexts.back().currentFunctionName.empty() || contexts.back().isStruct)
            LogError("unsafe requires a function", node.shared_from_this());
        ++contexts.back().unsafeDepth;
    }
    const auto outerStatement = currentStatement;
    struct Restore { std::shared_ptr<ASTNode>& slot; std::shared_ptr<ASTNode> value; ~Restore() { slot = value; } } restore{currentStatement, outerStatement};
    for (const auto& statement : node.statements) {
        if (statement && statement->line >= 0) currentStatement = statement;
        // Перед цепочкой if, но после временной переменной: её тип уже известен
        if (node.match && statement == node.statements.back()) checkMatch(*node.match, node.shared_from_this());
        statement->accept(*this);

        // Забытая проверка ошибки: write_text(...) без чтения результата молча теряет ошибку
        auto pipe = std::dynamic_pointer_cast<BinaryOpNode>(statement);
        if (std::dynamic_pointer_cast<CallNode>(statement) || std::dynamic_pointer_cast<AccessExpression>(statement) ||
            std::dynamic_pointer_cast<UnaryOpNode>(statement) || (pipe && pipe->op == "|>")) {
            const std::string type = statement->inferredType ? statement->inferredType->toString() : "";
            if (type.starts_with("result<"))
                LogError("The result is not used: check it, or write _ ^= ... to ignore it on purpose", statement);
        }
    }
    if (node.unsafeBlock) --contexts.back().unsafeDepth;
    if (node.unreachable) contexts.back().returnedValue = true; // return в конце функции после полного match не нужен
    std::erase_if(node.statements, [](auto& s) { return std::dynamic_pointer_cast<StructNode>(s) != nullptr; });

}

static std::string getType(std::shared_ptr<ASTNode> expression, std::string type) {
    if (auto num = std::dynamic_pointer_cast<NumberNode>(expression)) 
        return num->inferredType->toString();
    else if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(expression)) 
        if (bin->op == "|>")
            return type;
        else if (bin->op == "and" || bin->op == "or" || bin->op == "==" || bin->op == "!=" || bin->op.rfind("icmp_", 0) == 0 || bin->op.rfind("fcmp_", 0) == 0)
            return "i1";
        else
            return type;
    else if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(expression))
        return (unary->op == "neg" || isOpaque(*unary) || unary->op == "bnot") ? type : "i1";
    else
        return type;
};

void TypeSymbolVisitor::visit(VariableAssignNode &node)
{
    if (node.isLate) LogError("late is only allowed on struct fields", node.shared_from_this());
    // Переменная namespace получает полное имя Xyi.x, как функции и структуры
    if (contexts.size() == 1 && !contexts.back().currentNamespace.empty())
        node.name = contexts.back().currentNamespace + "." + node.name;
    // Проверяем, существует ли переменная в реестре. _ можно объявлять сколько угодно: так игнорируют result
    if (node.name != "_" && contexts.back().variables.find(node.name) != contexts.back().variables.end()) {
        LogError("Variable already defined: " + node.name);
    }

    // Проверяем тип переменной
    node.type->accept(*this);
    std::string varType = node.type->toString();
    // Stack<i32> s = Stack(): аргументы шаблона берутся из типа переменной, как у [] и ok(x)
    if (auto call = std::dynamic_pointer_cast<CallNode>(node.expression);
        call && genericStructs.count(call->callee) && varType.starts_with(call->callee + "<"))
        call->callee = varType;
    bool isAuto = false;
    bool isStrict = checkLabels("@strict");

    if (varType == "auto")
        if(!isStrict || node.fromMatch || node.name == "_") // _ ^= f() ничего не заводит, это явный отказ от значения
            isAuto = true;
        else
            LogError("auto is not allowed in strict mode", node.shared_from_this());

    if (
        varType == "none"
        || varType == "null"
        || varType == "void"
    ) {
        LogError("Type cannot be " + varType, node.shared_from_this());
    }
    
    if (varType.starts_with("ptr<") && std::dynamic_pointer_cast<NoneNode>(node.expression))
        LogError("Pointer requires an explicit initializer", node.shared_from_this());
    // Объект это ссылка: без значения в переменной оказалась бы пустая ссылка
    if (auto noValue = std::dynamic_pointer_cast<NoneNode>(node.expression); noValue && !isAuto) {
        const bool isCollection = varType.starts_with("array<") || varType.starts_with("map<") || varType.starts_with("result<");
        if (noValue->isEmptyLiteral && !isCollection)
            LogError("Empty literal cannot initialize variable '" + node.name + "' of type " + varType, node.shared_from_this());

        // final получит значение позже, а читать его до этого нельзя, поэтому пустой ссылки никто не увидит
        if (!noValue->isEmptyLiteral && node.isDeferred) {
            if (contexts.back().currentFunctionName.empty())
                LogError("Global final variable '" + node.name + "' must have a value", node.shared_from_this());
        } else if (!noValue->isEmptyLiteral && node.isConst) {
            LogError("Constant '" + node.name + "' must have a value", node.shared_from_this());
        // У func и enum нет значения по умолчанию: пустая функция упадёт при вызове, а 0 может не быть значением enum
        } else if (!noValue->isEmptyLiteral && (isCollection || registry.findStruct(varType) || varType.starts_with("func<") || enumTypeNames().count(varType))) {
            LogError("Variable '" + node.name + "' of type " + varType + " must have a value", node.shared_from_this());
        }
    }

    if (isAuto) {
        if (std::dynamic_pointer_cast<NoneNode>(node.expression))
            LogError("Cannot infer type of empty value for variable '" + node.name + "', declare the type explicitly", node.shared_from_this());

        if (auto block = std::dynamic_pointer_cast<BlockNode>(node.expression)) {
            std::shared_ptr<TypeNode> inferredType = infer_collection_type_revised(block);

            if (inferredType->toString() == "auto_empty_collection") {
                bool blockIsMapSyntax = false; 

                if (blockIsMapSyntax) {
                    auto mapType = std::make_shared<GenericTypeNode>("map");
                    mapType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("auto"));
                    mapType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("auto"));
                    node.type = mapType;
                } else {
                    auto arrayType = std::make_shared<GenericTypeNode>("array");
                    arrayType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("auto"));
                    node.type = arrayType;
                }
                LogError("Ambiguous empty collection initializer for 'auto' variable '" + node.name + "'. Resolved based on syntax (assuming array if unclear).", node.shared_from_this());
            } else if (inferredType->toString().rfind("error_", 0) == 0) {
                LogError("Failed to infer type for collection assigned to 'auto' variable '" + node.name + "': " + inferredType->toString(), node.expression);
            }
            else {
                node.type = inferredType;
                node.type->accept(*this); // Выведенный тип подчиняется тем же правилам, что и написанный
            }
            varType = node.type->toString(); // Обновляем varType после вывода
        }
    }
    if (varType.starts_with("array<")
        || varType.starts_with("map<")
    ) {
#if DEBUG
        ASTDebugger::debug(node.expression);
#endif
        validateCollectionElements(node.type, node.expression, isAuto);
        
    }
    else
    {
#if DEBUG
        IC(node.expression->inferredType);
#endif
        // Литерал коллекции остался бы без типа, и проверки ниже упали бы на пустом указателе
        if (std::dynamic_pointer_cast<BlockNode>(node.expression))
            LogError("Collection literal cannot initialize variable '" + node.name + "' of type " + varType, node.expression);
        node.expression->accept(*this);
        auto exprType = node.expression->implicitCastTo ? node.expression->implicitCastTo
                                                        : node.expression->inferredType;
        if (exprType && exprType->toString() == "void")
            LogError("Cannot bind void value to a variable", node.expression);
        if (isAuto && exprType && exprType->toString() == "result literal") {
            LogError("Cannot infer the type of " + std::dynamic_pointer_cast<CallNode>(node.expression)->callee + "(), declare it: result<T> " + node.name + " = ...", node.shared_from_this());
        }
        if (isAuto && exprType && exprType->toString() == "chan literal") {
            LogError("Cannot infer the type of chan(), declare it: chan<T> " + node.name + " = chan(n)", node.shared_from_this());
        }

        if (std::dynamic_pointer_cast<GenericTypeNode>(exprType)) {
            if (isAuto)
                node.type = exprType;
            else if (exprType->toString() != varType)
                LogError("Type mismatch: expected " + varType + ", got " + exprType->toString(), node.expression);
        }
        else if (!isAuto) {
            if (exprType->toString() != "none")
                checkConversion(node.expression, varType);
        }
        else {
            if (getTypeRank(exprType->toString()) > 0)
                castNumbersInBinaryTree(node.expression, "auto");

            if(node.expression->implicitCastTo)
                node.type = std::make_shared<SimpleTypeNode>(getType(node.expression, node.expression->implicitCastTo->toString()));
            else
                node.type = std::make_shared<SimpleTypeNode>(getType(node.expression, node.expression->inferredType->toString()));
        }
    }

    // err(error) даёт только читать ok, code и error, как error в attempt: значения там нет, и поменять через неё нечего
    if (node.bindsError) {
        auto errorType = std::make_shared<GenericTypeNode>("result");
        errorType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("void"));
        node.type = errorType;
    }
    else checkPureAlias(node.expression);
    if (!node.isConst) checkConstAlias(node.expression);

    // Добавляем переменную в реестр
    auto varNode = std::make_shared<VariableAssignNode>(node.name, node.isConst, node.type, node.expression);
    varNode->inferredType = node.type; // Устанавливаем тип переменной
    // Явно объявленная локальная func<...> хранит замыкание и вызывается по имени. Замыкание можно хранить и в поле
    // структуры, массиве или map: вызывают его, взяв в локальную func<...>. Глобальную func и auto без лямбды пока нельзя
    auto funcType = std::dynamic_pointer_cast<GenericTypeNode>(node.type);
    const bool localFunction = funcType && funcType->baseName == "func" && contexts.size() > 1 && contexts.back().returnType
        && (!isAuto || std::dynamic_pointer_cast<LambdaNode>(node.expression)); // f ^= [i32](i32: a) -> a + 1
    const bool storedFunction = contexts.size() > 1 && !isAuto && (contexts.back().isStruct || !funcType || funcType->baseName != "func");
    // Ищем func целым словом: структура function это не функция
    const std::string storedType = node.type ? node.type->toString() : "";
    bool holdsFunction = false;
    for (size_t at = storedType.find("func<"); at != std::string::npos && !holdsFunction; at = storedType.find("func<", at + 1))
        holdsFunction = at == 0 || !(isalnum(static_cast<unsigned char>(storedType[at - 1])) || storedType[at - 1] == '_' || storedType[at - 1] == '.');
    if (holdsFunction && !localFunction && !storedFunction) {
        LogError("Functions can only be passed as arguments, not stored in variables: " + node.name, node.shared_from_this());
    }
    if (localFunction) analysis.bind(node.name, node.expression);
    if (localFunction && node.expression) checkPureFuncSource(node.expression, node.name);
    varNode->isDeferred = node.isDeferred;
    if (node.isDeferred) {
        finalLoopDepth[varNode.get()] = loopDepth;
        deferredFinals.push_back(varNode);
    }

    analysis.tableValue(varNode, node.expression, node.type);
    analysis.tableRef(node, varNode, node.type);
    contexts.back().variables[node.name] = varNode;
    if (contexts.size() == 1) analysis.global(varNode);
    if (contexts.size() > 1 && !contexts.back().isStruct && storedType.starts_with("result<") && node.name != "_" && node.name[0] != '$' && !node.bindsError)
        localResults.emplace_back(varNode, node.shared_from_this());
}

static bool isCompareOperator(const std::string& op) {
    return op.starts_with("icmp_") || op.starts_with("fcmp_") ||
           op == "and" || op == "or";
}

void TypeSymbolVisitor::visit(ReturnNode &node)
{
    // Проверяем, существует ли функция в реестре
    if (contexts.back().currentFunctionName.empty()) {
        LogError("Return statement outside of function", node.shared_from_this());
    }

    // return Box(): аргументы шаблона из типа возврата функции
    if (auto call = std::dynamic_pointer_cast<CallNode>(node.expression);
        call && genericStructs.count(call->callee) && contexts.back().returnType
        && contexts.back().returnType->toString().starts_with(call->callee + "<"))
        call->callee = contexts.back().returnType->toString();

    // Проверяем тип возвращаемого значения
    if (node.expression)
    {
        if (auto block = std::dynamic_pointer_cast<BlockNode>(node.expression))
        {
            node.expression->accept(*this);
            validateCollectionElements(contexts.back().returnType, node.expression, false);
        }
        else
        {
            node.expression->accept(*this);
            std::string expectedType = contexts.back().returnType->toString();
            const bool bareReturn = node.expression->inferredType && node.expression->inferredType->toString() == "null";
            if (!(bareReturn && expectedType == "void"))
                checkConversion(node.expression, expectedType, "Return: ");
        }
    }

    checkPureAlias(node.expression);
    checkConstAlias(node.expression);
    analysis.tableValue(nullptr, node.expression, contexts.back().returnType);
    contexts.back().returnedValue = true; // Устанавливаем, что функция вернула значение
}

// TODO: Переделать функцию полность потому что она хуйня ебанная
void TypeSymbolVisitor::visit(VariableReassignNode& node) {
    resolveNamespaceVariable(node.name);
    // Проверяем, существует ли переменная в реестре
    if (contexts.back().variables.find(node.name) == contexts.back().variables.end()) {
        LogError("Variable not found: " + node.name, node.shared_from_this(), hintVariable(node.name));
    }

    std::shared_ptr<VariableAssignNode> varAssign = std::dynamic_pointer_cast<VariableAssignNode>(contexts.back().variables[node.name]);
    std::shared_ptr<TypeNode> varType = varAssign->inferredType;
    std::string varTypeStr = varType->toString();
    node.inferredType = varType; // Кодгену нужен тип, чтобы собрать литерал a = [1, 2]

    if (contexts.front().variables.contains(node.name) && contexts.front().variables.at(node.name) == varAssign)
        analysis.add(node, "state.mutate");
    analysis.touch(varAssign, node.name);
    if (insideMethod && node.name == "self") {
        LogError("Cannot reassign self", node.shared_from_this());
    }
    if (varAssign->isConst && !varAssign->isDeferred) {
        LogError("Cannot reassign constant variable: " + node.name, node.shared_from_this());
    }
    if (varAssign->isCaptured) {
        LogError("Cannot assign to captured variable " + node.name + ": the lambda has its own copy", node.shared_from_this());
    }
    if (varAssign->isDeferred) {
        if (maybeAssignedFinals.count(varAssign.get()))
            LogError("Final variable '" + node.name + "' is already assigned", node.shared_from_this());
        if (loopDepth > finalLoopDepth[varAssign.get()])
            LogError("Final variable '" + node.name + "' cannot be assigned in a loop", node.shared_from_this());
    }

    if (auto funcType = std::dynamic_pointer_cast<GenericTypeNode>(varType); funcType && funcType->baseName == "func")
    {
        analysis.invalidate(node.name);
        checkPureFuncSource(node.expression, node.name);
    }

    std::string expressionType;
    if (varTypeStr.starts_with("array<")
        || varTypeStr.starts_with("map<")
    ) {
        node.expression->accept(*this);
        checkPureAlias(node.expression);
        validateCollectionElements(varType, node.expression, false);
        if (!varAssign->isConst) checkConstAlias(node.expression);
        analysis.tableValue(varAssign, node.expression, varType);
        auto Block = std::dynamic_pointer_cast<BlockNode>(node.expression);
        auto Generic = std::dynamic_pointer_cast<GenericTypeNode>(varType);

        // a = [] или a = b: validateCollectionElements уже всё проверил
        if (!Block) {
            varAssign->expression = node.expression;
            if (varAssign->isDeferred) {
                assignedFinals.insert(varAssign.get());
                maybeAssignedFinals.insert(varAssign.get());
            }
            return;
        }

        // Элементы уже проверил validateCollectionElements
        expressionType = varTypeStr;
    }
    else
    {
        node.expression->accept(*this);
        checkPureAlias(node.expression);
        if (!varAssign->isConst) checkConstAlias(node.expression);
        checkConversion(node.expression, varTypeStr);
        expressionType = varTypeStr;
    }

    if (expressionType != varTypeStr) 
            LogError("Type mismatch: expected " + varTypeStr + ", got " + expressionType, node.expression);

    // Добавляем переменную в реестр
    varAssign->expression = node.expression;

    if (varAssign->isDeferred) {
        assignedFinals.insert(varAssign.get());
        maybeAssignedFinals.insert(varAssign.get());
    }
}

void TypeSymbolVisitor::visit(IfNode& node) {
    // Проверяем, существует ли функция в реестре
    if (contexts.back().currentFunctionName.empty()) {
        LogError("If statement outside of function", node.shared_from_this());
    }

    if (isCollectionLiteral(node.condition))
        LogError("Condition must be of type i1, got a collection literal", node.condition);
    node.condition->accept(*this);
    std::string conditionType = node.condition->inferredType->toString();

    if (conditionType != "i1") 
        LogError("If condition must be of type i1, got " + conditionType, node.condition);
    else 
    {
        auto binaryOp = std::dynamic_pointer_cast<BinaryOpNode>(node.condition);
        if(binaryOp && binaryOp->op != "strcmp_eq") 
                castNumbersInBinaryTree(node.condition, "auto");
        else 
                castNumbersInBinaryTree(node.condition, "auto");
    }

    // Ветки идут независимо: присваивание final в одной не видно в другой
    const auto assignedBefore = assignedFinals;
    const auto maybeBefore = maybeAssignedFinals;

    // Создаем новый контекст для блока if
    contexts.push_back(contexts.back());

    contexts.back().currentFunctionName = "if";

    // Проверяем блок if
    node.thenBlock->accept(*this);
    const bool thenReturned = contexts.back().returnedValue;

    // Убираем контекст блока if
    contexts.pop_back();

    const auto assignedInThen = assignedFinals;
    const auto maybeInThen = maybeAssignedFinals;
    assignedFinals = assignedBefore;
    maybeAssignedFinals = maybeBefore;
    bool elseReturnedAll = false;

    // Проверяем блок else
    if (node.elseBlock) {
        // Создаем новый контекст для блока else
        contexts.push_back(contexts.back());

        contexts.back().currentFunctionName = "else";

        // Проверяем блок else
        node.elseBlock->accept(*this);
        const bool elseReturned = contexts.back().returnedValue;
        elseReturnedAll = elseReturned;

        // Убираем контекст блока else
        contexts.pop_back();

        // Если return есть в обеих ветках, то функция точно вернула значение
        if (thenReturned && elseReturned)
            contexts.back().returnedValue = true;
    }

    // После if код продолжается только из веток без return.
    // Здесь сейчас состояние после else или, если его нет, состояние до if
    if (elseReturnedAll && !thenReturned) {
        assignedFinals = assignedInThen;
        maybeAssignedFinals = maybeInThen;
    } else if (!thenReturned) {
        std::set<const ASTNode*> both;
        for (const auto* variable : assignedInThen)
            if (assignedFinals.count(variable)) both.insert(variable);
        assignedFinals = both;
        maybeAssignedFinals.insert(maybeInThen.begin(), maybeInThen.end());
    }
}

void TypeSymbolVisitor::visit(ForNode& node) {
    // Проверяем, существует ли функция в реестре
    if (contexts.back().currentFunctionName.empty()) {
        LogError("For statement outside of function", node.shared_from_this());
    }

    if (contexts.back().variables.find(node.varName) != contexts.back().variables.end()) {
        LogError("Variable already defined: " + node.varName, node.shared_from_this());
    }

    // range это конструкция языка, а не функция: for i in range(n)
    auto range = std::dynamic_pointer_cast<CallNode>(node.iterable);
    if (range && range->callee == "range") {
        if (range->arguments.empty() || range->arguments.size() > 2) {
            LogError("range expects 1 or 2 arguments, got " + std::to_string(range->arguments.size()), node.iterable);
        }

        // Счётчик i32, если значение не требует i64
        std::shared_ptr<TypeNode> limitType;
        std::string counterType = "i32";
        for (const auto& bound : range->arguments) {
            bound->accept(*this);
            limitType = bound->implicitCastTo ? bound->implicitCastTo : bound->inferredType;
            if (!limitType || getTypeRank(limitType->toString()) == 0 || isFloatType(limitType->toString())) {
                LogError("range expects an integer, got " + (limitType ? limitType->toString() : std::string("unknown")), bound);
            }
            if (limitType->toString() == "i64") counterType = "i64";
        }
        for (const auto& bound : range->arguments) {
            checkConversion(bound, counterType);
        }
        node.varType = registry.findType(counterType);
        node.iterable->inferredType = limitType;
    }
    else {
        // Проверяем тип переменной
        node.iterable->accept(*this);
        auto collection = std::dynamic_pointer_cast<GenericTypeNode>(node.iterable->inferredType);
        if (node.iterable->inferredType && node.iterable->inferredType->toString() == "string") {
            node.varType = registry.findType("char"); // for c in s: по байтам строки
        } else {
            // for x in ch: читает канал, пока его не закроют и не опустошат
            if (!collection || (collection->baseName != "array" && collection->baseName != "map" && collection->baseName != "chan")) {
                LogError("for expects an array, map, string or range(n), or a channel, got " + (node.iterable->inferredType ? node.iterable->inferredType->toString() : std::string("unknown")), node.iterable);
            }

            node.varType = collection->typeParameters[0]; // Переменная цикла это элемент массива
        }
    }

    // Создаем новый контекст для блока for
    contexts.push_back(contexts.back());

    contexts.back().currentFunctionName = "for";

    // Элемент константной коллекции тоже константа
    const bool constant = holdsObject(node.varType) && !constantBehind(node.iterable).empty();
    auto loopVariable = std::make_shared<VariableAssignNode>(node.varName, constant, node.varType, nullptr);
    loopVariable->inferredType = node.varType;
    contexts.back().variables[node.varName] = loopVariable;

    // Проверяем блок for
    loopDepth++;
    node.body->accept(*this);
    loopDepth--;

    // Убираем контекст блока for
    contexts.pop_back();
}

void TypeSymbolVisitor::visit(WhileNode& node) {
    // Проверяем, существует ли функция в реестре
    if (contexts.back().currentFunctionName.empty()) {
        LogError("If statement outside of function", node.shared_from_this());
    }

    if (isCollectionLiteral(node.condition))
        LogError("Condition must be of type i1, got a collection literal", node.condition);
    node.condition->accept(*this);
    std::string conditionType = node.condition->inferredType->toString();

    if (conditionType != "i1") 
        LogError("If condition must be of type i1, got " + conditionType, node.condition);
    else 
    {
        auto binaryOp = std::dynamic_pointer_cast<BinaryOpNode>(node.condition);
        if(binaryOp && binaryOp->op != "strcmp_eq") 
                castNumbersInBinaryTree(node.condition, "auto");
        else 
                castNumbersInBinaryTree(node.condition, "auto");
    }

    // Создаем новый контекст для блока while
    contexts.push_back(contexts.back());

    contexts.back().currentFunctionName = "while";

    // Проверяем блок while
    loopDepth++;
    node.body->accept(*this);
    loopDepth--;

    // Убираем контекст блока while
    contexts.pop_back();
}

void TypeSymbolVisitor::visit(BreakNode& node) {
    // Проверяем, существует ли функция в реестре
    if (contexts.back().currentFunctionName.empty()) {
        LogError("Break statement outside of function", node.shared_from_this());
    }

    bool inLoop = false;
    for (auto it = contexts.rbegin(); it != contexts.rend(); ++it) {
        if (it->currentFunctionName == "for" || it->currentFunctionName == "while") {
            inLoop = true;
            break;
        }
    }

    if (!inLoop) {
        LogError("Break statement outside of loop", node.shared_from_this());
    }

    node.inferredType = std::make_shared<SimpleTypeNode>("void");
}


// TODO: Сделать проверку 
void TypeSymbolVisitor::visit(ContinueNode& node) {
    // Проверяем, существует ли функция в реестре
    if (contexts.back().currentFunctionName.empty()) {
        LogError("Continue statement outside of function", node.shared_from_this());
    }

    bool inLoop = false;
    for (auto it = contexts.rbegin(); it != contexts.rend(); ++it) {
        if (it->currentFunctionName == "for" || it->currentFunctionName == "while") {
            inLoop = true;
            break;
        }
    }

    if (!inLoop) {
        LogError("Continue statement outside of loop", node.shared_from_this());
    }
    node.inferredType = std::make_shared<SimpleTypeNode>("void");
}

void TypeSymbolVisitor::visit(CallNode& node) { 
    if (checkLabels("$contract")) {
        // A func parameter of an impure function carries no purity guarantee.
        static const std::set<std::string> effects = {
            "spawn", "wait", "chan", "send", "recv", "close", "push", "pop", "resize", "reserve", "copyInto", "del"
        };
        if (node.calleeValue || contexts.back().variables.contains(node.callee) || effects.contains(node.callee))
            LogError("Contracts cannot call mutating or indirect functions: " + node.callee, node.shared_from_this());
    }
    if (checkFFI(node)) return;
    // Проверяем адрес поля без чтения самого значения.
    if (node.callee == "defined") {
        auto field = node.arguments.size() == 1 ? std::dynamic_pointer_cast<AccessExpression>(node.arguments.front()) : nullptr;
        if (field) field->accept(*this);
        if (!field || !field->lateField || field->implicitCastTo)
            LogError("defined requires a late field", node.shared_from_this());
        node.inferredType = registry.findType("i1");
        return;
    }
    auto checkSize = [&](const std::shared_ptr<ASTNode>& arg) {
        auto literal = std::dynamic_pointer_cast<NumberNode>(arg);
        if (!arg->inferredType || resolveExprType(arg) == "i1" || (literal && literal->isBoolLiteral && !arg->implicitCastTo))
            LogError(node.callee + " expects an i32 size", arg);
        checkConversion(arg, "i32", node.callee + ": ");
    };
    auto checkDefault = [&](const std::shared_ptr<TypeNode>& element) {
        const auto name = element->toString();
        if (isIntegerTypeName(name) || isFloatType(name) || name == "char" || name == "string") return;
        if (auto type = std::dynamic_pointer_cast<GenericTypeNode>(element)) {
            if ((type->baseName == "array" && type->typeParameters.size() == 1) ||
                (type->baseName == "map" && type->typeParameters.size() == 2)) return;
        }
        if (auto structure = registry.findStruct(name)) {
            analysis.call(node, &analysis.initializer(*structure), {});
            auto inits = findMethods(structure, "init");
            if (inits.empty()) return;
            for (const auto& init : inits) {
                if (init->parameters.size() != 1) continue;
                if (checkLabels("@pure") && !hasLabel(init, "@pure"))
                    LogError("Pure function cannot call impure constructor: " + name, node.shared_from_this());
                analysis.call(node, init.get(), node.arguments, 1);
                node.init = init->name;
                return;
            }
        }
        LogError(node.callee + ": no default value for " + name, node.shared_from_this());
    };
    if (node.makeElementType) {
        if (node.arguments.empty() || node.arguments.size() > 2)
            LogError("make<T> expects length and optional capacity", node.shared_from_this());
        auto array = std::make_shared<GenericTypeNode>("array");
        array->typeParameters.push_back(node.makeElementType);
        array->accept(*this);
        checkDefault(node.makeElementType);
        for (auto& arg : node.arguments) {
            arg->accept(*this);
            checkSize(arg);
        }
        node.inferredType = array;
        return;
    }
    if (genericStructs.count(node.callee))
        LogError("Struct " + node.callee + " needs its type arguments from the target: write " + node.callee + "<...> x = " + node.callee + "()", node.shared_from_this());
    // Внутри namespace m короткий вызов g() это m.g(). Соседняя функция важнее глобальной с тем же именем,
    // иначе sort пользователя подменил бы sort внутри arrays. Важнее только локальная функция и переменная func
    if (const std::string& ns = contexts.back().currentNamespace; !ns.empty()
        && !findLocalFunction(contexts.back(), node.callee) && !contexts.back().variables.count(node.callee)
        && !contexts.back().structsFullName.count(node.callee)
        && (declaredFunctions.count(ns + "." + node.callee) || overloads.count(ns + "." + node.callee) || registry.findStruct(ns + "." + node.callee)))
        node.callee = ns + "." + node.callee;

    // Делаем список типов аргументов
    std::vector<std::shared_ptr<TypeNode>> argTypes;
    for (size_t i = 0; i < node.arguments.size(); ++i) {
        // Check a literal lambda in its expected purity context.
        auto candidate = declaredFunctions.find(node.callee);
        auto expected = candidate == declaredFunctions.end() ? nullptr :
            std::dynamic_pointer_cast<FunctionNode>(candidate->second);
        bool pureLambda = expected && i < expected->parameters.size() &&
            std::dynamic_pointer_cast<LambdaNode>(node.arguments[i]) &&
            (hasLabel(expected,"@pure") || expected->pureCallbacks.contains(expected->parameters[i].second));
        if (pureLambda) contexts.back().labels.push_back("@pure");
        node.arguments[i]->accept(*this);
        if (pureLambda) contexts.back().labels.pop_back();

        if (node.arguments[i]->implicitCastTo)
            argTypes.push_back(node.arguments[i]->implicitCastTo);
        else
            argTypes.push_back(node.arguments[i]->inferredType);
    }

    // Перегруженная f: выбираем по типам аргументов. Переменная func с тем же именем важнее
    if (auto group = overloads.find(node.callee); group != overloads.end() && !contexts.back().variables.count(node.callee))
        node.callee = resolveOverload(group->first, group->second, node, argTypes);
    if (!node.calleeValue && !contexts.back().variables.count(node.callee)) checkNotPrivate(node.callee, node.shared_from_this());

    // table["k"](3): func из выражения
    if (node.calleeValue) {
        if (checkLabels("@pure"))
            LogError("Pure function cannot call a func taken from a collection or a field: it may have side effects", node.shared_from_this());
        node.calleeValue->accept(*this);
        analysis.indirect(node, node.calleeValue);
        auto type = std::dynamic_pointer_cast<GenericTypeNode>(node.calleeValue->inferredType);
        if (!type || type->baseName != "func")
            LogError("Only a func value can be called with (), got " + (node.calleeValue->inferredType ? node.calleeValue->inferredType->toString() : "unknown"), node.shared_from_this());
        std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> parameters;
        for (size_t i = 0; i + 1 < type->typeParameters.size(); i++) parameters.push_back({type->typeParameters[i], ""});
        if (node.arguments.size() != parameters.size())
            LogError("The func value expects " + std::to_string(parameters.size()) + " arguments, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        checkCallArguments(node.arguments, parameters, 0, "The func value");
        checkConstArguments(node.arguments, "a func value");
        node.functionValueType = type;
        node.inferredType = type->typeParameters.back();
        return;
    }

    // keep(x), где keep это параметр типа func. Переменная важнее функции с таким же именем
    if (auto variable = contexts.back().variables.find(node.callee); variable != contexts.back().variables.end()) {
        auto declared = std::dynamic_pointer_cast<VariableAssignNode>(variable->second);
        auto type = declared ? std::dynamic_pointer_cast<GenericTypeNode>(declared->type) : nullptr;
        if (!type || type->baseName != "func") {
            LogError("'" + node.callee + "' is a variable, not a function", node.shared_from_this());
        }

        std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> parameters;
        for (size_t i = 0; i + 1 < type->typeParameters.size(); i++) parameters.push_back({type->typeParameters[i], ""});
        if (node.arguments.size() != parameters.size()) {
            LogError("Function " + node.callee + " expects " + std::to_string(parameters.size()) + " arguments, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        checkCallArguments(node.arguments, parameters, 0, "Function " + node.callee);
        checkConstArguments(node.arguments, "the func value " + node.callee);
        analysis.indirect(node);
        node.functionValueType = type;
        node.inferredType = type->typeParameters.back();
        return;
    }

    // Имя в коде превращаем во внутреннее имя функции: локальные, свои и импортированные функции, алиасы
    auto scope = moduleScopes.find(moduleNameOf(currentModuleName));
    if (auto local = findLocalFunction(contexts.back(), node.callee)) {
        node.callee = local->name;
    } else if (scope != moduleScopes.end()) {
        auto visible = scope->second.find(node.callee);
        if (visible != scope->second.end()) {
            node.callee = visible->second->name;
            // Область модуля хранит одну перегрузку на имя: lib::show(i32). Выбираем из всей группы lib::show
            if (auto group = overloads.find(node.callee.substr(0, node.callee.find('('))); group != overloads.end())
                node.callee = resolveOverload(group->first, group->second, node, argTypes);
        }
    }

    if (auto local = contexts.back().structsFullName.find(node.callee); local != contexts.back().structsFullName.end())
        node.callee = local->second;

    // copy(x): поверхностная копия объекта. Функция с таким же именем важнее
    if (node.callee == "copy"
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        if (node.arguments.size() != 1) {
            LogError("copy expects 1 argument, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        if (!argTypes[0]) {
            LogError("copy cannot take a collection literal, assign it to a variable first", node.arguments[0]);
        }
        const std::string copiedType = argTypes[0]->toString();
        if (!copiedType.starts_with("array<") && !copiedType.starts_with("map<") && !registry.findStruct(copiedType)) {
            LogError("copy expects an array, map or struct, got " + copiedType, node.arguments[0]);
        }
        node.inferredType = argTypes[0];
        return;
    }

    // spawn(f): f без параметров выполняется в новом потоке, wait(t) ждёт её и отдаёт result<T>. Функция с таким же именем важнее
    if ((node.callee == "spawn" || node.callee == "wait")
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        if (node.arguments.size() != 1) {
            LogError(node.callee + " expects 1 argument, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        auto given = std::dynamic_pointer_cast<GenericTypeNode>(argTypes[0]);
        const std::string expected = node.callee == "spawn" ? "func" : "task";
        if (!given || given->baseName != expected || given->typeParameters.size() != 1) {
            LogError(node.callee == "spawn"
                ? "spawn expects a function without parameters, for example spawn([i32]() -> work(10)), got " + (argTypes[0] ? argTypes[0]->toString() : std::string("a literal"))
                : "wait expects a task, got " + (argTypes[0] ? argTypes[0]->toString() : std::string("a literal")), node.arguments[0]);
        }
        analysis.add(node, node.callee == "spawn" ? "thread.spawn" : "sync");
        if (node.callee == "spawn") analysis.indirect(node, node.arguments[0]);
        auto type = std::make_shared<GenericTypeNode>(node.callee == "spawn" ? "task" : "result");
        type->typeParameters = {given->typeParameters[0]};
        node.inferredType = type;
        return;
    }

    // chan(n): тип ему задаёт место, куда его кладут, как ok() и err(). send, recv и close работают с chan<T>
    if ((node.callee == "chan" || node.callee == "send" || node.callee == "recv" || node.callee == "close")
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        analysis.add(node, "sync");
        const size_t expected = node.callee == "send" ? 2 : 1;
        if (node.arguments.size() != expected) {
            LogError(node.callee + " expects " + std::to_string(expected) + " argument" + (expected == 1 ? "" : "s") + ", got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        if (node.callee == "chan") {
            checkConversion(node.arguments[0], "i32", "chan: capacity: ");
            node.inferredType = std::make_shared<SimpleTypeNode>("chan literal");
            return;
        }
        auto channel = std::dynamic_pointer_cast<GenericTypeNode>(argTypes[0]);
        if (!channel || channel->baseName != "chan" || channel->typeParameters.size() != 1) {
            LogError(node.callee + " expects a channel, got " + (argTypes[0] ? argTypes[0]->toString() : std::string("a literal")), node.arguments[0]);
        }
        if (node.callee == "send") checkConversion(node.arguments[1], channel->typeParameters[0]->toString(), "send: ");
        node.inferredType = node.callee == "recv" ? channel->typeParameters[0] : std::make_shared<SimpleTypeNode>("void");
        return;
    }

    // len(a): длина массива. Функция с таким же именем важнее
    if (node.callee == "len"
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        if (node.arguments.size() != 1) {
            LogError("len expects 1 argument, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        if (!argTypes[0]) {
            LogError("len cannot take a collection literal, assign it to a variable first", node.arguments[0]);
        }
        if (!argTypes[0]->toString().starts_with("array<") && !argTypes[0]->toString().starts_with("map<") && argTypes[0]->toString() != "string") {
            LogError("len expects an array, map or string, got " + argTypes[0]->toString(), node.arguments[0]);
        }
        node.inferredType = registry.findType("i32");
        return;
    }

    if(node.callee == "typeof")
    {
        // просто меняем call node на cstr() и пишем в аргумент тип
        node.callee = "cstr";
        if (node.arguments.empty()) {
            LogError("type() expects one argument", node.shared_from_this());
        }

        if(node.arguments.size() > 1)
            LogError("type() expects at most one argument", node.shared_from_this());

        // если он решил проверить array или map(не переменную а чисто её инициализировать внутри вызова) то их надо завалидейтить
        if (auto block = std::dynamic_pointer_cast<BlockNode>(node.arguments[0])) {
            argTypes[0] = literalCollectionType(block, *this); // GenericTypeNode("array", {elementType})
        }

        node.arguments.pop_back();
        node.arguments.push_back(std::make_shared<StringNode>(argTypes[0] ? argTypes[0]->toString() : "unknown"));
        argTypes[0] = registry.findType("string");
    }

    // cstr(x): значение в строку, тем же способом, что и в склейке "x=" + n. Функция с таким же именем важнее
    if (node.callee == "cstr"
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        if (node.arguments.size() != 1) {
            LogError("cstr expects 1 argument, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        const std::string argumentType = argTypes[0] ? argTypes[0]->toString() : "a literal";
        if (argumentType == "string") {
            node.inferredType = registry.findType("string");
            return;
        }
        auto isCharArrayLiteral = [&]() -> bool {
            auto blockNode = std::dynamic_pointer_cast<BlockNode>(node.arguments[0]);
            if (!blockNode || blockNode->statements.empty()) return false;
            auto firstStatement = std::dynamic_pointer_cast<NumberNode>(blockNode->statements[0]);
            return firstStatement && firstStatement->isCharLiteral;
        }();

        // enum печатается своим числом
        if (getTypeRank(argumentType) == 0 && argumentType != "char" && !isCharArrayLiteral && argumentType != "array<char>" && !enumTypeNames().count(argumentType)) {
            LogError("cstr expects a number, char or string, got " + argumentType, node.arguments[0]);
        }
        if (std::dynamic_pointer_cast<BinaryOpNode>(node.arguments[0]) || std::dynamic_pointer_cast<UnaryOpNode>(node.arguments[0])) {
            castNumbersInBinaryTree(node.arguments[0], "auto");
        }
        auto converted = std::dynamic_pointer_cast<CallNode>(toStringHandler(node.arguments[0], *this));
        node.callee = converted->callee;
        node.arguments = converted->arguments;
        visit(node);
        return;
    }

    // ok(x) и err(...): их тип станет известен там, куда их положат
    if ((node.callee == "ok" || node.callee == "err")
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        node.inferredType = std::make_shared<SimpleTypeNode>("result literal");
        return;
    }

    // Встроенные операции над массивом. Пользовательская функция важнее.
    if ((node.callee == "push" || node.callee == "pop" || node.callee == "capacity"
         || node.callee == "reserve" || node.callee == "resize" || node.callee == "copyInto")
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        const size_t expected = (node.callee == "pop" || node.callee == "capacity") ? 1 : 2;
        if (node.callee == "copyInto") {
            if (node.arguments.size() != 3 && node.arguments.size() != 5)
                LogError("copyInto expects 3 or 5 arguments", node.shared_from_this());
        } else if (node.arguments.size() != expected) {
            LogError(node.callee + " expects " + std::to_string(expected) + " argument" + (expected == 1 ? "" : "s") + ", got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        auto array = std::dynamic_pointer_cast<GenericTypeNode>(argTypes[0]);
        if (!array || array->baseName != "array") {
            LogError(node.callee + " expects an array, got " + (argTypes[0] ? argTypes[0]->toString() : std::string("a literal")), node.arguments[0]);
        }

        if (node.callee == "capacity") {
            node.inferredType = registry.findType("i32");
            return;
        }
        // Для вложенного массива проверяем и владельца (например, resize(obj.items, n)).
        trackMutation(node, node.arguments[0]);
        auto owner = node.arguments[0];
        if (auto access = std::dynamic_pointer_cast<AccessExpression>(owner)) owner = access->expression;
        if (auto baseId = std::dynamic_pointer_cast<IdentifierNode>(owner)) {
            auto it = contexts.back().variables.find(baseId->name);
            auto var = it != contexts.back().variables.end() ? std::dynamic_pointer_cast<VariableAssignNode>(it->second) : nullptr;
            if (var && var->isConst)
                LogError("Cannot modify member of constant variable: " + baseId->name, node.shared_from_this());
            if (var && !var->expression && checkLabels("@pure"))
                LogError("Pure function cannot modify object passed to it: " + baseId->name, node.shared_from_this());
        }

        if (node.callee == "copyInto") {
            // Байты строки можно скопировать в array<char>
            const bool text = argTypes[2] && argTypes[2]->toString() == "string" && array->toString() == "array<char>";
            if (!text && (!argTypes[2] || argTypes[2]->toString() != array->toString()))
                LogError("copyInto expects a source of type " + array->toString(), node.arguments[2]);
            checkPureAlias(node.arguments[0]);
            checkPureAlias(node.arguments[2], true);
            checkConstAlias(node.arguments[2], true);
            analysis.tableWrite(node.arguments[0], nullptr);
            checkSize(node.arguments[1]);
            if (node.arguments.size() == 5) {
                checkSize(node.arguments[3]);
                checkSize(node.arguments[4]);
            }
            node.inferredType = std::make_shared<SimpleTypeNode>("void");
            return;
        }
        if (node.callee == "reserve" || node.callee == "resize") {
            checkPureAlias(node.arguments[0]);
            checkSize(node.arguments[1]);
            if (node.callee == "resize") checkDefault(array->typeParameters[0]);
            node.inferredType = std::make_shared<SimpleTypeNode>("void");
            return;
        }
        if (node.callee == "push") {
            std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> parameters = {{argTypes[0], "array"}, {array->typeParameters[0], "value"}};
            checkCallArguments(node.arguments, parameters, 0, "push");
            checkPureAlias(node.arguments[1]);
            checkConstAlias(node.arguments[1]);
            analysis.tableWrite(node.arguments[0], node.arguments[1]);
            node.inferredType = std::make_shared<SimpleTypeNode>("void");
        } else {
            node.inferredType = array->typeParameters[0];
        }
        return;
    }

    // has(m, k) и del(m, k). Функция с таким же именем важнее
    if ((node.callee == "has" || node.callee == "del")
        && contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()) {
        if (node.arguments.size() != 2) {
            LogError(node.callee + " expects 2 arguments, got " + std::to_string(node.arguments.size()), node.shared_from_this());
        }
        auto map = std::dynamic_pointer_cast<GenericTypeNode>(argTypes[0]);
        if (!map || map->baseName != "map") {
            LogError(node.callee + " expects a map, got " + (argTypes[0] ? argTypes[0]->toString() : std::string("a literal")), node.arguments[0]);
        }
        checkConversion(node.arguments[1], map->typeParameters[0]->toString(), node.callee + ", key: ");

        if (node.callee == "del") {
            trackMutation(node, node.arguments[0]);
            // Те же правила, что у записи m[k] = v
            auto owner = node.arguments[0];
            if (auto access = std::dynamic_pointer_cast<AccessExpression>(owner)) owner = access->expression;
            if (auto baseId = std::dynamic_pointer_cast<IdentifierNode>(owner)) {
                auto it = contexts.back().variables.find(baseId->name);
                auto var = it != contexts.back().variables.end() ? std::dynamic_pointer_cast<VariableAssignNode>(it->second) : nullptr;
                if (var && var->isConst)
                    LogError("Cannot modify member of constant variable: " + baseId->name, node.shared_from_this());
                if (var && !var->expression && checkLabels("@pure"))
                    LogError("Pure function cannot modify object passed to it: " + baseId->name, node.shared_from_this());
            }
            node.inferredType = std::make_shared<SimpleTypeNode>("void");
        } else {
            node.inferredType = registry.findType("i1");
        }
        return;
    }

    // Создание структуры: P(). Функция с таким же именем важнее
    // x() внутри namespace Xyi создаёт Xyi.x
    if (contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end() && !registry.findFunction(node.callee))
        node.callee = structFullName(node.callee, node.shared_from_this());
    if (contexts.back().functions.find(node.callee) == contexts.back().functions.end()
        && declaredFunctions.find(node.callee) == declaredFunctions.end()
        && registry.findStruct(node.callee)) {
        // P(args) это P() и затем init(args). P() вызывает init, только если есть init без параметров
        analysis.call(node, &analysis.initializer(*registry.findStruct(node.callee)), {});
        auto inits = findMethods(registry.findStruct(node.callee), "init");
        for (const auto& init : inits)
            if (init->returnType->toString() != "void")
                LogError("init of struct " + node.callee + " must return void", init);
        std::shared_ptr<FunctionNode> init;
        if (inits.empty() && !node.arguments.empty())
            LogError("Struct " + node.callee + " has no init method, so it cannot take arguments", node.shared_from_this());
        else if (inits.size() == 1 && (!node.arguments.empty() || inits[0]->parameters.size() == 1))
            init = inits[0];
        else if (inits.size() > 1 && node.arguments.empty()) {
            for (const auto& candidate : inits) if (candidate->parameters.size() == 1) init = candidate;
        }
        else if (inits.size() > 1) {
            const std::string chosen = resolveOverload(node.callee + ".init", inits, node, argTypes, 1);
            for (const auto& candidate : inits) if (candidate->name == chosen) init = candidate;
        }
        if (init) {
            if (node.arguments.size() + 1 != init->parameters.size())
                LogError("Constructor " + node.callee + " expects " + std::to_string(init->parameters.size() - 1) + " arguments, got " + std::to_string(node.arguments.size()), node.shared_from_this());
            checkCallArguments(node.arguments, init->parameters, 1, "Constructor " + node.callee);
            checkConstArguments(node.arguments, "the constructor " + node.callee, true);
            analysis.call(node, init.get(), node.arguments, 1);
            node.init = init->name;
        }
        node.inferredType = std::make_shared<SimpleTypeNode>(node.callee);
        return;
    }

    // Вызов шаблона становится вызовом его копии для этих типов
    if (auto declared = declaredFunctions.find(node.callee); declared != declaredFunctions.end()) {
        if (auto generic = std::dynamic_pointer_cast<FunctionNode>(declared->second); generic && !generic->typeParameters.empty())
            node.callee = instantiateGeneric(generic, node, argTypes);
    }

    // Проверяем, существует ли функция в реестре
    if (contexts.back().functions.find(node.callee) == contexts.back().functions.end()) {
        auto declared = declaredFunctions.find(node.callee);

        // Функция объявлена в модуле, в том числе ниже этого вызова
        if (declared != declaredFunctions.end())
            contexts.back().functions[node.callee] = declared->second;

        // Точное совпадение типов аргументов
        // У литерала коллекции типа нет, по типам аргументов такую функцию не найти
        else if (std::find(argTypes.begin(), argTypes.end(), nullptr) == argTypes.end()
                 && registry.findFunction(node.callee, argTypes) != nullptr)
            contexts.back().functions[node.callee] = registry.findFunction(node.callee, argTypes);

        // Поиск функции с совпадением по имени
        else if (registry.findFunction(node.callee) != nullptr) 
            contexts.back().functions[node.callee] = registry.findFunction(node.callee);

        // Функция нихуя не найдена
        else
            LogError("Function not found: " + node.callee, node.shared_from_this(), hintFunction(node.callee));
    }

    // Проверяем типы аргументов
    std::shared_ptr<FunctionNode> func = std::dynamic_pointer_cast<FunctionNode>(contexts.back().functions[node.callee]);

    if (!func->foreignLibrary.empty() && func->pluginPath.empty() && !contexts.back().unsafeDepth)
        LogError("External call requires unsafe: " + node.callee, node.shared_from_this());
    // ns.f, вызванная выше своего определения: короткие имена структур в её сигнатуре ещё не переписаны,
    // и result<Value> не совпал бы с result<json.Value>
    if (func->name.find('.') != std::string::npos) {
        qualifyStructNames(func->returnType);
        for (const auto& parameter : func->parameters) qualifyStructNames(parameter.first);
    }

    if (checkLabels("@pure") && std::find(func->labels.begin(), func->labels.end(), "@pure") == func->labels.end())
        LogError("Pure function cannot call impure function: " + node.callee, node.shared_from_this());

    // shortcut: передача теста по имени как func<> не ловится, добавить проверку в IdentifierNode, если начнут так делать
    if (std::find(func->labels.begin(), func->labels.end(), "@test") != func->labels.end())
        LogError("Test " + node.callee + " cannot be called, it runs only under ms test", node.shared_from_this());

    // Проверяем количество аргументов
    if (argTypes.size() != func->parameters.size()) {
        LogError("Function " + node.callee + " expects " + std::to_string(func->parameters.size()) + " arguments, got " + std::to_string(argTypes.size()), node.shared_from_this());
    }

    if (!func->body && (func->name == "ms_bytes_append" || func->name == "ms_bytes_resize" ||
        func->name == "ms_bytes_append_uint" || func->name == "ms_bytes_write_uint"))
        trackMutation(node, node.arguments.front());
    const bool pluginChanges = !func->pluginPath.empty() && pluginChangesArguments(*func);
    if (pluginChanges)
        for (size_t i = 0; i < node.arguments.size(); ++i)
            if (func->parameters[i].first->toString().starts_with("array<")) trackMutation(node, node.arguments[i]);
    analysis.call(node, func.get(), node.arguments);
    checkCallArguments(node.arguments, func->parameters, 0, "Function " + node.callee);
    // Встроенные функции рантайма аргументы не меняют, кроме записи в байты. Плагин меняет только массивы
    const bool changes = pluginChanges || !func->body && (func->name == "ms_bytes_append" || func->name == "ms_bytes_resize" ||
        func->name == "ms_bytes_append_uint" || func->name == "ms_bytes_write_uint");
    if (!hasLabel(func, "@pure") && (func->body || changes)) checkConstArguments(node.arguments, node.callee);

    // Чистая функция вызывает то, что ей передали: значит, передать можно только чистую
    if (hasLabel(func, "@pure")) {
        for (const auto& argument : node.arguments) {
            auto reference = std::dynamic_pointer_cast<IdentifierNode>(argument);
            if (reference && reference->referencedFunction && !hasLabel(reference->referencedFunction, "@pure"))
                LogError("Pure function " + node.callee + " can only take @pure functions, " + reference->name + " is not", argument);
        }
    }

    node.inferredType = func->returnType; // Устанавливаем тип функции
}


void TypeSymbolVisitor::visit(AttemptNode& node) {
    if (contexts.back().currentFunctionName.empty())
        LogError("attempt outside of function", node.shared_from_this());
    const auto assignedBefore = assignedFinals, maybeBefore = maybeAssignedFinals;
    contexts.push_back(contexts.back());
    contexts.back().returnedValue = false;
    if (node.errorBody) ++contexts.back().resultHandlerDepth;
    node.body->accept(*this);
    bool allReturned = contexts.back().returnedValue;
    contexts.pop_back();
    const auto assignedBody = assignedFinals, maybeBody = maybeAssignedFinals;
    auto definite = assignedBody;
    auto possible = maybeBody;
    auto beforeCleanup = maybeBody;
    bool hasContinuation = !allReturned;
    auto handler = [&](const std::shared_ptr<BlockNode>& body, const std::string& name, std::shared_ptr<TypeNode> type) {
        if (!body) return;
        assignedFinals = assignedBefore;
        // Failure may occur after any assignment in the body.
        maybeAssignedFinals = maybeBody;
        contexts.push_back(contexts.back());
        contexts.back().returnedValue = false;
        auto binding = std::make_shared<VariableAssignNode>(name, true, type, nullptr);
        binding->inferredType = type;
        contexts.back().variables[name] = binding;
        body->accept(*this);
        const bool returned = contexts.back().returnedValue;
        beforeCleanup.insert(maybeAssignedFinals.begin(), maybeAssignedFinals.end());
        allReturned = allReturned && returned;
        if (!returned) {
            if (!hasContinuation) definite = assignedFinals;
            else for (auto it = definite.begin(); it != definite.end();) {
                if (!assignedFinals.count(*it)) it = definite.erase(it); else ++it;
            }
            possible.insert(maybeAssignedFinals.begin(), maybeAssignedFinals.end());
            hasContinuation = true;
        }
        contexts.pop_back();
    };
    auto errorType = std::make_shared<GenericTypeNode>("result");
    errorType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("void"));
    handler(node.errorBody, node.errorName, errorType);
    handler(node.panicBody, node.panicName, registry.findType("panic_info"));
    if (node.finallyBody) {
        // A panic can leave the body or either handler before any assignment.
        assignedFinals = assignedBefore;
        maybeAssignedFinals = beforeCleanup;
        contexts.push_back(contexts.back());
        contexts.back().returnedValue = false;
        node.finallyBody->accept(*this);
        allReturned = allReturned || contexts.back().returnedValue;
        contexts.pop_back();
        definite.insert(assignedFinals.begin(), assignedFinals.end());
        for (const auto& name : maybeAssignedFinals)
            if (!beforeCleanup.count(name)) possible.insert(name);
    }
    assignedFinals = definite;
    maybeAssignedFinals = possible;
    if (allReturned) contexts.back().returnedValue = true;
}

void TypeSymbolVisitor::checkPureFuncSource(const std::shared_ptr<ASTNode>& expr, const std::string& name) {
    if (!checkLabels("@pure") || std::dynamic_pointer_cast<LambdaNode>(expr)) return;
    if (auto ident = std::dynamic_pointer_cast<IdentifierNode>(expr)) {
        if (contexts.back().variables.count(ident->name)) return; // func-параметр или такая же локальная func
        auto function = std::dynamic_pointer_cast<FunctionNode>(registry.findFunction(ident->name));
        if (!function) if (auto declared = declaredFunctions.find(ident->name); declared != declaredFunctions.end())
            function = std::dynamic_pointer_cast<FunctionNode>(declared->second);
        if (function && std::find(function->labels.begin(), function->labels.end(), "@pure") == function->labels.end())
            LogError("Pure function cannot keep impure function " + ident->name + " in " + name, expr);
        return;
    }
    LogError("Pure function can keep only a lambda, a func parameter or a @pure function in " + name
        + ", not a func from a collection or a field: it may have side effects", expr);
}
