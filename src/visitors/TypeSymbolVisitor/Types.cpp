#include "../headers/TypeSymbolVisitor.h"

const std::string* TypeSymbolVisitor::findStructFullName(const std::string& name) const
{
    for (auto it = contexts.rbegin(); it != contexts.rend(); ++it)
        if (auto f = it->structsFullName.find(name); f != it->structsFullName.end()) return &f->second;
    return nullptr;
}

// Value -> json.Value во всём типе, включая result<Value> и array<Value>. Неизвестные имена не трогает
void TypeSymbolVisitor::qualifyStructNames(const std::shared_ptr<TypeNode>& type) const
{
    if (auto simple = std::dynamic_pointer_cast<SimpleTypeNode>(type)) {
        if (auto full = findStructFullName(simple->name)) simple->name = *full;
    } else if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type)) {
        for (const auto& parameter : generic->typeParameters) qualifyStructNames(parameter);
    }
}

void TypeSymbolVisitor::resolveNamespaceVariable(std::string& name) const
{
    const auto& context = contexts.back();
    if (context.currentNamespace.empty() || context.variables.count(name)) return;
    if (const std::string full = context.currentNamespace + "." + name; context.variables.count(full)) name = full;
}

void TypeSymbolVisitor::visit(SimpleTypeNode &node)
{
    if (node.name == "ptr") LogError("ptr requires a type argument", node.shared_from_this());
    if (node.name.find('<') != std::string::npos) instantiateStruct(node.name);
    // Kind внутри [namespace]json это enum json.Kind, даже если есть глобальный Kind: ближний важнее
    for (auto it = contexts.rbegin(); it != contexts.rend(); ++it)
        if (!it->currentNamespace.empty()) {
            if (const std::string full = it->currentNamespace + "." + node.name; enumTypeNames().count(full))
                node.name = full;
            break;
        }
    // Проверяем, существует ли тип в реестре
    auto type = registry.findType(node.name);
    auto fullName = findStructFullName(node.name);
    
    if (!type && !registry.findStruct(node.name) && !registry.findNamespace(node.name) && !fullName) {
        LogError("Unknown type: " + node.name, nullptr, hintType(node.name));
    }

    if (!type && fullName) {
        node.name = *fullName;
    }
    if (!type && registry.findNamespace(node.name))
        node.name = contexts.back().scopePath + "." + node.name;
    // Структуры в реестре типов нет, тип такого узла это он сам
    node.inferredType = type ? type : std::make_shared<SimpleTypeNode>(node.name);
}

void TypeSymbolVisitor::visit(GenericTypeNode &node)
{
    if (node.baseName == "ptr" && node.typeParameters.size() != 1)
        LogError("ptr requires exactly one type argument", node.shared_from_this());
    // Проверяем, существует ли базовый тип в реестре
    auto baseType = registry.findType(node.baseName);
    if (!baseType) {
        LogError("Unknown base type: " + node.baseName);
    }
    
    // Проверяем, что все параметры типа также известны. У func последний это результат, он может быть void
    for (size_t i = 0; i < node.typeParameters.size(); i++) {
        // void можно только там, где значения может не быть: результат func и result<void>
        const bool voidAllowed = node.baseName == "ptr" || (node.baseName == "func" && i + 1 == node.typeParameters.size()) || node.baseName == "result" || node.baseName == "task";
        if (voidAllowed && node.typeParameters[i]->toString() == "void") continue;
        node.typeParameters[i]->accept(*this);
    }
    
    // Ключ map сравнивается на равенство: у float мешает точность, а у объектов равенства нет
    if (node.baseName == "map" && !node.typeParameters.empty()) {
        const std::string keyType = node.typeParameters[0]->toString();
        if (keyType != "string" && keyType != "char" && (getTypeRank(keyType) == 0 || isFloatType(keyType)))
            LogError("Map key must be an integer, char or string, got " + keyType);
    }

    node.inferredType = baseType;
}

void TypeSymbolVisitor::checkFinalAssigned(const std::shared_ptr<ASTNode>& variable, const std::string& name, const std::shared_ptr<ASTNode>& usage)
{
    auto final = std::dynamic_pointer_cast<VariableAssignNode>(variable);
    if (final && final->isDeferred && assignedFinals.count(variable.get()) == 0)
        LogError("Final variable '" + name + "' is used before it is assigned", usage);
}

std::string moduleNameOf(const std::string& path);

// Тип функции как значения: func<параметры..., результат>
std::shared_ptr<TypeNode> functionTypeOf(const FunctionNode& function) {
    auto type = std::make_shared<GenericTypeNode>("func");
    for (const auto& parameter : function.parameters) type->typeParameters.push_back(parameter.first);
    type->typeParameters.push_back(function.returnType ? function.returnType : std::make_shared<SimpleTypeNode>("void"));
    return type;
}

