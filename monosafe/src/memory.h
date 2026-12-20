#pragma once
#include "AST.h"
#include <z3++.h>
#include <optional>
#include <algorithm>

namespace monosafe {
using Node = std::shared_ptr<ASTNode>;
using Value = std::optional<z3::expr>;
using Scalars = std::map<std::string,z3::expr>;

inline std::string typeOf(const Node& n) {
    if (!n) return "";
    auto t = n->implicitCastTo ? n->implicitCastTo : n->inferredType;
    return t ? t->toString() : "";
}
inline std::string identifier(const Node& n) {
    auto id = dynamic_cast<IdentifierNode*>(n.get());
    return id ? id->name : "";
}
inline const CallNode* callOf(const Node& n) {
    if (auto access = dynamic_cast<AccessExpression*>(n.get()); access && !access->nextAccess)
        return dynamic_cast<CallNode*>(access->expression.get());
    return dynamic_cast<CallNode*>(n.get());
}
inline unsigned scalarSize(const std::string& t) {
    if (isIntegerTypeName(t)) return std::max(1,integerWidth(t)/8);
    if (t == "char") return 1;
    if (t == "float") return 4;
    if (t == "f64") return 8;
    if (t.starts_with("ptr<")) return sizeof(void*);
    return 0;
}
inline unsigned stride(const std::string& t) {
    if (t == "string") return 1;
    if (!t.starts_with("array<")) return 0;
    return scalarSize(t.substr(6,t.size()-7));
}
struct Shape {
    unsigned id, width;
    z3::expr length;
    Value capacity;
    bool string, parameter;
};
struct Pointer {
    unsigned id, width;
    z3::expr offset, bytes, present;
    bool heap, readOnly, freed, parameter;
};
struct Env {
    Scalars vars;
    std::map<std::string,Shape> buffers;
    std::map<std::string,Pointer> pointers;
    void forget(const std::string& name) {
        vars.erase(name);
        buffers.erase(name);
        std::erase_if(buffers,[&](const auto& item){ return item.first.starts_with(name + "."); });
        pointers.erase(name);
    }
    void invalidate() {
        std::erase_if(buffers, [](const auto& e){ return !e.second.string; });
        pointers.clear();
    }
    void mutate(const Shape& shape) {
        // Two distinct parameters can still be references to the same array.
        std::erase_if(buffers, [&](auto& e) {
            return shape.parameter && e.second.parameter && !e.second.string && e.second.id != shape.id;
        });
        std::erase_if(pointers, [&](auto& e) {
            return e.second.id == shape.id || (shape.parameter && e.second.parameter);
        });
        for (auto& [name,b] : buffers) if (b.id == shape.id) b = shape;
    }
    void join(const Env& other, const Value& condition = std::nullopt);
};
using Eval = std::function<Value(const Node&)>;
using Check = std::function<void(const std::string&,Value,bool)>;
class Memory {
    z3::context& ctx;
    unsigned serial = 0;
    z3::expr zero() const { return ctx.bv_val(0,64); }
public:
    explicit Memory(z3::context& ctx): ctx(ctx) {}
    Shape parameter(const std::string& name, const std::string& type, z3::expr& path);
    void ensureShape(const Node& n, Env& env, z3::expr& path);
    std::optional<Shape> shape(const Node& n, const Env& env, const Eval& eval, const std::string& declared = {});
    std::optional<Pointer> pointer(const Node& n, const Env& env, const Eval& eval);
    std::optional<Pointer> allocation(const CallNode& call, const Eval& eval);
    void arrayOp(const CallNode& call, Env& env, const Eval& eval, const Check& check);
    bool nativeOp(const CallNode& call, const std::string& name, Env& env, const Eval& eval, const Check& check);
};
}
