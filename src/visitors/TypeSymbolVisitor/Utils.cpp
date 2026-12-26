#include "../headers/TomlType.h"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include "../headers/TypeSymbolVisitor.h"
#include "../../includes/ASTDebugger.hpp"
void TypeSymbolVisitor::LogError(const std::string &message, std::shared_ptr<ASTNode> node, const std::string& hint)
{
    if (!node) node = currentStatement;
    const std::string shown = hint.empty() ? autoHint(shownName(message)) : hint;
    if (node) ErrorEngine::getInstance().reportWithHint(node->line, node->column, currentModuleName, message, shown);
    Diagnostic diagnostic;
    diagnostic.message = message;
    diagnostic.hint = shown;
    ErrorEngine::getInstance().fail(diagnostic);
}

// Расстояние между именами: замена, вставка, удаление буквы или перестановка двух соседних (cuont -> count) стоят 1
static size_t editDistance(const std::string& a, const std::string& b) {
    std::vector<std::vector<size_t>> d(a.size() + 1, std::vector<size_t>(b.size() + 1));
    for (size_t i = 0; i <= a.size(); ++i) d[i][0] = i;
    for (size_t j = 0; j <= b.size(); ++j) d[0][j] = j;
    auto same = [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); };
    for (size_t i = 1; i <= a.size(); ++i)
        for (size_t j = 1; j <= b.size(); ++j) {
            d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (same(a[i - 1], b[j - 1]) ? 0 : 1)});
            if (i > 1 && j > 1 && same(a[i - 1], b[j - 2]) && same(a[i - 2], b[j - 1]))
                d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
        }
    return d[a.size()][b.size()];
}

// Самое похожее имя: опечатка не больше чем в трети букв
static std::string closestName(const std::string& name, const std::vector<std::string>& candidates) {
    std::string best;
    size_t bestDistance = std::max<size_t>(1, name.size() / 3) + 1;
    for (const auto& candidate : candidates) {
        if (candidate == name || candidate.empty() || candidate.starts_with("__")) continue;
        const size_t distance = editDistance(name, candidate);
        if (distance < bestDistance) { bestDistance = distance; best = candidate; }
    }
    return best;
}

std::string TypeSymbolVisitor::autoHint(const std::string& message) {
    auto after = [&](const std::string& marker) -> std::string {
        const size_t at = message.find(marker);
        return at == std::string::npos ? "" : message.substr(at + marker.size());
    };
    auto isNumber = [this](const std::string& type) { return getTypeRank(type) > 0 || type == "char"; };
    auto isInteger = [](const std::string& type) { return isIntegerTypeName(type); };

    // Type mismatch: expected A, got B
    if (const std::string rest = after("Type mismatch: expected "); !rest.empty() && rest.find(", use explicit cast") == std::string::npos) {
        const size_t comma = rest.find(", got ");
        if (comma != std::string::npos) {
            const std::string expected = rest.substr(0, comma), got = rest.substr(comma + 6);
            if (expected == "string" && (isNumber(got) || got == "i1"))
                return "turn the value into text: cstr(x) or \"\" + x";
            if (isInteger(expected) && (got == "f64" || got == "float"))
                return "convert it with ->: x->" + expected + " drops the fraction";
            if (isNumber(expected) && isNumber(got))
                return "convert it with ->: x->" + expected;
        }
    }
    if (const std::string name = after("Pure function cannot call impure function: "); !name.empty()) {
        if (!declaredFunctions.count(name)) return name + " has side effects; remove @pure from this function";
        return "mark " + name + " with @pure if it has no side effects, or remove @pure from this function";
    }
    if (const std::string name = after("Cannot reassign constant variable: "); !name.empty())
        return name + " is declared const; declare it without const to change it";
    if (const std::string name = after("Variable already defined: "); !name.empty() && name.find(' ') == std::string::npos)
        return "to change it, assign without the type: " + name + " = ...";
    // Function f expects 2 arguments, got 1: показываем параметры f
    if (message.starts_with("Function ") && message.find(" arguments, got ") != std::string::npos) {
        const std::string name = message.substr(9, message.find(" expects ") - 9);
        std::shared_ptr<FunctionNode> function;
        if (auto declared = declaredFunctions.find(name); declared != declaredFunctions.end())
            function = std::dynamic_pointer_cast<FunctionNode>(declared->second);
        if (function) {
            std::string parameters;
            for (const auto& [type, parameter] : function->parameters)
                parameters += (parameters.empty() ? "" : ", ") + (type ? type->toString() : "?") + ": " + parameter;
            return name + " takes (" + parameters + ")";
        }
    }
    if (message.starts_with("Cannot join string with "))
        return "only numbers, chars and strings join with +; give the struct a method that returns a string";
    return "";
}

std::string TypeSymbolVisitor::hintVariable(const std::string& name) {
    // Глобальная есть, но скрыта: @pure и контракты видят только скалярные константы и строки
    if (checkLabels("@pure") && contexts[0].variables.contains(name))
        return "@pure functions and contracts can read only global constants of scalar types and strings";
    std::vector<std::string> names;
    for (const auto& [variable, node] : contexts.back().variables) names.push_back(variable);
    const std::string close = closestName(name, names);
    if (!close.empty()) return "did you mean '" + close + "'?";
    return "declare it before use, for example: i32 " + name + " = 0";
}

// Эти функции понимает сам компилятор, в mono.toml их нет
static const std::set<std::string> compilerFunctions = {
    "echo", "len", "make", "capacity", "reserve", "resize", "copyInto", "push", "pop", "has", "del", "copy", "cstr",
    "range", "spawn", "wait", "send", "recv", "close", "chan", "typeof"
};

bool TypeSymbolVisitor::isRuntimeName(const std::string& name) const {
    static const std::set<std::string> hidden = {
        "ok", "err", "panic", "defined", "scat_n",
        "load", "store", "ptrNull", "ptrAdd", "data", "addr", "callback", "sizeof", "alignof"
    };
    return compilerFunctions.contains(name) || hidden.contains(name) || registry.builtinFunctions.contains(name)
        || name.starts_with("ms_") || name.starts_with("__ms_");
}

std::string TypeSymbolVisitor::hintFunction(const std::string& name) {
    std::vector<std::string> names;
    std::vector<std::string> namespaced; // ns.f: f может лежать в namespace
    auto add = [&](const std::string& full) {
        if (full.find('<') != std::string::npos || full.starts_with("ms_") || full.starts_with("toString_")) return;
        const std::string bare = full.substr(0, full.find('('));
        names.push_back(bare);
        if (bare.find('.') != std::string::npos) namespaced.push_back(bare);
    };
    for (const auto& [function, node] : contexts.back().functions) add(function);
    for (const auto& [function, node] : declaredFunctions) add(function);
    for (const auto& [function, nodes] : registry.builtinFunctions) add(function);
    names.insert(names.end(), compilerFunctions.begin(), compilerFunctions.end());
    for (const auto& full : namespaced)
        if (full.substr(full.rfind('.') + 1) == name) return "it is in a namespace: call it as " + full + "(...)";
    const std::string close = closestName(name, names);
    if (!close.empty()) return "did you mean '" + close + "'?";
    return "";
}

std::string TypeSymbolVisitor::hintType(const std::string& name) {
    std::vector<std::string> names;
    for (const auto& [type, node] : registry.builtinTypes) names.push_back(type);
    for (const auto& [type, node] : registry.userStructs) names.push_back(type);
    for (const char* generic : {"array", "map", "func", "result", "task", "chan"}) names.push_back(generic);
    const std::string close = closestName(name, names);
    return close.empty() ? "" : "did you mean '" + close + "'?";
}

std::string TypeSymbolVisitor::hintField(const std::string& name, const std::shared_ptr<StructNode>& structure) {
    std::vector<std::string> names;
    if (auto body = structure ? std::dynamic_pointer_cast<BlockNode>(structure->body) : nullptr)
        for (const auto& statement : body->statements) {
            if (auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement)) { if (!field->isPrivate) names.push_back(field->name); }
            else if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement); method && !hasLabel(method, "@private")) names.push_back(method->name.substr(0, method->name.find('(')));
        }
    const std::string close = closestName(name, names);
    if (!close.empty()) return "did you mean '" + close + "'?";
    if (names.empty()) return "";
    std::string list;
    for (const auto& field : names) list += (list.empty() ? "" : ", ") + field;
    return "struct " + structure->name + " has: " + list;
}

