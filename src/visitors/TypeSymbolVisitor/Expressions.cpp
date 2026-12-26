#include "../headers/TypeSymbolVisitor.h"
#include <algorithm>
std::shared_ptr<TypeNode> functionTypeOf(const FunctionNode& function); // Types.cpp

// Только литералы: они принимают нужный тип сами, каст им не нужен
bool isLiteralExpression(const std::shared_ptr<ASTNode>& node) {
    if (auto number = std::dynamic_pointer_cast<NumberNode>(node)) return !number->isCharLiteral;
    if (std::dynamic_pointer_cast<FloatNumberNode>(node)) return true;
    if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) return unary->op != "cast" && isLiteralExpression(unary->operand);
    if (auto binary = std::dynamic_pointer_cast<BinaryOpNode>(node)) return isLiteralExpression(binary->left) && isLiteralExpression(binary->right);
    return false;
}

void TypeSymbolVisitor::visit(BinaryOpNode& node) {
    // Правая часть пайпа это функция, а не значение: sum нельзя обойти как переменную, sum(2) нельзя звать без x
    if (node.op == "|>") {
        lowerPipe(node);
        return;
    }

    node.left->accept(*this);
    node.right->accept(*this);

    // Важен тип значения после приведения: (a->i32) + 1 при float a это целая операция
    std::shared_ptr<TypeNode> leftType = node.left->implicitCastTo ? node.left->implicitCastTo : node.left->inferredType;
    std::shared_ptr<TypeNode> rightType = node.right->implicitCastTo ? node.right->implicitCastTo : node.right->inferredType;

    // a + b у структуры это вызов a.op_add(b). Без такого метода остаётся прежнее поведение
    auto operatorName = operatorMethods.find(node.op);
    auto structure = leftType && operatorName != operatorMethods.end() ? registry.findStruct(leftType->toString()) : nullptr;
    auto candidates = structure ? findMethods(structure, operatorName->second) : std::vector<std::shared_ptr<FunctionNode>>{};
    if (!candidates.empty()) {
        const std::string methodName = structure->name + "." + operatorName->second;
        auto call = std::make_shared<CallNode>(operatorName->second, std::vector<std::shared_ptr<ASTNode>>{node.right});
        call->line = node.line; call->column = node.column;
        auto method = candidates[0];
        if (candidates.size() > 1) {
            const std::string chosen = resolveOverload(methodName, candidates, *call, {rightType}, 1);
            for (const auto& candidate : candidates) if (candidate->name == chosen) method = candidate;
        }
        if (method->parameters.size() != 2) {
            LogError("Operator method " + methodName + " must take exactly one argument", node.shared_from_this());
            return;
        }
        checkCallArguments(call->arguments, method->parameters, 1, "Operator " + node.op + " of " + structure->name);
        node.right = call->arguments[0];

        const bool methodIsPure = std::find(method->labels.begin(), method->labels.end(), "@pure") != method->labels.end();
        if (!methodIsPure) checkConstArguments(call->arguments, methodName);
        if (checkLabels("@pure") && !methodIsPure)
            LogError("Pure function cannot call impure method: " + methodName, node.shared_from_this());
        if (auto baseId = std::dynamic_pointer_cast<IdentifierNode>(node.left); baseId && !methodIsPure) {
            auto base = contexts.back().variables.find(baseId->name);
            if (base != contexts.back().variables.end())
                if (auto var = std::dynamic_pointer_cast<VariableAssignNode>(base->second); var && var->isConst)
                    LogError("Constant '" + baseId->name + "' can only call @pure methods, not " + methodName, node.shared_from_this());
        }
        analysis.call(node, method.get(), call->arguments, 1);
        node.overload = method;
        node.inferredType = method->returnType;
        return;
    }

    for (const auto& operand : {node.left, node.right})
        if (isCollectionLiteral(operand))
            LogError("Collection literal cannot be an operand of " + node.op + ", store it in a variable first", operand);

    // Литерал рядом с float становится float: иначе f == 0.1 сравнивало бы f с более точным 0.1 и было бы ложью
    if (rightType && rightType->toString() == "float" && isLiteralExpression(node.left) && !isLiteralExpression(node.right)) {
        castAllNumbersToType(node.left, "float");
        leftType = rightType;
    } else if (leftType && leftType->toString() == "float" && isLiteralExpression(node.right) && !isLiteralExpression(node.left)) {
        castAllNumbersToType(node.right, "float");
        rightType = leftType;
    }

    // @strict обещает, что неявных приведений нет: разные числовые типы в одной операции требуют каста
    if (checkLabels("@strict") && leftType && rightType && leftType->toString() != rightType->toString()
        && getTypeRank(leftType->toString()) > 0 && getTypeRank(rightType->toString()) > 0
        && !isLiteralExpression(node.left) && !isLiteralExpression(node.right)) {
        LogError("Implicit cast is not allowed in @strict mode: " + leftType->toString() + " and " + rightType->toString() + ", use ->", node.right);
    }

    // Знаковое и беззнаковое смешиваются, только если одно целиком влезает в другое: u8 + i32 можно, i32 + u32 нельзя
    if (leftType && rightType && isIntegerTypeName(leftType->toString()) && isIntegerTypeName(rightType->toString())
        && (isUnsignedTypeName(leftType->toString()) || isUnsignedTypeName(rightType->toString()))
        && !isLiteralExpression(node.left) && !isLiteralExpression(node.right)
        && !isLosslessInt(leftType->toString(), rightType->toString()) && !isLosslessInt(rightType->toString(), leftType->toString())) {
        LogError("Cannot mix " + leftType->toString() + " and " + rightType->toString() + ": one does not fit in the other, use ->", node.right);
    }

    // u32 a > -1: -1 стало бы 4294967295, и сравнение всегда ложно
    if (static const std::set<std::string> comparisons = {"==", "!=", "<", ">", "<=", ">="}; comparisons.contains(node.op) && leftType && rightType)
        for (const auto& [literal, other] : {std::pair{node.left, rightType}, std::pair{node.right, leftType}})
            if (isUnsignedTypeName(other->toString()) && isNegativeLiteral(literal))
                LogError("A negative number cannot be compared with " + other->toString() + ", which is never negative", literal);

    std::shared_ptr<BinaryOpNode> root = std::make_shared<BinaryOpNode>(node.left, node.op, node.right);
    root->implicitCastTo = node.implicitCastTo; // Явный каст (a + b)->i32 не должен потеряться
    root->line = node.line; root->column = node.column;

    // Обработчики операторов создают новый узел, а место в исходном коде остаётся прежним
    auto finish = [&]() {
        // Общий тип без знака: деление, остаток, сравнение, сдвиг вправо и степень берут беззнаковые инструкции.
        // Только для чисел: у склейки строк правая часть ещё не обойдена
        const bool numeric = root->op != "scat" && root->op != "and" && root->op != "or" && !root->op.starts_with("strcmp_")
            && (root->left->implicitCastTo || root->left->inferredType) && (root->right->implicitCastTo || root->right->inferredType);
        const std::string leftOperand = numeric ? resolveExprType(root->left) : "", rightOperand = numeric ? resolveExprType(root->right) : "";
        const std::string common = getTypeRank(leftOperand) >= getTypeRank(rightOperand) ? leftOperand : rightOperand;
        if (isUnsignedTypeName(common)) {
            static const std::map<std::string, std::string> unsignedOps = {
                {"sdiv", "udiv"}, {"srem", "urem"}, {"shr", "lshr"}, {"ipow", "upow"},
                {"icmp_slt", "icmp_ult"}, {"icmp_sgt", "icmp_ugt"}, {"icmp_sle", "icmp_ule"}, {"icmp_sge", "icmp_uge"},
            };
            if (auto op = unsignedOps.find(root->op); op != unsignedOps.end()) root->op = op->second;
            if (!root->op.starts_with("icmp_")) root->inferredType = registry.findType(common);
        }
        const int line = node.line, column = node.column;
        node = *root;
        node.line = line; node.column = column;
        widenLiteral(node);
    };

    // "+"
    if (node.op == "+" || node.op == "add" || node.op == "fadd") {
        handlePlusOperator(root, leftType, rightType);
        finish();
        return;
    }

    // "-"
    if (node.op == "-" || node.op == "ptrdiff" || node.op == "sub" || node.op == "fsub") {
        auto ptr = std::dynamic_pointer_cast<GenericTypeNode>(leftType);
        if (ptr && ptr->baseName == "ptr") {
            if (!contexts.back().unsafeDepth)
                LogError("Pointer subtraction requires unsafe", node.shared_from_this());
            if (leftType->toString() != rightType->toString() || ptr->typeParameters.front()->toString() == "void")
                LogError("Pointer subtraction requires matching non-void pointer types", node.shared_from_this());
            auto element = ptr->typeParameters.front();
            auto record = registry.findStruct(element->toString());
            if (!isCScalar(element) && !(record && record->reprC))
                LogError("Pointer subtraction requires a C element type", node.shared_from_this());
            node.op = "ptrdiff";
            node.inferredType = registry.findType(sizeof(void*) == 8 ? "i64" : "i32");
            return;
        }
        handleMinusOperator(root, leftType, rightType);
        finish();
        return;
    }

    // "*"
    if (node.op == "*" || node.op == "mul" || node.op == "fmul") {
        handleMulOperator(root, leftType, rightType);
        finish();
        return;
    }

    // "/"
    if (node.op == "/" || node.op == "sdiv" || node.op == "udiv" || node.op == "fdiv") {
        handleDivOperator(root, leftType, rightType);
        finish();
        return;
    }

    // "%"
    if (node.op == "%" || node.op == "srem" || node.op == "urem" || node.op == "frem") {
        handleModOperator(root, leftType, rightType);
        finish();
        return;
    }

    // band, bor, xor, shl, shr
    if (node.op == "band" || node.op == "bor" || node.op == "xor" || node.op == "shl" || node.op == "shr" || node.op == "lshr") {
        handleBitwiseOperator(root, leftType, rightType);
        finish();
        return;
    }

    // "**"
    if (node.op == "**" || node.op == "ipow" || node.op == "upow" || node.op == "fpow") {
        handlePowOperator(root, leftType, rightType);
        finish();
        return;
    }

    auto getCmpOp = [](const std::string& op) -> std::string {
        if (op == "==" || op == "eq") return "eq";
        else if (op == "!=" || op == "ne") return "ne";
        else if (op == "<") return "slt";
        else if (op == ">") return "sgt";
        else if (op == "<=") return "sle";
        else if (op == ">=") return "sge";
        return "";
    };

    // Сравнение, уже опущенное в icmp_/fcmp_/strcmp_: аргументы вызова обходятся повторно, тип остаётся i1
    if (node.op.starts_with("icmp_") || node.op.starts_with("fcmp_") || node.op.starts_with("strcmp_")) {
        node.inferredType = registry.findType("i1");
        return;
    }

    // "==", "!=", "<", ">", "<=", ">="
    if (getCmpOp(node.op) != "") {
        handleCompareOperator(root, leftType, rightType);
        finish();
        return;
    }

    // and, or 
    if (node.op == "and" || node.op == "or") {
        handleLogicalOperator(root, leftType, rightType);
        finish();
        return;
    }
}