void TypeSymbolVisitor::visit(IdentifierNode& node)
{
    resolveNamespaceVariable(node.name);
    // Проверяем, существует ли переменная в реестре
    auto it = contexts.back().variables.find(node.name);
    // Color.Blue в значении поля структуры: у структуры свой контекст без глобальных, а переменные namespace глобальные
    if (it == contexts.back().variables.end() && node.name.find('.') != std::string::npos)
        if (auto global = contexts[0].variables.find(node.name); global != contexts[0].variables.end())
            it = contexts.back().variables.emplace(node.name, global->second).first;
    if (it == contexts.back().variables.end()) {
        if (overloads.count(node.name))
            LogError("Function " + node.name + " is overloaded and cannot be passed by name, wrap the one you need in a lambda", node.shared_from_this());
        // Не переменная, а имя функции: её передают как значение
        std::shared_ptr<FunctionNode> function;
        std::string internalName = node.name;
        auto scope = moduleScopes.find(moduleNameOf(currentModuleName));
        if (scope != moduleScopes.end()) {
            auto visible = scope->second.find(node.name);
            if (visible != scope->second.end()) internalName = visible->second->name;
        }
        if (overloads.count(internalName.substr(0, internalName.find('('))))
            LogError("Function " + node.name + " is overloaded and cannot be passed by name, wrap the one you need in a lambda", node.shared_from_this());
        if (auto local = findLocalFunction(contexts.back(), node.name)) {
            function = local;
            internalName = local->name;
        }
        else if (auto declared = declaredFunctions.find(internalName); declared != declaredFunctions.end())
            function = std::dynamic_pointer_cast<FunctionNode>(declared->second);
        else if (auto builtin = registry.findFunction(node.name))
            function = std::dynamic_pointer_cast<FunctionNode>(builtin);

        if (!function) {
            LogError("Variable not found: " + node.name, node.shared_from_this(), hintVariable(node.name));
        }
        if (!function->typeParameters.empty()) {
            LogError("Generic function " + node.name + " cannot be passed as a value yet", node.shared_from_this());
        }

        if (!function->foreignLibrary.empty()) LogError("External functions must be called inside unsafe", node.shared_from_this());
        node.name = internalName;
        node.referencedFunction = function;
        node.inferredType = functionTypeOf(*function);
        return;
    }

    std::shared_ptr<ASTNode> varAssign = contexts.back().variables[node.name];
    if (auto var = std::dynamic_pointer_cast<VariableAssignNode>(varAssign);
        var && !var->isConst && contexts.front().variables.contains(node.name)
        && contexts.front().variables.at(node.name) == var) analysis.add(node, "state.read");
    checkFinalAssigned(varAssign, node.name, node.shared_from_this());
    auto result = checkForIdentifier(varAssign);
    analysis.tableRef(node, varAssign, result);

    if(varAssign->implicitCastTo)
    {
        node.inferredType = varAssign->implicitCastTo;
    }
    node.inferredType = result;
    checkCharCast(node);
}

// char не число: неявно не приводится, а явно только в целое и из целого
void TypeSymbolVisitor::checkCharCast(ASTNode& node)
{
    if (!node.inferredType || !node.implicitCastTo) return;
    const std::string from = node.inferredType->toString(), to = node.implicitCastTo->toString();
    if (from == to) return;

    const bool integerFrom = getTypeRank(from) > 0 && !isFloatType(from);
    const bool integerTo = getTypeRank(to) > 0 && !isFloatType(to);
    if ((to == "char" && !integerFrom) || (from == "char" && !integerTo))
        LogError("Cannot cast " + from + " to " + to, node.shared_from_this());
    // enum хранится как i32: явный каст только в целое и из целого
    if ((enumTypeNames().count(to) && !integerFrom) || (enumTypeNames().count(from) && !integerTo))
        LogError("Cannot cast " + from + " to " + to, node.shared_from_this());
}

void TypeSymbolVisitor::visit(NumberNode& node)
{
    node.inferredType = registry.findType(node.type->toString()); // Тут пока что i32 потом разделим на i8, i32, i64
    checkCharCast(node);
}

void TypeSymbolVisitor::visit(FloatNumberNode& node)
{
    node.inferredType = registry.findType("f64"); // Без указания типа самый точный, x ^= 0.1 это f64
    checkCharCast(node);
}

void TypeSymbolVisitor::visit(StringNode& node)
{
    if (node.value.find('\0') != std::string::npos)
        LogError("Strings cannot contain a NUL byte", node.shared_from_this());
    node.inferredType = registry.findType("string");
}

void TypeSymbolVisitor::visit(NullNode& node)
{
    node.inferredType = registry.findType("null");
}

void TypeSymbolVisitor::visit(NoneNode& node)
{
    node.inferredType = registry.findType("none");
}

void TypeSymbolVisitor::visit(KeyValueNode& node) {
    auto typeOf = [this](std::shared_ptr<ASTNode>& value)
        -> std::shared_ptr<TypeNode>
    {
        if (auto block = std::dynamic_pointer_cast<BlockNode>(value)) {
            block->inferredType = infer_collection_type_revised(block);
            return block->inferredType;
        }

        value->accept(*this);
        return checkForIdentifier(value);
    };

    auto keyType = typeOf(node.key);
    auto valueType = typeOf(node.value);
}

void TypeSymbolVisitor::visit(ModuleMark &node)
{
    this->currentModuleName = node.moduleName;
}