std::shared_ptr<TypeNode> TypeSymbolVisitor::checkForIdentifier(std::shared_ptr<ASTNode>& node)
{
    if (!node) {
        LogError("Node is null", node);
    }
    
    if (auto idNode = std::dynamic_pointer_cast<IdentifierNode>(node)) {
        auto it = contexts.back().variables.find(idNode->name);
        if (it == contexts.back().variables.end()) 
            LogError("Variable not found: " + idNode->name, node, hintVariable(idNode->name));

        auto varAssign = std::dynamic_pointer_cast<VariableAssignNode>(it->second);
        if (!varAssign) 
            LogError("!!!This doesn't need to happen!!!", node);

        if (varAssign->expression == nullptr) {
            if (!varAssign->inferredType)
                LogError("Variable '" + idNode->name + "' has no inferred type", node);
            return varAssign->inferredType;
        }

        if (!varAssign->expression->inferredType)
            LogError("Expression type is null for variable: " + idNode->name, node);

        return varAssign->expression->inferredType;
    }
    else if (auto varAssignNode = std::dynamic_pointer_cast<VariableAssignNode>(node)) {
        // Тип переменной это то что объявлено, а не тип выражения справа
        if (!varAssignNode->inferredType)
            LogError("Variable '" + varAssignNode->name + "' has no inferred type", node);
        return varAssignNode->inferredType;
    }

    if (!node->inferredType)
        LogError("Node type is null", node);

    return node->inferredType;
}

void TypeSymbolVisitor::debugContexts()
{
    for (const auto& context : contexts) {
        std::cout << "---------------------\n";
        std::cout << "Context: " << context.currentFunctionName << "\n";
        std::cout << "Variables:\n";
        for (const auto& var : context.variables) {
            std::cout << "  " << var.first << ": ";
            if (var.second) {
                auto typePtr = std::dynamic_pointer_cast<VariableAssignNode>(var.second);
                if (typePtr) {
                    std::cout << typePtr->name << " - ";
                    auto inferredType = typePtr->inferredType;
                    if (inferredType) {
                        std::cout << inferredType->toString() << "\n";
                    } else {
                        std::cout << "<null inferred type> ";
                        std::cout << typePtr->type->toString() << "\n";
                    }
                } else {
                    std::cout << "<null variable>\n";
                }
            } else {
                std::cout << "<null node>\n";
            }
        }
        std::cout << "Functions:\n";
        try {
            if (context.functions.empty()) {
                std::cout << "  <no functions>\n";
            } else {
                for (const auto& func : context.functions) {
                    if (func.first.empty()) {
                        std::cout << "  <unnamed function>\n";
                    } else {
                        std::cout << "  " << func.first << "\n";
                    }
                }
            }
        } catch (const std::exception& e) {
            std::cout << "  <error accessing functions: " << e.what() << ">\n";
        } catch (...) {
            std::cout << "  <unknown error accessing functions>\n";
        }
    }

    std::cout << "---------------------\n";
}

bool TypeSymbolVisitor::checkLabels(const std::string &label)
{
    static const std::vector<std::string> skipNames = {"if", "else", "for", "while"};
    for (auto it = contexts.rbegin(); it != contexts.rend(); ++it) {
        const auto& context = *it;
        if (!context.currentFunctionName.empty() &&
            std::find(skipNames.begin(), skipNames.end(), context.currentFunctionName) == skipNames.end())
        {
            return std::find(context.labels.begin(), context.labels.end(), label) != context.labels.end();
        }
    }
    return false;
}

int TypeSymbolVisitor::getTypeRank(const std::string& type) {
    if (type == "i1") return 1;
    // Ранг это ширина: u8 рядом с i8. Знак проверяет isLosslessInt
    if (type == "i8" || type == "u8") return 2;
    if (type == "i16" || type == "u16") return 3;
    if (type == "i32" || type == "u32") return 4;
    if (type == "i64" || type == "u64") return 5;
    if (type == "float") return 6;
    if (type == "f64") return 7;
    return 0;
}

std::string TypeSymbolVisitor::getTypeByRank(int rank) {
    switch (rank) {
        case 1: return "i1";
        case 2: return "i8";
        case 3: return "i16";
        case 4: return "i32";
        case 5: return "i64";
        case 6: return "float";
        case 7: return "f64";
        default: return "";
    }
}

static std::string getOperation(const std::string& op, const std::string& type) {
    if (isFloatType(type)) {
        if (op == "add") return "fadd";
        if (op == "sub") return "fsub";
        if (op == "mul") return "fmul";
        if (op == "sdiv") return "fdiv";
        if (op == "srem") return "frem";
        if (op.rfind("icmp_", 0) == 0) return "fcmp_" + op.substr(5);
    }

    return op;
}

// Рекурсивно выставляет implicitCastTo для всех чисел, если их тип меньше чем targetType
void TypeSymbolVisitor::castAllNumbersToType(const std::shared_ptr<ASTNode>& node, const std::string& targetType) {
    if (!node) return;
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node); unary && isOpaque(*unary)) {
        if (!unary->implicitCastTo && unary->inferredType->toString() != targetType &&
            getTypeRank(unary->inferredType->toString()) > 0)
            unary->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        return;
    }
    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && (bin->op == "|>" || bin->op == "ptrdiff")) {
        if (!bin->implicitCastTo && bin->inferredType && bin->inferredType->toString() != targetType &&
            getTypeRank(bin->inferredType->toString()) > 0)
            bin->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        return;
    }
    if (auto num = std::dynamic_pointer_cast<NumberNode>(node)) {
        if (num->isCharLiteral) return;
        std::string fromType = num->inferredType ? num->inferredType->toString() : (num->type ? num->type->toString() : "");
        if (fromType != targetType) {
            num->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
            //IC(fromType, targetType, num->implicitCastTo->toString());
        }
        return;
    }
    // Литерал 0.1 должен стать точным значением нужного типа, а не float, расширенным потом
    if (auto number = std::dynamic_pointer_cast<FloatNumberNode>(node)) {
        if (isFloatType(targetType)) number->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        return;
    }
    if (auto ident = std::dynamic_pointer_cast<IdentifierNode>(node)) {
        if (ident->inferredType->toString() != targetType)
            if (getTypeRank(ident->inferredType->toString()) > 0)
                ident->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
    }
    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && !bin->overload) { // a + b у структуры это вызов, числа в нём не приводим
        if (bin->op.starts_with("strcmp_")) return; // Строки к числам не приводим
        castAllNumbersToType(bin->left, targetType);
        castAllNumbersToType(bin->right, targetType);
        std::string implicitCast;

        if (bin->left->implicitCastTo) {
            implicitCast = bin->left->implicitCastTo->toString();
        } else if (bin->right->implicitCastTo) {
            implicitCast = bin->right->implicitCastTo->toString();
        } else {
            auto leftType = std::dynamic_pointer_cast<BinaryOpNode>(bin->left);
            implicitCast = leftType ? leftType->inferredType->toString() : bin->left->inferredType->toString();
        }
        if (isFloatType(implicitCast))
        {
            bin->op = getOperation(bin->op, implicitCast);
            bin->inferredType = std::make_shared<SimpleTypeNode>(implicitCast);
        }
        else
        {
            bin->inferredType = std::make_shared<SimpleTypeNode>(implicitCast);
        }
    }   
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) {
        castAllNumbersToType(unary->operand, targetType);
        // A cast on the whole expression must survive operand type inference.
        if (unary->implicitCastTo) return;
        if (unary->operand->implicitCastTo) {
            unary->implicitCastTo = unary->operand->implicitCastTo;
        } else {
            auto leftType = std::dynamic_pointer_cast<BinaryOpNode>(unary->operand);
            unary->implicitCastTo = leftType ? leftType->inferredType : unary->operand->inferredType;
        }
    }
}

