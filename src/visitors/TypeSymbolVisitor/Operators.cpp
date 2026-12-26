#include "../headers/TypeSymbolVisitor.h"

// В какой вещественный тип считается операция: float с f64 это f64, целое с float это float
static std::string floatTypeOf(const std::string& left, const std::string& right) {
    return left == "f64" || right == "f64" ? "f64" : "float";
}

std::shared_ptr<ASTNode> toStringHandler(std::shared_ptr<ASTNode>& node, TypeSymbolVisitor& visitor)
{
    std::shared_ptr<CallNode> callNode;
    std::shared_ptr<TypeNode> type;

    if(node->implicitCastTo)
        type = node->implicitCastTo;
    else
        type = node->inferredType;

    if (type && type->toString() == "array<char>")
        return std::make_shared<CallNode>("toString_char_array", std::vector<std::shared_ptr<ASTNode>>{node});

    if (auto numberNode = std::dynamic_pointer_cast<NumberNode>(node)) {
        // Важен тип после каста: 65->char печатается как A, а 'a'->i32 как 97
        if(type->toString() == "char")
        {
            auto charType = std::make_shared<SimpleTypeNode>("char");
            auto literal = std::make_shared<NumberNode>(numberNode->value, charType);
            literal->isCharLiteral = true;
            literal->inferredType = charType;
            callNode = std::make_shared<CallNode>("toString_char", std::vector<std::shared_ptr<ASTNode>>{literal});
        }
        else if(numberNode->isBoolLiteral || (numberNode->implicitCastTo && type->toString() == "i1"))
            callNode = std::make_shared<CallNode>(
                "toString_bool",
                std::vector<std::shared_ptr<ASTNode>>{
                    std::make_shared<NumberNode>(numberNode->value, numberNode->inferredType)
                }
            );
        else
        {
            // Литерал печатаем как число: "n=" + 1 это n=1
            const std::string typeName = type->toString();
            const bool isLong = typeName == "i64" || typeName == "u32" || typeName == "u64"; // Литерал u64 не больше i64
            auto literalType = std::make_shared<SimpleTypeNode>(isLong ? "i64" : "i32");
            auto literal = std::make_shared<NumberNode>(numberNode->value, literalType);
            literal->inferredType = literalType; // Этот узел семантика не обходит, а кодген читает его тип
            callNode = std::make_shared<CallNode>(
                isLong ? "toString_long" : "toString_int",
                std::vector<std::shared_ptr<ASTNode>>{literal}
            );
        }
    } else if (auto floatNumberNode = std::dynamic_pointer_cast<FloatNumberNode>(node)) {
        auto literal = std::make_shared<FloatNumberNode>(floatNumberNode->value);
        literal->implicitCastTo = floatNumberNode->implicitCastTo;
        callNode = std::make_shared<CallNode>(
            type->toString() == "f64" ? "toString_f64" : "toString_float",
            std::vector<std::shared_ptr<ASTNode>>{literal}
        );
    } else if (auto charArrayNode = std::dynamic_pointer_cast<BlockNode>(node)) {
        if (!charArrayNode->statements.empty())
        {
            auto firstStatement = std::dynamic_pointer_cast<NumberNode>(charArrayNode->statements.front());
            if (firstStatement && firstStatement->isCharLiteral)
            {
                callNode = std::make_shared<CallNode>(
                    "toString_char_array",
                    std::vector<std::shared_ptr<ASTNode>>{charArrayNode}
                );
            }
        }
    } else if (std::dynamic_pointer_cast<BinaryOpNode>(node) || std::dynamic_pointer_cast<UnaryOpNode>(node)) {
        auto binary = std::dynamic_pointer_cast<BinaryOpNode>(node);
        auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node);
        const bool isBoolean = (unary && unary->op != "neg" && !isOpaque(*unary) && unary->op != "bnot") ||
            (binary && (binary->op.starts_with("icmp_") || binary->op.starts_with("fcmp_") ||
                        binary->op.starts_with("strcmp_") || binary->op == "and" || binary->op == "or"));

        std::string toStringMethod = "toString_int";
        const std::string typeName = type->toString();
        if (typeName == "char") toStringMethod = "toString_char";
        else if (isBoolean || typeName == "i1") toStringMethod = "toString_bool";
        else if (typeName == "float") toStringMethod = "toString_float";
        else if (typeName == "f64") toStringMethod = "toString_f64";
        else if (typeName == "i64") toStringMethod = "toString_long";
        // Любое без знака печатает toString_ulong: аргумент расширяется до u64 нулями, каст узла не трогаем
        else if (isUnsignedTypeName(typeName)) toStringMethod = "toString_ulong";
        else if (typeName != "i32") node->implicitCastTo = std::make_shared<SimpleTypeNode>("i32");

        callNode = std::make_shared<CallNode>(
            toStringMethod,
            std::vector<std::shared_ptr<ASTNode>>{node}
        );
    } else if (auto call = std::dynamic_pointer_cast<CallNode>(node)) {
        std::string toStringMethod;

        if (type->toString() == "char")
            toStringMethod = "toString_char";
        else if (type->toString() == "float")
            toStringMethod = "toString_float";
        else if (type->toString() == "f64")
            toStringMethod = "toString_f64";
        else if (type->toString() == "i1")
            toStringMethod = "toString_bool";
        else if (type->toString() == "i64")
            toStringMethod = "toString_long";
        else if (isUnsignedTypeName(type->toString()))
            toStringMethod = "toString_ulong";
        else
            toStringMethod = "toString_int";

        auto inner = std::make_shared<CallNode>(call->callee, call->arguments);
        inner->ffiType = call->ffiType; inner->ffiBuiltin = call->ffiBuiltin;
        inner->calleeValue = call->calleeValue; inner->functionValueType = call->functionValueType; inner->inferredType = call->inferredType; // table["k"](3)
        if (enumTypeNames().count(type->toString())) inner->implicitCastTo = std::make_shared<SimpleTypeNode>("i32"); // enum печатается числом
        callNode = std::make_shared<CallNode>(toStringMethod, std::vector<std::shared_ptr<ASTNode>>{inner});
    } else if (std::dynamic_pointer_cast<IdentifierNode>(node) || std::dynamic_pointer_cast<AccessExpression>(node)) {
        std::string toStringMethod;
        const std::string typeName = type->toString();

        if (typeName == "char")
            toStringMethod = "toString_char";
        else if (typeName == "float")
            toStringMethod = "toString_float";
        else if (typeName == "f64")
            toStringMethod = "toString_f64";
        else if (typeName == "i1")
            toStringMethod = "toString_bool";
        else if (typeName == "i64")
            toStringMethod = "toString_long";
        else if (isUnsignedTypeName(typeName))
            toStringMethod = "toString_ulong";
        else {
            toStringMethod = "toString_int";
            if (typeName != "i32") // i8 и i16 расширяем под параметр toString_int
                node->implicitCastTo = std::make_shared<SimpleTypeNode>("i32");
        }

        callNode = std::make_shared<CallNode>(
            toStringMethod,
            std::vector<std::shared_ptr<ASTNode>>{node}
        );
    }

    if (!callNode) 
        return node;

    return callNode;
}