// Последнее звено strings.trim или user.describe: туда подставляется вызов
static std::shared_ptr<AccessExpression> lastAccessLink(const std::shared_ptr<AccessExpression>& access) {
    auto last = access;
    while (auto next = std::dynamic_pointer_cast<AccessExpression>(last->nextAccess)) last = next;
    return last;
}

static std::shared_ptr<CallNode> pipeCall(const std::shared_ptr<ASTNode>& calleeValue, const std::shared_ptr<ASTNode>& argument) {
    auto call = std::make_shared<CallNode>();
    call->calleeValue = calleeValue;
    call->arguments.push_back(argument);
    call->line = calleeValue->line;
    call->column = calleeValue->column;
    return call;
}

void TypeSymbolVisitor::lowerPipe(BinaryOpNode& node) {
    if (node.pipe) return;
    if (!node.left || !node.right)
        LogError("Pipe expects a value on the left and a function on the right", node.shared_from_this());

    // Обычный вызов сохраняет контекстную типизацию аргументов.
    // Для tap и _ тип входа нужен до проверки правой части.
    auto input = node.left;
    std::shared_ptr<TypeNode> sourceType;
    if (!node.pipeBinding.empty()) {
        node.left->accept(*this);
        sourceType = node.left->implicitCastTo ? node.left->implicitCastTo : node.left->inferredType;
        if (!sourceType || sourceType->toString() == "void")
            LogError("Pipe input must have a value", node.left);
        bool constant = false;
        auto origin = node.left;
        while (auto stage = std::dynamic_pointer_cast<BinaryOpNode>(origin)) {
            if (!stage->tap) break;
            origin = stage->left;
        }
        if (auto id = std::dynamic_pointer_cast<IdentifierNode>(origin)) {
            auto it = contexts.back().variables.find(id->name);
            if (it != contexts.back().variables.end())
                if (auto var = std::dynamic_pointer_cast<VariableAssignNode>(it->second))
                    constant = var->isConst;
        }
        constant = constant || !constantBehind(node.left).empty();
        auto var = std::make_shared<VariableAssignNode>(node.pipeBinding, constant, sourceType, node.left);
        var->inferredType = sourceType;
        contexts.back().variables[node.pipeBinding] = var;
        input = std::make_shared<IdentifierNode>(node.pipeBinding);
        input->line = node.left->line;
        input->column = node.left->column;
    }

    // x |> f()? : сначала вызвать f(x), потом развернуть result
    std::shared_ptr<ASTNode> core = node.right;
    std::vector<std::shared_ptr<UnaryOpNode>> unwraps;
    while (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(core)) {
        if (!isOpaque(*unary)) break; // x |> f()->i32: каст относится к ответу f
        unwraps.push_back(unary);
        core = unary->operand;
    }

    std::shared_ptr<ASTNode> applied;
    if (node.explicitInput) {
        applied = core;
    } else if (auto call = std::dynamic_pointer_cast<CallNode>(core)) {
        call->arguments.insert(call->arguments.begin(), input);
        applied = call;
    } else if (auto id = std::dynamic_pointer_cast<IdentifierNode>(core)) {
        auto call = std::make_shared<CallNode>(id->name, std::vector<std::shared_ptr<ASTNode>>{input});
        call->line = id->line;
        call->column = id->column;
        applied = call;
    } else if (std::dynamic_pointer_cast<LambdaNode>(core)) {
        applied = pipeCall(core, input);
    } else if (auto access = std::dynamic_pointer_cast<AccessExpression>(core)) {
        auto last = lastAccessLink(access);
        if (auto call = std::dynamic_pointer_cast<CallNode>(last->expression)) {
            call->arguments.insert(call->arguments.begin(), input);
            applied = access;
        } else if (auto id = std::dynamic_pointer_cast<IdentifierNode>(last->expression)) {
            auto call = std::make_shared<CallNode>(id->name, std::vector<std::shared_ptr<ASTNode>>{input});
            call->line = id->line;
            call->column = id->column;
            last->expression = call;
            if (last->baseName.empty()) last->baseName = id->name;
            applied = access;
        } else {
            applied = pipeCall(core, input);
        }
    } else {
        applied = pipeCall(core, input);
    }

    std::shared_ptr<ASTNode> lowered = applied;
    for (auto it = unwraps.rbegin(); it != unwraps.rend(); ++it) {
        (*it)->operand = lowered;
        lowered = *it;
    }

    auto savedCast = node.implicitCastTo;
    lowered->accept(*this);
    if (!node.pipeBinding.empty()) contexts.back().variables.erase(node.pipeBinding);
    if (node.tap && lowered->inferredType && lowered->inferredType->toString().starts_with("result<"))
        LogError("Tap cannot discard result<T>, handle it with '?'", node.right);
    node.pipe = lowered;
    node.inferredType = node.tap ? sourceType : (lowered->implicitCastTo ? lowered->implicitCastTo : lowered->inferredType);
    node.implicitCastTo = savedCast;
}