// Значение выражения из одних целых литералов: 255 + 1 это 256. Считаем точно, с запасом за пределами i64 и u64.
// low и high накрывают и промежуточные значения: если влезли все, программа при запуске получит то же число.
// Пусто, если это не такое выражение, внутри есть явный каст или при запуске тут будет паника: 1 / 0, 1 shl 70
static std::optional<__int128> literalValue(const std::shared_ptr<ASTNode>& node, __int128& low, __int128& high) {
    static constexpr __int128 huge = static_cast<__int128>(1) << 100; // Дальше точность не нужна: не влезет никуда
    if (!node || node->implicitCastTo) return std::nullopt;
    std::optional<__int128> value;
    if (auto number = std::dynamic_pointer_cast<NumberNode>(node)) {
        if (number->isCharLiteral || number->isBoolLiteral) return std::nullopt;
        value = number->value;
    } else if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) {
        if (unary->op != "neg" && unary->op != "-") return std::nullopt;
        // -128 влезает в i8, хотя 128 без минуса нет
        __int128 ignored = 0;
        const bool number = std::dynamic_pointer_cast<NumberNode>(unary->operand) != nullptr;
        value = literalValue(unary->operand, number ? ignored : low, number ? ignored : high);
        if (value) value = -*value;
    } else if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && !bin->overload) {
        const auto left = literalValue(bin->left, low, high), right = literalValue(bin->right, low, high);
        if (!left || !right) return std::nullopt;
        const __int128 a = *left, b = *right;
        const std::string& op = bin->op;
        __int128 result = 0;
        bool overflow = false;
        if (op == "+" || op == "add") result = a + b;
        else if (op == "-" || op == "sub") result = a - b;
        else if (op == "*" || op == "mul") overflow = __builtin_mul_overflow(a, b, &result);
        else if (op == "/" || op == "sdiv" || op == "udiv") { if (b == 0) return std::nullopt; result = a / b; }
        else if (op == "%" || op == "srem" || op == "urem") { if (b == 0) return std::nullopt; result = a % b; }
        else if (op == "band") result = a & b;
        else if (op == "bor") result = a | b;
        else if (op == "xor") result = a ^ b;
        else if (op == "shl") { if (b < 0 || b > 63) return std::nullopt; overflow = __builtin_mul_overflow(a, static_cast<__int128>(1) << static_cast<int>(b), &result); }
        else if (op == "shr" || op == "lshr") { if (b < 0 || b > 63) return std::nullopt; result = a >> static_cast<int>(b); }
        else if (op == "**" || op == "ipow" || op == "upow") {
            if (b < 0) return std::nullopt;
            result = 1;
            if (a == 0 || a == 1 || a == -1) result = b == 0 ? 1 : a == -1 && b % 2 == 0 ? 1 : a;
            else for (__int128 i = 0; i < b && !overflow && result < huge && result > -huge; ++i) overflow = __builtin_mul_overflow(result, a, &result);
        }
        else return std::nullopt;
        value = overflow ? huge : result;
    }
    if (!value) return std::nullopt;
    value = std::clamp(*value, -huge, huge);
    low = std::min(low, *value);
    high = std::max(high, *value);
    return value;
}

static bool fitsInteger(const std::string& type, __int128 low, __int128 high) {
    const int width = integerWidth(type);
    const __int128 one = 1;
    if (type == "i1") return low >= 0 && high <= 1;
    if (isUnsignedTypeName(type)) return low >= 0 && high < (one << width);
    return low >= -(one << (width - 1)) && high < (one << (width - 1));
}

bool TypeSymbolVisitor::isNegativeLiteral(const std::shared_ptr<ASTNode>& node) {
    __int128 low = 0, high = 0;
    auto value = literalValue(node, low, high);
    return value && *value < 0;
}

// 100 * 100 не влезает в i8, тип самих литералов: берём наименьший, куда влезает и результат
void TypeSymbolVisitor::widenLiteral(BinaryOpNode& node) {
    __int128 low = 0, high = 0;
    auto self = node.shared_from_this();
    if (!node.inferredType || !isIntegerTypeName(node.inferredType->toString()) || !literalValue(self, low, high)) return;
    std::string type = node.inferredType->toString();
    if (fitsInteger(type, low, high)) return;
    for (const char* wider : {"i8", "i16", "i32", "i64"}) if (type = wider; fitsInteger(type, low, high)) break;
    std::function<void(const std::shared_ptr<ASTNode>&)> retype = [&](const std::shared_ptr<ASTNode>& part) {
        part->inferredType = registry.findType(type);
        if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(part)) retype(unary->operand);
        if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(part)) { retype(bin->left); retype(bin->right); }
    };
    retype(node.left);
    retype(node.right);
    node.inferredType = registry.findType(type);
}

// u8 x = 255 + 1: каждый литерал влезает, а результат нет. Ошибка указывает на первую часть, которая не влезла
void TypeSymbolVisitor::checkLiteralValues(const std::shared_ptr<ASTNode>& node, const std::string& targetType) {
    if (!isIntegerTypeName(targetType)) return;
    auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node);
    auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node);
    if (!unary && !(bin && !bin->overload && bin->op != "|>")) return;
    __int128 low = 0, high = 0;
    const auto value = literalValue(node, low, high);
    if (value && fitsInteger(targetType, low, high)) return;
    if (unary && !isOpaque(*unary)) checkLiteralValues(unary->operand, targetType);
    if (bin) { checkLiteralValues(bin->left, targetType); checkLiteralValues(bin->right, targetType); }
    if (!value || fitsInteger(targetType, std::min<__int128>(*value, 0), std::max<__int128>(*value, 0))) return;
    // Литералы по одному проверяет castAndValidate, сюда доходит только результат операции
    const bool printable = *value >= INT64_MIN && *value <= INT64_MAX;
    LogError((printable ? "Value " + std::to_string(static_cast<int64_t>(*value)) + " does" : std::string("The result of this expression does")) +
        " not fit in type " + targetType, node);
}

bool checkIntLimits(const std::string& type, int64_t value) {
    if (type == "i1") return value == 0 || value == 1;
    if (type == "i8") return value >= -128 && value <= 127;
    if (type == "i16") return value >= -32768 && value <= 32767;
    if (type == "i32") return value >= -2147483648 && value <= 2147483647;
    if (type == "i64") return true;
    if (type == "u8") return value >= 0 && value <= 255;
    if (type == "u16") return value >= 0 && value <= 65535;
    if (type == "u32") return value >= 0 && value <= 4294967295LL;
    // shortcut: литерал u64 не больше i64 max, NumberNode хранит int64. Больше через выражения: bnot 0->u64
    if (type == "u64") return value >= 0;
    return true;
}

// Второй проход: кастим и валидируем (для не-auto)
void TypeSymbolVisitor::castAndValidate(const std::shared_ptr<ASTNode>& node, const std::string& targetType, TypeSymbolVisitor* visitor) {
    if (!node) return;
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node); unary && isOpaque(*unary)) {
        if (!unary->implicitCastTo && unary->inferredType->toString() != targetType &&
            getTypeRank(unary->inferredType->toString()) > 0)
            unary->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        return;
    }
    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && (bin->op == "|>" || bin->op == "ptrdiff")) {
        if (!bin->implicitCastTo && bin->inferredType && bin->inferredType->toString() != targetType &&
            getTypeRank(bin->inferredType->toString()) > 0)
            bin->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        return;
    }
    if (auto number = std::dynamic_pointer_cast<FloatNumberNode>(node)) {
        if (isFloatType(targetType)) number->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        return;
    }
    if (auto num = std::dynamic_pointer_cast<NumberNode>(node)) {
        if (num->isCharLiteral) return;
        int64_t value = num->value;
        std::string fromType = num->inferredType ? num->inferredType->toString() : (num->type ? num->type->toString() : "");
        if (!isFloatType(targetType) && !checkIntLimits(targetType, value)) {
            visitor->LogError("Value " + std::to_string(value) + " does not fit in type " + targetType, node);
        }
        if (fromType != targetType) {
            num->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        }
        return;
    }
    if (auto ident = std::dynamic_pointer_cast<IdentifierNode>(node))
    {
        if (!ident->inferredType)
            visitor->LogError("Expression type is null for variable: " + ident->name, node);
        else if (ident->inferredType->toString() != targetType)
            if (getTypeRank(ident->inferredType->toString()) > 0)
                ident->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
    }
    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && !bin->overload) { // a + b у структуры это вызов, числа в нём не приводим
        castAndValidate(bin->left, targetType, visitor);
        castAndValidate(bin->right, targetType, visitor);
        bin->inferredType = std::make_shared<SimpleTypeNode>(targetType);
    }
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) {
        // У отрицательного литерала диапазон проверяем вместе с минусом: i8 x = -128
        auto number = std::dynamic_pointer_cast<NumberNode>(unary->operand);
        if (number && unary->op == "neg" && !isFloatType(targetType)) {
            if (!checkIntLimits(targetType, -number->value))
                visitor->LogError("Value " + std::to_string(-number->value) + " does not fit in type " + targetType, node);
            number->implicitCastTo = std::make_shared<SimpleTypeNode>(targetType);
        }
        else
            castAndValidate(unary->operand, targetType, visitor);
        unary->inferredType = std::make_shared<SimpleTypeNode>(targetType);
    }
}