// Над двумя i1 считаем как над числами: 1 + 1 это 2, а в самом i1 получился бы 0.
// Сравнения и логика остаются на i1
static std::shared_ptr<TypeNode> resultOfIntegerOperation(std::shared_ptr<BinaryOpNode>& node, const std::shared_ptr<TypeNode>& leftType, const std::shared_ptr<TypeNode>& rightType, Registry& registry) {
    if (leftType->toString() != "i1" || rightType->toString() != "i1") return leftType;

    auto leftLiteral = std::dynamic_pointer_cast<NumberNode>(node->left);
    auto rightLiteral = std::dynamic_pointer_cast<NumberNode>(node->right);

    // Только литералы: тип результата решит то, куда их присвоят, поэтому каста тут быть не должно. i8 b = 1 + 1 законно
    if (leftLiteral && rightLiteral) {
        auto i8Type = registry.findType("i8");
        leftLiteral->inferredType = i8Type;
        rightLiteral->inferredType = i8Type;
        return i8Type;
    }

    auto i32Type = registry.findType("i32");
    if (leftLiteral) leftLiteral->inferredType = i32Type;
    else node->left->implicitCastTo = i32Type;
    if (rightLiteral) rightLiteral->inferredType = i32Type;
    else node->right->implicitCastTo = i32Type;
    return i32Type;
}