// x->T: операнд считается в своём типе и только потом приводится
void TypeSymbolVisitor::visitCast(UnaryOpNode& node) {
    auto& operand = node.operand;
    auto bin = std::dynamic_pointer_cast<BinaryOpNode>(operand);
    auto unary = std::dynamic_pointer_cast<UnaryOpNode>(operand);
    std::string from = operand->implicitCastTo || operand->inferredType ? resolveExprType(operand) : "";
    if (from.empty() && operand->inferredType) from = operand->inferredType->toString();

    const bool arithmetic = (bin && !bin->overload && bin->op != "|>" && bin->op != "ptrdiff") ||
                            (unary && !isOpaque(*unary) && unary->op != "nullcheck");
    if (arithmetic && getTypeRank(from) > 0) {
        const auto cast = operand->implicitCastTo;
        // (1 / 2)->f64 это 0.5: одни литералы считаются сразу в дробном типе
        const bool fraction = isFloatType(node.castType->toString()) && isLiteralExpression(operand);
        castNumbersInBinaryTree(operand, fraction ? node.castType->toString() : "auto");
        operand->implicitCastTo = cast;
        if (from == "i1") operand->inferredType = registry.findType("i1"); // У сравнений приведение оставляет тип операндов
    }

    auto source = operand->implicitCastTo ? operand->implicitCastTo : operand->inferredType;
    const std::string type = source ? source->toString() : "this value";
    if (unary && unary->op == "try" && type == "void") LogError("Cannot cast void after postfix '?'", node.shared_from_this());
    if (getTypeRank(type) == 0 && type != "char" && !enumTypeNames().count(type))
        LogError("Cannot cast " + type + " to " + node.castType->toString(), node.shared_from_this());
    checkCast(type, node.castType->toString(), node);
    node.inferredType = node.castType;
    checkCharCast(node);
}