static bool isBooleanOperator(const std::string& op) {
    return op.starts_with("icmp_") || op.starts_with("fcmp_") || op.starts_with("strcmp_") ||
           op == "and" || op == "or";
}

std::string TypeSymbolVisitor::resolveExprType(const std::shared_ptr<ASTNode>& node) {
    if (node->implicitCastTo) return node->implicitCastTo->toString();
    if (auto number = std::dynamic_pointer_cast<NumberNode>(node); number && number->isCharLiteral) return "char";
    if (std::dynamic_pointer_cast<NumberNode>(node)) return "";
    // Литерал подстраивается под то, куда его присваивают: float x = 0.1 это не сужение
    if (std::dynamic_pointer_cast<FloatNumberNode>(node)) return "float";

    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node)) {
        if (bin->op == "|>" || bin->op == "ptrdiff") {
            if (!bin->inferredType) {
                LogError("Cannot infer expression type", node);
                return "";
            }
            return bin->inferredType->toString();
        }
        if (bin->overload) return bin->overload->returnType->toString();
        if (isBooleanOperator(bin->op)) return "i1";
        if (bin->op == "scat") return "string";

        std::string left = resolveExprType(bin->left);
        std::string right = resolveExprType(bin->right);
        return getTypeRank(left) >= getTypeRank(right) ? left : right;
    }

    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) {
        if (isOpaque(*unary)) return unary->inferredType->toString();
        if (unary->op == "not" || unary->op == "nullcheck") return "i1";
        return resolveExprType(unary->operand);
    }

    if (!node->inferredType) {
        LogError("Cannot infer expression type", node);
        return "";
    }
    return node->inferredType->toString();
}

// ok(x) и err(...) как литерал []: тип им задаёт место, куда их кладут. false, если это не они
bool TypeSymbolVisitor::checkResultLiteral(const std::shared_ptr<ASTNode>& node, const std::string& targetType) {
    auto call = std::dynamic_pointer_cast<CallNode>(node);
    if (call && call->inferredType && call->inferredType->toString() == "chan literal") {
        auto channel = std::dynamic_pointer_cast<GenericTypeNode>(parseTomlType(targetType));
        if (!channel || channel->baseName != "chan" || channel->typeParameters.size() != 1)
            LogError("chan() can only be used where a chan<T> is expected, here it is " + targetType, node);
        call->inferredType = channel;
        return true;
    }
    if (!call || !call->inferredType || call->inferredType->toString() != "result literal") return false;

    auto target = std::dynamic_pointer_cast<GenericTypeNode>(parseTomlType(targetType));
    if (!target || target->baseName != "result" || target->typeParameters.size() != 1) {
        LogError(call->callee + "() can only be used where a result<T> is expected, here it is " + targetType, node);
    }
    const auto& valueType = target->typeParameters[0];
    const std::string value = valueType->toString();

    if (call->callee == "ok") {
        if (value == "void") {
            if (!call->arguments.empty()) LogError("ok() for result<void> takes no value", node);
        } else {
            if (call->arguments.size() != 1) LogError("ok() for " + targetType + " takes one value", node);
            if (std::dynamic_pointer_cast<BlockNode>(call->arguments[0]))
                validateCollectionElements(valueType, call->arguments[0], false);
            else
                checkConversion(call->arguments[0], value, "ok(): ");
        }
    } else {
        // err("текст") или err(код, "текст")
        if (call->arguments.empty() || call->arguments.size() > 2) LogError("err() takes a message, or a code and a message", node);
        if (call->arguments.size() == 2) checkConversion(call->arguments[0], "i32", "err(): code: ");
        checkConversion(call->arguments.back(), "string", "err(): message: ");
    }

    call->inferredType = target;
    return true;
}

void TypeSymbolVisitor::checkConversion(const std::shared_ptr<ASTNode>& node, const std::string& targetType, const std::string& errorPrefix) {
    if (checkResultLiteral(node, targetType)) return;
    // Числом значение enum задаётся только в его объявлении: Red = 0 внутри [enum]Color
    if (enumTypeNames().count(targetType) && std::dynamic_pointer_cast<NumberNode>(node) && contexts.back().currentNamespace == targetType)
        return;
    // Пустой литерал [] или {} подходит к любой коллекции
    if (std::dynamic_pointer_cast<NoneNode>(node) && (targetType.starts_with("array<") || targetType.starts_with("map<")))
        return;

    const std::string sourceType = resolveExprType(node);
    if (targetType.starts_with("ptr<") && (sourceType == "null" ||
        (targetType == "ptr<void>" && sourceType.starts_with("ptr<")))) return;
    const int targetRank = getTypeRank(targetType);
    auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node);

    // Только литералы: они просто должны влезать в нужный тип
    if (sourceType.empty()) {
        if (targetRank == 0)
            LogError(errorPrefix + "Type mismatch: expected " + targetType + ", got " + node->inferredType->toString(), node);
        checkLiteralValues(node, targetType);
        castAndValidate(node, targetType, this);
        return;
    }

    if (sourceType != targetType) {
        const int sourceRank = getTypeRank(sourceType);
        if (sourceRank == 0 || targetRank == 0)
            LogError(errorPrefix + "Type mismatch: expected " + targetType + ", got " + sourceType, node);

        // Явный каст компилятор не трогает, он должен давать ровно нужный тип.
        // Кроме расширения без знака: (x)->u8 в u64 дополняется нулями и значения не меняет
        const bool unsignedWidening = isUnsignedTypeName(sourceType) && isUnsignedTypeName(targetType) && isLosslessInt(sourceType, targetType);
        auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node);
        if ((node->implicitCastTo || (unary && unary->op == "cast")) && !unsignedWidening && !(bin && (bin->op == "and" || bin->op == "or")))
            LogError(errorPrefix + "Type mismatch: expected " + targetType + ", got " + sourceType, node);

        if (sourceRank > targetRank)
            LogError(errorPrefix + "Type mismatch: expected " + targetType + ", got " + sourceType + ", use explicit cast ->" + targetType, node);
        else if (isIntegerTypeName(sourceType) && isIntegerTypeName(targetType) && !isLosslessInt(sourceType, targetType))
            LogError(errorPrefix + "Type mismatch: expected " + targetType + ", got " + sourceType + ", use explicit cast ->" + targetType, node);

        if (checkLabels("@strict"))
            LogError(errorPrefix + "Implicit cast from " + sourceType + " to " + targetType + " is not allowed in @strict mode, use ->" + targetType, node);
    }

    if (targetRank == 0) return; // Строки и коллекции приводить не к чему

    // Явный каст: операнды приводим друг к другу, сам каст оставляем
    if (node->implicitCastTo && bin && bin->op != "|>" && !(bin->op == "and" || bin->op == "or")) {
        auto cast = node->implicitCastTo;
        auto inferred = node->inferredType;

        std::string operandType = resolveExprType(bin->left);
        const std::string rightOperandType = resolveExprType(bin->right);
        if (getTypeRank(rightOperandType) > getTypeRank(operandType)) operandType = rightOperandType; // Выбираем более широкий тип из операндов
        if (operandType.empty()) operandType = cast->toString(); // одни литералы (1 + 1)->i8 считаем всё сразу в i8

        castAllNumbersToType(bin->left, operandType);
        castAllNumbersToType(bin->right, operandType);
        node->inferredType = inferred;
        return;
    }
    if (node->implicitCastTo && !bin) return;

    // Логические выражения: операнды приводим друг к другу, а не к нужному типу
    if ((bin && isBooleanOperator(bin->op)) ||
        (std::dynamic_pointer_cast<UnaryOpNode>(node) && sourceType == "i1" && std::dynamic_pointer_cast<UnaryOpNode>(node)->op != "neg" && !isOpaque(*std::dynamic_pointer_cast<UnaryOpNode>(node)))) {
        std::shared_ptr<ASTNode> expression = node;
        castNumbersInBinaryTree(expression, "auto");
        node->inferredType = registry.findType("i1");
        if (targetType != "i1") node->implicitCastTo = registry.findType(targetType);
        else if (!bin || !(bin->op == "and" || bin->op == "or")) node->implicitCastTo = nullptr;
        return;
    }

    if (bin || std::dynamic_pointer_cast<UnaryOpNode>(node) || std::dynamic_pointer_cast<IdentifierNode>(node)) {
        checkLiteralValues(node, targetType);
        castAndValidate(node, targetType, this);
        return;
    }

    if (sourceType != targetType)
        node->implicitCastTo = registry.findType(targetType);
}

