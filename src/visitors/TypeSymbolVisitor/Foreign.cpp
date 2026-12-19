#include "../headers/TypeSymbolVisitor.h"

bool TypeSymbolVisitor::checkFFI(CallNode& node) {
    const auto& op = node.callee;
    const bool layout = op == "sizeof" || op == "alignof";
    if (!layout && op != "addr" && op != "data" && op != "load" && op != "store" &&
        op != "ptrNull" && op != "ptrAdd" && op != "callback") return false;
    auto fail = [&](const std::string& msg) { LogError(op + ": " + msg, node.shared_from_this()); };
    auto pointer = [](std::shared_ptr<TypeNode> type) {
        auto ptr = std::make_shared<GenericTypeNode>("ptr");
        ptr->typeParameters.push_back(type);
        return ptr;
    };
    node.ffiBuiltin = op;
    if (layout) {
        if (!node.ffiType || !node.arguments.empty()) fail("expected a type");
        node.ffiType->accept(*this);
        auto object = registry.findStruct(node.ffiType->toString());
        if (!isCScalar(node.ffiType) && !(object && object->reprC)) fail("expected a C type or @repr(C) struct");
        node.inferredType = registry.findType(sizeof(void*) == 8 ? "u64" : "u32");
        return true;
    }
    if (!contexts.back().unsafeDepth) fail("requires unsafe");
    if ((op == "store" || op == "callback") && checkLabels("@pure")) fail("not allowed in a @pure function");
    if (node.arguments.size() != ((op == "store" || op == "ptrAdd") ? 2 : 1)) fail("invalid argument count");
    auto arg = node.arguments.front();
    arg->accept(*this);
    auto type = arg->inferredType;
    if (!type || arg->implicitCastTo) fail("expected a typed value without a cast");
    auto id = std::dynamic_pointer_cast<IdentifierNode>(arg);
    if (op == "callback") {
        auto f = id ? id->referencedFunction : nullptr;
        if (!f || !f->associated.empty() || !f->captures.empty() || f->isLambda || !f->body || f->name == "main")
            fail("expected a named MONOSCRIPT function without captures");
        if (f->returnType->toString() != "void" && !isCScalar(f->returnType)) fail("unsupported C return type");
        for (const auto& param : f->parameters) if (!isCScalar(param.first)) fail("unsupported C parameter");
        analysis.indirect(node, arg);
        node.inferredType = pointer(std::make_shared<SimpleTypeNode>("void"));
        return true;
    }
    auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type);
    if (op == "data" && type->toString() == "string") {
        // Borrow the string bytes, including for literals and const strings.
        node.inferredType = pointer(registry.findType("char"));
        return true;
    }
    if (op == "addr" || op == "data") {
        // A pure function must not hand C code a pointer into an object it was given
        checkPureAlias(arg);
        auto access = std::dynamic_pointer_cast<AccessExpression>(arg);
        auto base = access ? std::dynamic_pointer_cast<IdentifierNode>(access->expression) : id;
        if (base) {
            auto it = contexts.back().variables.find(base->name);
            if (it != contexts.back().variables.end())
                if (auto v = std::dynamic_pointer_cast<VariableAssignNode>(it->second); v && v->isConst)
                    fail("cannot borrow a constant for writing");
        }
        if (op == "data") {
            if (!generic || generic->baseName != "array" || generic->typeParameters.size() != 1 ||
                !isCScalar(generic->typeParameters.front())) fail("expected an array of C scalars");
            node.inferredType = pointer(generic->typeParameters.front());
        } else {
            auto object = registry.findStruct(type->toString());
            if ((!id && !access) || (!isCScalar(type) && !(object && object->reprC)))
                fail("expected a variable or field with C layout");
            if (access) {
                auto last = access;
                while (auto next = std::dynamic_pointer_cast<AccessExpression>(last->nextAccess)) last = next;
                if (std::dynamic_pointer_cast<CallNode>(last->expression) || access->lateField || lastAccessIndexedString || lastAccessResultField)
                    fail("expected writable storage");
            }
            node.inferredType = pointer(type);
        }
        return true;
    }
    if (!generic || generic->baseName != "ptr" || generic->typeParameters.size() != 1) fail("expected ptr<T>");
    node.ffiType = generic->typeParameters.front();
    if (op == "ptrNull") {
        node.inferredType = registry.findType("i1");
        return true;
    }
    auto record = registry.findStruct(node.ffiType->toString());
    if (!isCScalar(node.ffiType) && !(record && record->reprC)) fail("expected a pointer to a C type");
    if (op == "load") node.inferredType = node.ffiType;
    else {
        auto value = node.arguments[1];
        value->accept(*this);
        checkConversion(value, op == "store" ? node.ffiType->toString() : "i32", op + ": ");
        node.inferredType = op == "store" ? std::make_shared<SimpleTypeNode>("void") : type;
    }
    return true;
}