void TypeSymbolVisitor::visit(UnaryOpNode& node) {
    node.operand->accept(*this);
    std::shared_ptr<TypeNode> operandType = node.operand->inferredType;

    if (node.op == "try") {
        auto source = std::dynamic_pointer_cast<GenericTypeNode>(operandType);
        if (!source || source->baseName != "result")
            LogError("Postfix '?' requires result<T>", node.shared_from_this());
        auto destination = std::dynamic_pointer_cast<GenericTypeNode>(contexts.back().returnType);
        if (!node.fallback && !node.errorBody && contexts.back().resultHandlerDepth == 0 &&
            (!destination || destination->baseName != "result" || contexts.back().currentFunctionName.empty()))
            LogError("Postfix '?' requires a function returning result<T>", node.shared_from_this());
        node.inferredType = source->typeParameters[0];
        if (node.inferredType->toString() == "void" && node.implicitCastTo)
            LogError("Cannot cast void after postfix '?'", node.shared_from_this());
        if (node.fallback) {
            if (node.inferredType->toString() == "void")
                LogError("result<void> cannot have a fallback value", node.shared_from_this());
            const auto type = node.inferredType->toString();
            if (type.starts_with("array<") || type.starts_with("map<")) {
                validateCollectionElements(node.inferredType, node.fallback, false);
                node.fallback->inferredType = node.inferredType;
            } else {
                node.fallback->accept(*this);
                checkConversion(node.fallback, type, "Fallback: ");
            }
        }
        if (node.errorBody) {
            if (contexts.back().currentFunctionName.empty())
                LogError("Local action handler outside of function", node.shared_from_this());
            if (contexts.back().variables.count("error"))
                LogError("Variable already defined: error, the local handler binds error itself; rename the variable", node.shared_from_this());
            const auto assigned = assignedFinals, maybe = maybeAssignedFinals;
            contexts.push_back(contexts.back());
            contexts.back().returnedValue = false;
            auto errorType = std::make_shared<GenericTypeNode>("result");
            errorType->typeParameters.push_back(std::make_shared<SimpleTypeNode>("void"));
            auto error = std::make_shared<VariableAssignNode>("error", true, errorType, nullptr);
            error->inferredType = errorType;
            contexts.back().variables["error"] = error;
            node.errorBody->accept(*this);
            const auto& last = node.errorBody->statements.back();
            if (!contexts.back().returnedValue && !std::dynamic_pointer_cast<BreakNode>(last) &&
                !std::dynamic_pointer_cast<ContinueNode>(last))
                LogError("Local action handler must end with return, break or continue", node.errorBody);
            contexts.pop_back();
            assignedFinals = assigned; maybeAssignedFinals = maybe;
        }
        checkCharCast(node);
        return;
    }

    if (node.op == "cast") {
        visitCast(node);
        return;
    }

    // char не число: сначала каст
    if (operandType && operandType->toString() == "char" && !node.operand->implicitCastTo)
        LogError("Unsupported operand type for unary operator: char, use ->i32", node.shared_from_this());

    // !f()? и -f()?: тип даёт значение внутри result, а каст, если он есть, уже применён к нему
    auto unwrapped = std::dynamic_pointer_cast<UnaryOpNode>(node.operand);
    if (unwrapped && isOpaque(*unwrapped) && (node.op == "!" || node.op == "-")) {
        if (unwrapped->implicitCastTo) operandType = unwrapped->implicitCastTo;
        const std::string type = operandType ? operandType->toString() : "";
        if (node.op == "!" ? type != "i1" : type == "i1" || !(isIntegerTypeName(type) || isFloatType(type)))
            LogError("Unsupported operand type for '" + node.op + "': " + type + (node.op == "!" ? ", only i1" : ", only numbers"), node.shared_from_this());
        node.op = node.op == "!" ? "not" : "neg";
        node.inferredType = operandType;
        return;
    }

    // Узел уже обходили и переименовали оператор, второй обход ничего не меняет
    if (node.op == "nullcheck")
    {
        node.inferredType = registry.findType("i1");
        return;
    }
    if (node.op == "neg" || node.op == "not")
    {
        node.inferredType = operandType;
        return;
    }

    if (node.op == "bnot")
    {
        // bnot 0->u64: тип это каст операнда, а не тип литерала
        if (node.operand->implicitCastTo) operandType = node.operand->implicitCastTo;
        // Голый литерал это i32, а не i1: bnot 0 это -1, а не логическое не
        else if (auto number = std::dynamic_pointer_cast<NumberNode>(node.operand); number && !number->isBoolLiteral && getTypeRank(operandType->toString()) < getTypeRank("i32")) {
            operandType = registry.findType("i32");
            number->implicitCastTo = operandType;
        }
        const std::string type = operandType ? operandType->toString() : "";
        if (!isIntegerTypeName(type))
            LogError("Unsupported operand type for 'bnot': " + type + ", only integers", node.shared_from_this());
        node.inferredType = operandType;
        return;
    }

    // ?r это r.ok. На остальных типах ?x появится вместе с nullable-типами
    if (node.op == "?")
    {
        auto generic = std::dynamic_pointer_cast<GenericTypeNode>(operandType);
        if (!generic || generic->baseName != "result") {
            LogError("Operator '?' is not implemented yet for " + (operandType ? operandType->toString() : std::string("this value")) + ", only for result<T>", node.shared_from_this());
            return;
        }
        node.op = "nullcheck";
        node.inferredType = registry.findType("i1");
        return;
    }
    else if (node.op == "!")
    {
        if (std::dynamic_pointer_cast<CallNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<BinaryOpNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<AccessExpression>(node.operand)) {}
        else if (std::dynamic_pointer_cast<IdentifierNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<LambdaNode>(node.operand)) {}
        else
        {
            LogError("Unsupported operand type for '!'", node.shared_from_this());
            return;
        }

        node.op = "not";
    }
    else if (node.op == "-")
    {
        if (std::dynamic_pointer_cast<CallNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<BinaryOpNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<AccessExpression>(node.operand)) {}
        else if (std::dynamic_pointer_cast<IdentifierNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<NumberNode>(node.operand)) {}
        else if (std::dynamic_pointer_cast<FloatNumberNode>(node.operand)) {}
        else
        {
            LogError("Unsupported operand type for '-'", node.shared_from_this());
            return;
        }

        node.op = "neg";
    }
    else
    {
        LogError("Unsupported unary operator: " + node.op, node.shared_from_this());
        return;
    }

    node.inferredType = operandType;
}