// Первый проход: ищем максимальный rank
void TypeSymbolVisitor::findMaxRank(const std::shared_ptr<ASTNode>& node, int& maxRank) {
    if (!node) return;
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node); unary && isOpaque(*unary)) {
        auto type = unary->implicitCastTo ? unary->implicitCastTo : unary->inferredType;
        maxRank = std::max(maxRank, getTypeRank(type->toString()));
        return;
    }
    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && (bin->op == "|>" || bin->op == "ptrdiff")) {
        auto type = bin->implicitCastTo ? bin->implicitCastTo : bin->inferredType;
        if (type) maxRank = std::max(maxRank, getTypeRank(type->toString()));
        return;
    }
    if (auto num = std::dynamic_pointer_cast<NumberNode>(node)) {
        if (num->implicitCastTo)
            maxRank = std::max(maxRank, getTypeRank(num->implicitCastTo->toString()));
        else if (num->inferredType)
            maxRank = std::max(maxRank, getTypeRank(num->inferredType->toString()));
        else if (num->type)
            maxRank = std::max(maxRank, getTypeRank(num->type->toString()));
        return;
    }
    if (auto floatNum = std::dynamic_pointer_cast<FloatNumberNode>(node)) {
        if (floatNum->implicitCastTo)
            maxRank = std::max(maxRank, getTypeRank(floatNum->implicitCastTo->toString()));
        else if (floatNum->inferredType)
            maxRank = std::max(maxRank, getTypeRank(floatNum->inferredType->toString()));
        return;
    }
    if (auto ident = std::dynamic_pointer_cast<IdentifierNode>(node)) {
        if (ident->implicitCastTo)
            maxRank = std::max(maxRank, getTypeRank(ident->implicitCastTo->toString()));
        else if (ident->inferredType)
            maxRank = std::max(maxRank, getTypeRank(ident->inferredType->toString()));
        return;
    }
    if (auto bin = std::dynamic_pointer_cast<BinaryOpNode>(node); bin && !bin->overload) { // a + b у структуры это вызов, числа в нём не приводим
        if (bin->op.starts_with("strcmp_")) return; // Строки на ранг не влияют
        findMaxRank(bin->left, maxRank);
        findMaxRank(bin->right, maxRank);
    }
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) {
        findMaxRank(unary->operand, maxRank);
    }
    if (auto call = std::dynamic_pointer_cast<CallNode>(node)) {
        // Важен тип, который вызов возвращает, а не типы его аргументов.
        // У встроенных len, has и P() записи в таблице функций нет, зато тип уже выведен
        if (call->inferredType) {
            maxRank = std::max(maxRank, getTypeRank(call->inferredType->toString()));
        }
        else if (contexts.back().functions.find(call->callee) == contexts.back().functions.end()) {
            if (registry.findFunction(call->callee) == nullptr)
                LogError("Function not found: " + call->callee, node, hintFunction(call->callee));
            else
            {
                auto func = std::dynamic_pointer_cast<FunctionNode>(registry.findFunction(call->callee));
                maxRank = std::max(maxRank, getTypeRank(func->returnType->toString()));
            }
        }
        else
        {
            auto func = std::dynamic_pointer_cast<FunctionNode>(contexts.back().functions[call->callee]);
            maxRank = std::max(maxRank, getTypeRank(func->returnType->toString()));
        }
    }
    if (auto accessExpression = std::dynamic_pointer_cast<AccessExpression>(node)) {
        maxRank = std::max(maxRank, getTypeRank(accessExpression->inferredType->toString()));
    }
}


void TypeSymbolVisitor::castNumbersInBinaryTree(std::shared_ptr<ASTNode>& node, const std::string& expectedType) {
    if (!node) return;

    int maxRank = 0;
    std::string targetType = expectedType;

    if (expectedType == "auto") {
        findMaxRank(node, maxRank);
        targetType = getTypeByRank(maxRank);
        // Ранг без знака: тип u8 + u8 это u8, а не i8 той же ширины
        if (node->inferredType && isUnsignedTypeName(node->inferredType->toString()) && getTypeRank(node->inferredType->toString()) == maxRank)
            targetType = node->inferredType->toString();
        if (targetType.empty()) {
            // В условии только сравнения строк: числа приводить не к чему
            if (node->inferredType && (node->inferredType->toString() == "i1" || node->inferredType->toString() == "char")) return;
            LogError("Cannot deduce type for auto", node);
            return;
        }

        checkLiteralValues(node, targetType);
        castAllNumbersToType(node, targetType); 
    } else {
        // Мы не проверим i1 в другом месте
        if (expectedType == "i1")
        {
            findMaxRank(node, maxRank);
            targetType = getTypeByRank(maxRank);
            checkLiteralValues(node, targetType);
            castAllNumbersToType(node, targetType);
            return;
        }
        checkLiteralValues(node, targetType);
        castAndValidate(node, targetType, this);
    }
}