void TypeSymbolVisitor::handlePlusOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();

    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    // string
    if (left == "string" || right == "string") {
        if (checkLabels("@strict") && !(left == "string" && right == "string"))
            LogError("Implicit type casting is not allowed for '+' in @strict mode: " + left + " and " + right, node->right->shared_from_this());

        // У объекта нет текста: без проверки ссылка ушла бы в scat как строка
        if ((left != "string" && left != "char" && getTypeRank(left) == 0) || (right != "string" && right != "char" && getTypeRank(right) == 0))
            LogError("Cannot join string with " + (left == "string" ? right : left), node->right->shared_from_this());
        
        // Операнды внутри выражения приводим друг к другу до превращения в строку
        if (left != "string") {
            if (std::dynamic_pointer_cast<BinaryOpNode>(node->left) || std::dynamic_pointer_cast<UnaryOpNode>(node->left))
                castNumbersInBinaryTree(node->left, "auto");
            node->left = toStringHandler(node->left, *this);
        }
        if (right != "string") {
            if (std::dynamic_pointer_cast<BinaryOpNode>(node->right) || std::dynamic_pointer_cast<UnaryOpNode>(node->right))
                castNumbersInBinaryTree(node->right, "auto");
            node->right = toStringHandler(node->right, *this);
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "scat", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType("string");
        return;
    }

    // float
    if (isFloatType(left) || isFloatType(right)) {
        if (checkLabels("@strict") && left != right) {
            bool leftImplicitFloat = node->left && node->left->implicitCastTo && node->left->implicitCastTo->toString() == floatTypeOf(left, right);
            bool rightImplicitFloat = node->right && node->right->implicitCastTo && node->right->implicitCastTo->toString() == floatTypeOf(left, right);
            if (leftImplicitFloat || rightImplicitFloat)
                LogError("Implicit te casting is not allowed for '+' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        }

        if (left != floatTypeOf(left, right)) {
            node->left->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        if (right != floatTypeOf(left, right)) {
            node->right->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "fadd", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType(floatTypeOf(left, right));
        return;
    }

    // int(i32, i64, i8, i1)
    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "add", node->right); node->implicitCastTo = cast; }
        node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
        return;
    }

    LogError("Unsupported operand types for '+': " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleMinusOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{

    std::string left = leftType->toString();
    std::string right = rightType->toString();

    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    // string
    if (left == "string" || right == "string") {
        LogError("Unsupported operand types for '-': " + left + " and " + right, node->right->shared_from_this());
        return;
    }

    // float
    if (isFloatType(left) || isFloatType(right)) {
        if (checkLabels("@strict") && left != right) {
            bool leftImplicitFloat = node->left && node->left->implicitCastTo && node->left->implicitCastTo->toString() == floatTypeOf(left, right);
            bool rightImplicitFloat = node->right && node->right->implicitCastTo && node->right->implicitCastTo->toString() == floatTypeOf(left, right);
            if (leftImplicitFloat || rightImplicitFloat)
                LogError("Implicit type casting is not allowed for '-' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        }

        if (left != floatTypeOf(left, right)) {
            node->left->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        if (right != floatTypeOf(left, right)) {
            node->right->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "fsub", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType(floatTypeOf(left, right));
        return;
    }

    // int(i32, i64, i8, i1)
    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "sub", node->right); node->implicitCastTo = cast; }
        node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
        return;
    }

    LogError("Unsupported operand types for '-': " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleMulOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();

    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    // string
    if (left == "string" || right == "string") {
        LogError("Unsupported operand types for '*': " + left + " and " + right, node->right->shared_from_this());
        return;
    }

    // float
    if (isFloatType(left) || isFloatType(right)) {
        if (checkLabels("@strict") && left != right) {
            bool leftImplicitFloat = node->left && node->left->implicitCastTo && node->left->implicitCastTo->toString() == floatTypeOf(left, right);
            bool rightImplicitFloat = node->right && node->right->implicitCastTo && node->right->implicitCastTo->toString() == floatTypeOf(left, right);
            if (leftImplicitFloat || rightImplicitFloat)
                LogError("Implicit type casting is not allowed for '*' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        }

        if (left != floatTypeOf(left, right)) {
            node->left->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        if (right != floatTypeOf(left, right)) {
            node->right->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "fmul", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType(floatTypeOf(left, right));
        return;
    }

    // int(i32, i64, i8, i1)
    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "mul", node->right); node->implicitCastTo = cast; }
        node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
        return;
    }

    LogError("Unsupported operand types for '*': " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleDivOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();
    
    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    if (left == "string" || right == "string") {
        LogError("Unsupported operand types for '/': " + left + " and " + right, node->right->shared_from_this());
        return;
    }

    if (isFloatType(left) || isFloatType(right)) {
        if (checkLabels("@strict") && left != right) {
            bool leftImplicitFloat = node->left && node->left->implicitCastTo && node->left->implicitCastTo->toString() == floatTypeOf(left, right);
            bool rightImplicitFloat = node->right && node->right->implicitCastTo && node->right->implicitCastTo->toString() == floatTypeOf(left, right);
            if (leftImplicitFloat || rightImplicitFloat)
                LogError("Implicit type casting is not allowed for '/' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        }

        if (left != floatTypeOf(left, right)) {
            node->left->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        if (right != floatTypeOf(left, right)) {
            node->right->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "fdiv", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType(floatTypeOf(left, right));
        return;
    }

    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "sdiv", node->right); node->implicitCastTo = cast; }
        node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
        return;
    }

    LogError("Unsupported operand types for '/': " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleModOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();

    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    if (left == "string" || right == "string") {
        LogError("Unsupported operand types for '%': " + left + " and " + right, node->right->shared_from_this());
        return;
    }

    if (isFloatType(left) || isFloatType(right)) {
        if (checkLabels("@strict") && left != right) {
            bool leftImplicitFloat = node->left && node->left->implicitCastTo && node->left->implicitCastTo->toString() == floatTypeOf(left, right);
            bool rightImplicitFloat = node->right && node->right->implicitCastTo && node->right->implicitCastTo->toString() == floatTypeOf(left, right);
            if (leftImplicitFloat || rightImplicitFloat)
                LogError("Implicit type casting is not allowed for '%' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        }

        if (left != floatTypeOf(left, right)) {
            node->left->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        if (right != floatTypeOf(left, right)) {
            node->right->implicitCastTo = registry.findType(floatTypeOf(left, right));
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "frem", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType(floatTypeOf(left, right));
        return;
    }

    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "srem", node->right); node->implicitCastTo = cast; }
        node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
        return;
    }

    LogError("Unsupported operand types for '%': " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleBitwiseOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    const std::string left = leftType->toString();
    const std::string right = rightType->toString();
    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    // Биты есть только у целых: float и char сначала кастуют
    if (!isIntType(left) || !isIntType(right)) {
        LogError("Unsupported operand types for '" + node->op + "': " + left + " and " + right + ", only integers", node->right->shared_from_this());
        return;
    }
    node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
}

void TypeSymbolVisitor::handlePowOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();

    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    // Как у %: float в любом операнде делает степень дробной
    if (isFloatType(left) || isFloatType(right)) {
        const std::string type = floatTypeOf(left, right);
        if (checkLabels("@strict") && left != right)
            LogError("Implicit type casting is not allowed for '**' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        if (left != type) node->left->implicitCastTo = registry.findType(type);
        if (right != type) node->right->implicitCastTo = registry.findType(type);
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "fpow", node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType(type);
        return;
    }

    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "ipow", node->right); node->implicitCastTo = cast; }
        node->inferredType = resultOfIntegerOperation(node, leftType, rightType, registry);
        return;
    }

    LogError("Unsupported operand types for '**': " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleCompareOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();

    auto isIntType = [](const std::string& t) {
        return isIntegerTypeName(t);
    };

    // IR-операции по node->op
    std::string cmpOp;
    if (node->op == "==" || node->op == "eq") cmpOp = "eq";
    else if (node->op == "!=" || node->op == "ne") cmpOp = "ne";
    else if (node->op == "<") cmpOp = "slt";
    else if (node->op == ">") cmpOp = "sgt";
    else if (node->op == "<=") cmpOp = "sle";
    else if (node->op == ">") cmpOp = "sgt";
    else if (node->op == ">=") cmpOp = "sge";
    else cmpOp = ""; // неизвестный оператор

    if (cmpOp.empty()) {
        LogError("Unknown comparison operator: " + node->op, node->right->shared_from_this());
        return;
    }

    // Значения одного enum только равны или не равны: порядок у них не задан
    if (enumTypeNames().count(left) || enumTypeNames().count(right)) {
        if (left != right || (cmpOp != "eq" && cmpOp != "ne"))
            LogError("Unsupported operand types for comparison: " + left + " and " + right + ", enum values only support == and !=", node->right->shared_from_this());
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "icmp_" + cmpOp, node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType("i1");
        return;
    }

    // char сравнивается как байт без знака, поэтому через i32
    if (left == "char" && right == "char") {
        auto i32Type = registry.findType("i32");
        node->left->implicitCastTo = i32Type;
        node->right->implicitCastTo = i32Type;
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "icmp_" + cmpOp, node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType("i1");
        return;
    }

    // string
    if (left == "string" || right == "string") {
        if ((left != "string" && getTypeRank(left) == 0) || (right != "string" && getTypeRank(right) == 0))
            LogError("Unsupported operand types for comparison: " + left + " and " + right, node->right->shared_from_this());

        // Число сравнивается со строкой как текст, тем же способом, что и в склейке
        if (left != "string") {
            node->left = toStringHandler(node->left, *this);
            node->left->accept(*this);
        }
        if (right != "string") {
            node->right = toStringHandler(node->right, *this);
            node->right->accept(*this);
        }
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "strcmp_" + cmpOp, node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType("i1");
        return;
    }

    // float
    if (isFloatType(left) || isFloatType(right)) {
        if (checkLabels("@strict") && left != right) {
            bool leftImplicitFloat = node->left && node->left->implicitCastTo && node->left->implicitCastTo->toString() == floatTypeOf(left, right);
            bool rightImplicitFloat = node->right && node->right->implicitCastTo && node->right->implicitCastTo->toString() == floatTypeOf(left, right);
            if (leftImplicitFloat || rightImplicitFloat)
                LogError("Implicit type casting is not allowed for '" + node->op + "' in @strict mode: " + left + " and " + right, node->right->shared_from_this());
        }

        if (left != floatTypeOf(left, right)) node->left->implicitCastTo = registry.findType(floatTypeOf(left, right));
        if (right != floatTypeOf(left, right)) node->right->implicitCastTo = registry.findType(floatTypeOf(left, right));
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "fcmp_" + cmpOp, node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType("i1");
        return;
    }

    // int(i32, i64, i8, i1)
    if (isIntType(left) && isIntType(right)) {
        { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, "icmp_" + cmpOp, node->right); node->implicitCastTo = cast; }
        node->inferredType = registry.findType("i1");
        return;
    }

    LogError("Unsupported operand types for comparison: " + left + " and " + right, node->right->shared_from_this());
}

void TypeSymbolVisitor::handleLogicalOperator(std::shared_ptr<BinaryOpNode>& node, std::shared_ptr<TypeNode> leftType, std::shared_ptr<TypeNode> rightType)
{
    std::string left = leftType->toString();
    std::string right = rightType->toString();

    if (left != "i1" || right != "i1") {
        LogError("Logical operators require boolean operands, got: " + left + " and " + right, node->right->shared_from_this());
        return;
    }

    // and, or
    std::string op = node->op;
    if (op == "and") op = "and";
    else if (op == "or") op = "or";
    else {
        LogError("Unknown logical operator: " + node->op, node->right->shared_from_this());
        return;
    }

    { auto cast = node->implicitCastTo; node = std::make_shared<BinaryOpNode>(node->left, op, node->right); node->implicitCastTo = cast; }
    node->inferredType = registry.findType("i1");
    node->implicitCastTo = registry.findType("i1");
}