void TypeSymbolVisitor::visit(LambdaNode &node)
{
    if (node.lifted) { node.inferredType = functionTypeOf(*node.lifted); return; } // Уже вынесена

    // Тело-выражение это return этого выражения
    std::shared_ptr<ASTNode> body = node.body;
    if (!std::dynamic_pointer_cast<BlockNode>(body)) {
        std::shared_ptr<ASTNode> statement = body;
        if (node.returnType->toString() != "void") statement = std::make_shared<ReturnNode>(body);
        statement->line = node.line; statement->column = node.column;
        body = std::make_shared<BlockNode>(std::vector<std::shared_ptr<ASTNode>>{statement});
    }

    static int lambdas = 0;
    auto lifted = std::make_shared<FunctionNode>("lambda " + std::to_string(++lambdas), "", node.returnType, node.parameters, std::vector<std::string>{}, body);
    lifted->line = node.line; lifted->column = node.column;
    lifted->isLambda = true;
    lifted->library = node.library;
    lifted->trusted = node.trusted;

    // Захват по значению в момент создания, как у Java: внутри лямбды захваченное только читается.
    // Берём только упомянутое в тексте: spawn копирует захваченное целиком
    // Лямбда в значении поля структуры ничего не захватывает: соседние поля это не локальные переменные
    if (contexts.size() > 1 && !contexts.back().isStruct)
        for (const auto& [name, variable] : contexts.back().variables) {
            auto global = contexts[0].variables.find(name);
            if (global != contexts[0].variables.end() && global->second == variable) continue;
            if (!node.mentioned.count(name)) continue;
            readVariables.insert(variable);
            if (std::any_of(node.parameters.begin(), node.parameters.end(), [&](const auto& p) { return p.second == name; })) continue;
            auto type = variable->inferredType;
            if (auto declared = std::dynamic_pointer_cast<VariableAssignNode>(variable); declared && !type) type = declared->type;
            if (!type || type->toString() == "auto") continue;
            // У final без значения копировать нечего: внутри лямбды такое имя видно, но прочитать его нельзя
            auto final = std::dynamic_pointer_cast<VariableAssignNode>(variable);
            const bool unassigned = final && final->isDeferred && assignedFinals.count(variable.get()) == 0;
            (unassigned ? lifted->unassignedFinals : lifted->captures).push_back({type, name});
            if (final && final->isConst) lifted->constCaptures.insert(name);
        }
    node.lifted = lifted;
    declaredFunctions[lifted->name] = lifted;
    genericInstances.push_back(lifted); // Кодгену нужна как обычная функция верхнего уровня

    // Лямбда внутри @pure тоже @pure: её вызовут из чистой функции
    if (checkLabels("@pure")) lifted->labels.push_back("@pure");

    // Тело проверяется как функция верхнего уровня, как копия шаблона
    std::vector<Context> callerContexts(contexts.begin() + 1, contexts.end());
    contexts.resize(1);
    const int outerLoopDepth = loopDepth;
    const bool outerInMethod = insideMethod, outerIndexedString = lastAccessIndexedString;
    loopDepth = 0;
    insideMethod = false;
    analysis.capture(*lifted);
    lifted->accept(*this);
    loopDepth = outerLoopDepth;
    insideMethod = outerInMethod;
    lastAccessIndexedString = outerIndexedString;
    contexts.insert(contexts.end(), callerContexts.begin(), callerContexts.end());

    node.inferredType = functionTypeOf(*lifted);
}