void TypeSymbolVisitor::validateCollectionElements(
    const std::shared_ptr<TypeNode>& expectedType,
    const std::shared_ptr<ASTNode>& expr,
    bool isAuto)
{
    auto genericType = std::dynamic_pointer_cast<GenericTypeNode>(expectedType);

    if (auto callNode = std::dynamic_pointer_cast<CallNode>(expr)) {
        callNode->accept(*this); // Убедимся, что функция проанализирована и типизирована
        
        if (!callNode->inferredType) {
            LogError("Cannot infer type for function call", callNode);
            return;
        }
        
        // Если функция возвращает массив и ожидается массив массивов - это валидно
        auto funcReturnType = callNode->inferredType;
        if (funcReturnType->toString() == genericType->toString()) 
            return; // Функция прошла проверку
        else
            LogError("Function return type does not match expected type", callNode);
        
    }    
    auto block = std::dynamic_pointer_cast<BlockNode>(expr);
    if (!genericType || !block) 
    {
        if (std::dynamic_pointer_cast<NoneNode>(expr))
            return;

        // Переменная или элемент другой коллекции: тип должен совпасть полностью
        expr->accept(*this);
        if (genericType && expr->inferredType && expr->inferredType->toString() == genericType->toString())
            return;

        LogError("Invalid collection initialization", expr);
        return;
    }
    
    std::shared_ptr<ASTNode> lastStatement = block->statements[0];
    std::vector<std::string> keys;

    int maxRank = 0;
    auto numericRank = [](const std::string& type, int& maxRank) -> int {
        if (type == "i1") { if (maxRank < 1) maxRank = 1; return 1; }
        if (type == "i8") { if (maxRank < 2) maxRank = 2; return 2; }
        if (type == "i16") { if (maxRank < 3) maxRank = 3; return 3; }
        if (isUnsignedTypeName(type)) { const int rank = type == "u8" ? 2 : type == "u16" ? 3 : type == "u32" ? 4 : 5; if (maxRank < rank) maxRank = rank; return rank; }
        if (type == "i32") { if (maxRank < 4) maxRank = 4; return 4; }
        if (type == "i64") { if (maxRank < 5) maxRank = 5; return 5; }
        if (type == "float") { if (maxRank < 6) maxRank = 6; return 6; }
        if (type == "f64") { if (maxRank < 7) maxRank = 7; return 7; }
        return 0; // unknown type
    };

    if (genericType->baseName == "array") {
        for (auto& statement : block->statements) {
            if (!statement) continue;
            // Для вложенных коллекций рекурсивно
            if (auto subBlock = std::dynamic_pointer_cast<BlockNode>(statement)) {
                validateCollectionElements(genericType->typeParameters[0], subBlock, isAuto);
            } else {
                statement->accept(*this);
                auto expectedElemType = genericType->typeParameters[0];
                if (std::dynamic_pointer_cast<GenericTypeNode>(expectedElemType)) {
                    // Вложенная коллекция
                    validateCollectionElements(expectedElemType, statement, isAuto);
                } else {
                    // Элемент подчиняется тем же правилам, что и обычное присваивание
                    checkConversion(statement, expectedElemType->toString());
                }
            }
        }
    } else if (genericType->baseName == "map") {
        for (auto& statement : block->statements) {
            if (!statement) continue;
            if (auto keyValue = std::dynamic_pointer_cast<KeyValueNode>(statement)) {
                keyValue->key->accept(*this);
                keyValue->value->accept(*this);

                auto keyType = keyValue->key->inferredType;
                auto valueType = keyValue->value->inferredType;
                auto expectedKeyType = genericType->typeParameters[0];
                auto expectedValueType = genericType->typeParameters[1];

                // Ключ и значение подчиняются тем же правилам, что и обычное присваивание
                if (std::dynamic_pointer_cast<GenericTypeNode>(expectedKeyType)) {
                    validateCollectionElements(expectedKeyType, keyValue->key, isAuto);
                } else {
                    checkConversion(keyValue->key, expectedKeyType->toString());
                }

                if (std::dynamic_pointer_cast<GenericTypeNode>(expectedValueType)) {
                    validateCollectionElements(expectedValueType, keyValue->value, isAuto);
                } else {
                    checkConversion(keyValue->value, expectedValueType->toString());
                }

                // Проверка ключей на дубликацию
                if (std::find(keys.begin(), keys.end(), keyValue->keyName) != keys.end()) {
                    LogError("Duplicate key: " + keyValue->key->inferredType->toString(), keyValue->key);
                }
                keys.push_back(keyValue->keyName);
            } else {
                statement->accept(*this);
                LogError("Map initialization expects key-value pairs", statement);
            }
        }
    } else {
        LogError("Unknown generic collection: " + genericType->baseName, expr);
    }
    
    if (maxRank > 0) {
        applyImplicitCastToNumeric(expectedType, block, maxRank, isAuto);
    }
}

// Да я захуярил здесь чатгпт я заебался 10 часов над кодом сидеть
void TypeSymbolVisitor::applyImplicitCastToNumeric(
    const std::shared_ptr<TypeNode>& currentExpectedType, // Переименовали expectedType для ясности
    const std::shared_ptr<ASTNode>& expr,
    int globalMaxRank, // Максимальный ранг, найденный во всей внешней структуре (для auto)
    bool isAutoContext) // Является ли внешний контекст auto
{
    auto genericType = std::dynamic_pointer_cast<GenericTypeNode>(currentExpectedType);
    auto block = std::dynamic_pointer_cast<BlockNode>(expr);

    std::string currentTargetType;

    if (auto simpleExpected = std::dynamic_pointer_cast<SimpleTypeNode>(currentExpectedType)) {
        // Если ожидаемый тип на этом уровне - простой (например, мы внутри array<i1>)
        currentTargetType = simpleExpected->toString();
        if (getTypeRank(currentTargetType) == 0 && currentTargetType != "string") { // Не числовой и не строка
             // Логируем или обрабатываем как ошибку, если пытаемся применить числовое приведение к нечисловому типу
             // LogError("Cannot apply numeric cast to non-numeric expected type: " + currentTargetType, expr);
             return;
        }
    } else if (genericType) {
        // Для GenericTypeNode мы не определяем единый currentTargetType здесь,
        // а передаем управление рекурсивным вызовам для его параметров.
    } else {
        // Неизвестный или нерелевантный тип для приведения
        return;
    }


    if (genericType) { // Если текущий ожидаемый тип - это коллекция
        if (genericType->baseName == "array") {
            if (genericType->typeParameters.empty()) return;
            std::shared_ptr<TypeNode> expectedElemType = genericType->typeParameters[0];
            for (auto& statement : block->statements) {
                if (!statement) continue;
                // Рекурсивный вызов для элементов массива.
                // globalMaxRank и isAutoContext передаются дальше, но currentExpectedType меняется.
                applyImplicitCastToNumeric(expectedElemType, statement, globalMaxRank, isAutoContext);
            }
        } else if (genericType->baseName == "map") {
            if (genericType->typeParameters.size() < 2) return;
            std::shared_ptr<TypeNode> expectedKeyType = genericType->typeParameters[0];
            std::shared_ptr<TypeNode> expectedValueType = genericType->typeParameters[1];

            for (auto& statement : block->statements) {
                if (!statement) continue;
                if (auto keyValue = std::dynamic_pointer_cast<KeyValueNode>(statement)) {
                    applyImplicitCastToNumeric(expectedKeyType, keyValue->key, globalMaxRank, isAutoContext);
                    applyImplicitCastToNumeric(expectedValueType, keyValue->value, globalMaxRank, isAutoContext);
                }
            }
        }
    } else if (auto simpleExpectedTypeNode = std::dynamic_pointer_cast<SimpleTypeNode>(currentExpectedType)) {
        // Если currentExpectedType - это простой тип (например, i1, i16, string),
        // и expr - это соответствующий узел (NumberNode, StringNode и т.д.)
        currentTargetType = simpleExpectedTypeNode->toString();
        int expectedRank = getTypeRank(currentTargetType);

        if (expectedRank > 0) { // Если ожидается числовой тип
            if (auto numNode = std::dynamic_pointer_cast<NumberNode>(expr)) {
                std::string actualType = numNode->inferredType ? numNode->inferredType->toString() : "";
                int actualRank = getTypeRank(actualType);

                if (actualRank > 0) { // Если фактический тип тоже числовой
                    std::string finalTargetType = currentTargetType;
                    if (isAutoContext) {
                        // В auto-контексте, если globalMaxRank предлагает более широкий тип, используем его,
                        // НО только если он не "меньше" чем currentTargetType (чтобы не сужать i16 до i1, если currentTargetType был i1)
                        // Это правило нужно уточнить. Пока что, если isAuto, будем доверять типу, выведенному get_common_type_from_list.
                        // `currentExpectedType` уже должен быть результатом get_common_type_from_list.
                        // Поэтому, если isAuto, `currentTargetType` уже является "продвинутым" типом.
                    }
                    
                    // Проверка лимитов для не-auto (или если currentTargetType не изменился от auto-продвижения)
                    if (!isAutoContext || finalTargetType == simpleExpectedTypeNode->toString()) {
                         if (!checkIntLimits(finalTargetType, numNode->value)) {
                            LogError("Value " + std::to_string(numNode->value) + " does not fit in type " + finalTargetType, expr);
                        }
                    }

                    if (actualType != finalTargetType) {
                        numNode->implicitCastTo = std::make_shared<SimpleTypeNode>(finalTargetType);
                    }
                } else if (!actualType.empty()) { // Фактический тип не числовой, а ожидается числовой
                     LogError("Type mismatch: expected numeric type " + currentTargetType + " but got " + actualType, expr);
                }
            } else if (auto floatNode = std::dynamic_pointer_cast<FloatNumberNode>(expr)){
                 // Аналогично для float
                 std::string actualType = floatNode->inferredType ? floatNode->inferredType->toString() : "";
                 if (!isFloatType(currentTargetType) && actualType == "float"){
                     LogError("Type mismatch: expected integer type " + currentTargetType + " but got float", expr);
                 } else if (isFloatType(currentTargetType) && actualType != currentTargetType && getTypeRank(actualType) > 0){
                     // Приведение к нужному вещественному типу
                     floatNode->implicitCastTo = std::make_shared<SimpleTypeNode>(currentTargetType);
                 } // else если оба float или оба не float - ничего не делаем или ошибка
            }
            // Добавить обработку других узлов, если они могут быть числовыми (например, IdentifierNode, CallNode)
        } else if (currentTargetType == "string") {
            // Обработка для строк, если нужно
        }
    }
}

std::shared_ptr<TypeNode> TypeSymbolVisitor::get_common_type_from_list(
    std::vector<std::shared_ptr<TypeNode>>& types,
    std::shared_ptr<ASTNode> error_context_node, // Для LogError в правильном контексте
    bool allow_numeric_promotion_for_simple_types) {

#if DEBUG
     std::cout << "get_common_type_from_list called with types: ";
     for (const auto& t : types) { std::cout << (t ? t->toString() : "null") << ", "; }
     std::cout << "allow_promo: " << allow_numeric_promotion_for_simple_types << std::endl;
#endif

    if (types.empty()) {
        // Если список типов пуст, возвращаем "auto", что может быть уточнено позже.
        return std::make_shared<SimpleTypeNode>("auto_empty_list");
    }

    // Фильтруем null типы, чтобы избежать сбоев, но логируем их.
    std::vector<std::shared_ptr<TypeNode>> valid_types;
    for(const auto& t : types) {
        if (t) {
            valid_types.push_back(t);
        } else {
            LogError("Null type encountered in type list, ignoring for common type determination.", error_context_node);
        }
    }

    if (valid_types.empty()) {
        // Если все типы в исходном списке были null.
        LogError("All types in list were null or list was initially empty.", error_context_node);
        return std::make_shared<SimpleTypeNode>("error_all_null_types_in_list");
    }

    // 1. Попытка продвижения простых числовых типов (если разрешено)
    if (allow_numeric_promotion_for_simple_types) {
        bool all_are_simple_numeric = true;
        int max_rank = 0;
        for (const auto& t : valid_types) {
            auto simple_type = std::dynamic_pointer_cast<SimpleTypeNode>(t);
            if (simple_type) {
                int rank = getTypeRank(simple_type->toString());
                if (rank > 0) {
                    max_rank = std::max(max_rank, rank);
                } else { // Простой тип, но не числовой (например, string)
                    all_are_simple_numeric = false;
                    break;
                }
            } else { // Не простой тип (например, GenericTypeNode - вложенная коллекция)
                all_are_simple_numeric = false;
                break;
            }
        }
        if (all_are_simple_numeric && max_rank > 0) {
            return std::make_shared<SimpleTypeNode>(getTypeByRank(max_rank));
        }
    }

    // 2. Попытка продвижения для "массив массивов чисел": array<array<numeric>>
    // Пример: [[1i8], [2i16]] должен стать array<array<i16>>
    bool all_are_array_of_numeric = !valid_types.empty();
    int max_inner_numeric_rank = 0;
    if (!valid_types.empty()) { // Проверяем только если есть хотя бы один валидный тип
        for (const auto& t : valid_types) {
            auto gen_type = std::dynamic_pointer_cast<GenericTypeNode>(t);
            if (gen_type && gen_type->baseName == "array" && gen_type->typeParameters.size() == 1) {
                auto inner_param_type = std::dynamic_pointer_cast<SimpleTypeNode>(gen_type->typeParameters[0]);
                if (inner_param_type) {
                    int rank = getTypeRank(inner_param_type->toString());
                    if (rank > 0) {
                        max_inner_numeric_rank = std::max(max_inner_numeric_rank, rank);
                    } else { // array<нечисловой_простой_тип>
                        all_are_array_of_numeric = false;
                        break;
                    }
                } else { // array<не_простой_тип_параметра> (например, array<array<...>>)
                    all_are_array_of_numeric = false;
                    break;
                }
            } else { // Не GenericTypeNode, не "array", или неверное число параметров
                all_are_array_of_numeric = false;
                break;
            }
        }
    } else {
        all_are_array_of_numeric = false;
    }


    if (all_are_array_of_numeric && max_inner_numeric_rank > 0) {
        auto common_inner_type = std::make_shared<SimpleTypeNode>(getTypeByRank(max_inner_numeric_rank));
        auto common_array_type = std::make_shared<GenericTypeNode>("array");
        common_array_type->typeParameters.push_back(common_inner_type);
        return common_array_type;
    }

    // 3. Если продвижение не применимо, проверяем на строгое соответствие первому валидному типу.
    std::shared_ptr<TypeNode> base_type = valid_types[0];

    // Попытка найти общий тип для map<K1,V1> и map<K2,V2> -> map<commonK, commonV>
    // или array<T1> и array<T2> -> array<commonT>
    bool all_same_generic_base = true;
    auto first_gen_type = std::dynamic_pointer_cast<GenericTypeNode>(base_type);

    if (first_gen_type) {
        for (size_t i = 1; i < valid_types.size(); ++i) {
            auto current_gen_type = std::dynamic_pointer_cast<GenericTypeNode>(valid_types[i]);
            if (!current_gen_type || current_gen_type->baseName != first_gen_type->baseName || current_gen_type->typeParameters.size() != first_gen_type->typeParameters.size()) {
                all_same_generic_base = false;
                break;
            }
        }

        if (all_same_generic_base) {
            if (first_gen_type->baseName == "map" && first_gen_type->typeParameters.size() == 2) {
                std::vector<std::shared_ptr<TypeNode>> all_key_types;
                std::vector<std::shared_ptr<TypeNode>> all_value_types;
                for (const auto& t : valid_types) {
                    auto map_t = std::dynamic_pointer_cast<GenericTypeNode>(t);
                    all_key_types.push_back(map_t->typeParameters[0]);
                    all_value_types.push_back(map_t->typeParameters[1]);
                }
                // Для ключей и значений вызываем get_common_type_from_list.
                // allow_numeric_promotion_for_simple_types должно быть true, чтобы i1 и i8 могли стать i8, например.
                std::shared_ptr<TypeNode> common_k = get_common_type_from_list(all_key_types, error_context_node, true); // Передаем true
                std::shared_ptr<TypeNode> common_v = get_common_type_from_list(all_value_types, error_context_node, true); // Передаем true
                
#if DEBUG
                 std::cout << "get_common_type_from_list (map) common_k: " << (common_k ? common_k->toString() : "null")
                           << ", common_v: " << (common_v ? common_v->toString() : "null") << std::endl;
#endif

                if (common_k && common_v && common_k->toString().rfind("error_", 0) != 0 && common_v->toString().rfind("error_", 0) != 0 &&
                    common_k->toString() != "auto_empty_list" && common_v->toString() != "auto_empty_list") {
                    auto result_map_type = std::make_shared<GenericTypeNode>("map");
                    result_map_type->typeParameters.push_back(common_k);
                    result_map_type->typeParameters.push_back(common_v);
                    return result_map_type;
                } else {
                    // Не удалось найти общий тип для ключей/значений, возвращаемся к строгой проверке
                    // Это место, где может возникнуть проблема, если common_v не выводится как i1
                    // LogError("Debug: Failed to find common K/V for map. K: " + (common_k ? common_k->toString() : "null") + ", V: " + (common_v ? common_v->toString() : "null"), error_context_node);
                }
            } else if (first_gen_type->baseName == "array" && first_gen_type->typeParameters.size() == 1) {
                std::vector<std::shared_ptr<TypeNode>> all_element_types;
                for (const auto& t : valid_types) {
                    auto arr_t = std::dynamic_pointer_cast<GenericTypeNode>(t);
                    all_element_types.push_back(arr_t->typeParameters[0]);
                }
                std::shared_ptr<TypeNode> common_el = get_common_type_from_list(all_element_types, error_context_node, true); // Передаем true

                if (common_el && common_el->toString().rfind("error_", 0) != 0 && common_el->toString() != "auto_empty_list") {
                    auto result_array_type = std::make_shared<GenericTypeNode>("array");
                    result_array_type->typeParameters.push_back(common_el);
                    return result_array_type;
                } else {
                     // Не удалось найти общий тип для элементов, возвращаемся к строгой проверке
                }
            }
        }
    }

    // Если не удалось найти общий GenericType или типы не Generic, используем строгую проверку по первому типу
    for (size_t i = 1; i < valid_types.size(); ++i) {
        if (valid_types[i]->toString() != base_type->toString()) {
            LogError("Inconsistent types in list: expected '" + base_type->toString() + "' but found '" + valid_types[i]->toString() + "'.", error_context_node);
            return std::make_shared<SimpleTypeNode>("error_inconsistent_list_elements");
        }
    }
    return base_type; // Все валидные типы соответствуют первому.
}

bool TypeSymbolVisitor::isCollectionLiteral(const std::shared_ptr<ASTNode>& node) {
    auto none = std::dynamic_pointer_cast<NoneNode>(node);
    return std::dynamic_pointer_cast<BlockNode>(node) || (none && none->isEmptyLiteral);
}

std::shared_ptr<TypeNode> TypeSymbolVisitor::infer_collection_type_revised(std::shared_ptr<BlockNode> block) {
    if (!block) {
        LogError("Cannot infer type for a null block node.");
        return std::make_shared<SimpleTypeNode>("error_null_block");
    }

    if (block->statements.empty()) {
        // Для пустого инициализатора `[]` или `{}` тип неоднозначен без контекста.
        // `auto_empty_collection` может быть позже преобразован в `array<auto>` или `map<auto,auto>`.
        return std::make_shared<SimpleTypeNode>("auto_empty_collection");
    }

    // Определяем, map это или array, по первому элементу.
    bool is_map = std::dynamic_pointer_cast<KeyValueNode>(block->statements[0]) != nullptr;

    if (is_map) {
        std::vector<std::shared_ptr<TypeNode>> key_types;
        std::vector<std::shared_ptr<TypeNode>> value_types;
        // Сохраняем узлы ключей для возможного последующего приведения типов
        std::vector<std::shared_ptr<ASTNode>> key_nodes_for_casting;

        for (auto& stmt : block->statements) {
            auto kv_pair = std::dynamic_pointer_cast<KeyValueNode>(stmt);
            if (!kv_pair) {
                LogError("Expected key-value pair in map initializer.", stmt);
                key_types.push_back(std::make_shared<SimpleTypeNode>("error_invalid_map_element"));
                value_types.push_back(std::make_shared<SimpleTypeNode>("error_invalid_map_element"));
                continue;
            }

            // Вывод типа ключа
            kv_pair->key->accept(*this); // Убеждаемся, что inferredType ключа заполнен
            if (!kv_pair->key->inferredType) {
                LogError("Failed to infer type for map key.", kv_pair->key);
                key_types.push_back(std::make_shared<SimpleTypeNode>("error_map_key_type_inference"));
            } else {
                key_types.push_back(kv_pair->key->inferredType);
                key_nodes_for_casting.push_back(kv_pair->key);
            }

            // Вывод типа значения (рекурсивно, если значение - это блок)
            if (auto value_as_block = std::dynamic_pointer_cast<BlockNode>(kv_pair->value)) {
                value_types.push_back(infer_collection_type_revised(value_as_block));
            } else {
                if (isCollectionLiteral(kv_pair->value)) LogError("Cannot infer type of empty literal here, declare the type explicitly", kv_pair->value);
                kv_pair->value->accept(*this); // Убеждаемся, что inferredType значения заполнен
                if (!kv_pair->value->inferredType) {
                    LogError("Failed to infer type for map value.", kv_pair->value);
                    value_types.push_back(std::make_shared<SimpleTypeNode>("error_map_value_type_inference"));
                } else {
                    value_types.push_back(kv_pair->value->inferredType);
                }
            }
        }
        
        if (key_types.empty() && value_types.empty() && !block->statements.empty()){
            LogError("Map initializer contains no valid key-value pairs after type inference attempts.", block);
            auto errorMapType = std::make_shared<GenericTypeNode>("map");
            errorMapType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("error_map_structure"));
            errorMapType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("error_map_structure"));
            return errorMapType;
       }

        std::shared_ptr<TypeNode> common_key_type = get_common_type_from_list(key_types, block, true);

        std::shared_ptr<TypeNode> common_value_type = get_common_type_from_list(value_types, block, true);

        // Применяем приведение типов для числовых ключей, если был найден общий числовой тип.
        if (common_key_type && getTypeRank(common_key_type->toString()) > 0) {
            for (auto& key_node_to_cast : key_nodes_for_casting) {
                if (key_node_to_cast->inferredType && key_node_to_cast->inferredType->toString() != common_key_type->toString()) {
                     castNumbersInBinaryTree(key_node_to_cast, common_key_type->toString());
                }
            }
        }
        // Аналогично для значений, если они простые числовые и были повышены.
        if (common_value_type && getTypeRank(common_value_type->toString()) > 0) {
            for (auto& stmt : block->statements) {
                 auto kv_pair = std::dynamic_pointer_cast<KeyValueNode>(stmt);
                 if (!kv_pair || !kv_pair->value || std::dynamic_pointer_cast<BlockNode>(kv_pair->value)) continue; // Пропускаем невалидные или блочные значения

                 if (kv_pair->value->inferredType && getTypeRank(kv_pair->value->inferredType->toString()) > 0 &&
                     kv_pair->value->inferredType->toString() != common_value_type->toString()) {
                    castNumbersInBinaryTree(kv_pair->value, common_value_type->toString());
                 }
            }
        }

        auto resultMapType = std::make_shared<GenericTypeNode>("map");
        resultMapType->typeParameters.push_back(common_key_type);
        resultMapType->typeParameters.push_back(common_value_type);
        return resultMapType;

    } else { // Это Array
        std::vector<std::shared_ptr<TypeNode>> element_types;
        // Сохраняем узлы элементов для возможного последующего приведения типов (только для простых элементов)
        std::vector<std::shared_ptr<ASTNode>> simple_element_nodes_for_casting;

        for (auto& stmt : block->statements) {
            if (auto element_as_block = std::dynamic_pointer_cast<BlockNode>(stmt)) {
                // Рекурсивный вызов для вложенных коллекций
                element_types.push_back(infer_collection_type_revised(element_as_block));
            } else {
                if (isCollectionLiteral(stmt)) LogError("Cannot infer type of empty literal here, declare the type explicitly", stmt);
                stmt->accept(*this); // Убеждаемся, что inferredType элемента заполнен
                if (!stmt->inferredType) {
                    LogError("Failed to infer type for array element.", stmt);
                    element_types.push_back(std::make_shared<SimpleTypeNode>("error_array_element_type_inference"));
                } else {
                    element_types.push_back(stmt->inferredType);
                    simple_element_nodes_for_casting.push_back(stmt);
                }
            }
        }

        if (element_types.empty() && !block->statements.empty()){
             LogError("Array initializer contains no valid elements after type inference attempts.", block);
             auto errorArrayType = std::make_shared<GenericTypeNode>("array");
             errorArrayType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("error_array_structure"));
             return errorArrayType;
        }

        std::shared_ptr<TypeNode> common_element_type = get_common_type_from_list(element_types, block, true);

        // Применяем приведение типов для простых числовых элементов, если был найден общий числовой тип.
        // Это не применяется, если common_element_type сам является коллекцией (например, array<array<i32>>).
        if (common_element_type && std::dynamic_pointer_cast<SimpleTypeNode>(common_element_type) && getTypeRank(common_element_type->toString()) > 0) {
            for (auto& el_node_to_cast : simple_element_nodes_for_casting) {
                // el_node_to_cast здесь - это узел простого элемента (не блока)
                if (el_node_to_cast->inferredType && getTypeRank(el_node_to_cast->inferredType->toString()) > 0 &&
                    el_node_to_cast->inferredType->toString() != common_element_type->toString()) {
                    castNumbersInBinaryTree(el_node_to_cast, common_element_type->toString());
                }
            }
        }
        
        auto resultArrayType = std::make_shared<GenericTypeNode>("array");
        resultArrayType->typeParameters.push_back(common_element_type);
        return resultArrayType;
    }
}
