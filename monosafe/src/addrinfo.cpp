#include "addrinfo.h"

namespace monosafe {
void children(const Node& n, const std::function<void(const Node&)>& visit) {
    auto go = [&](const Node& child) { if (child) visit(child); };
    if (auto c = dynamic_cast<CallNode*>(n.get())) {
        go(c->calleeValue);
        for (auto& arg : c->arguments) go(arg);
    } else if (auto b = dynamic_cast<BinaryOpNode*>(n.get())) { go(b->left); go(b->right); go(b->pipe); }
    else if (auto u = dynamic_cast<UnaryOpNode*>(n.get())) { go(u->operand); go(u->fallback); go(u->errorBody); }
    else if (auto a = dynamic_cast<AccessExpression*>(n.get())) { go(a->expression); go(a->nextAccess); }
    else if (auto kv = dynamic_cast<KeyValueNode*>(n.get())) { go(kv->key); go(kv->value); }
    else if (auto block = dynamic_cast<BlockNode*>(n.get())) { for (auto& s : block->statements) go(s); }
    else if (auto v = dynamic_cast<VariableAssignNode*>(n.get())) go(v->expression);
    else if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) go(v->expression);
    else if (auto m = dynamic_cast<ReassignMemberNode*>(n.get())) { go(m->accessExpression); go(m->expression); }
    else if (auto r = dynamic_cast<ReturnNode*>(n.get())) go(r->expression);
    else if (auto i = dynamic_cast<IfNode*>(n.get())) { go(i->condition); go(i->thenBlock); go(i->elseBlock); }
    else if (auto f = dynamic_cast<ForNode*>(n.get())) { go(f->iterable); go(f->body); }
    else if (auto w = dynamic_cast<WhileNode*>(n.get())) { go(w->condition); go(w->body); }
    else if (auto t = dynamic_cast<AttemptNode*>(n.get())) {
        go(t->body); go(t->panicBody); go(t->errorBody); go(t->finallyBody);
    } else if (auto l = dynamic_cast<LambdaNode*>(n.get())) {
        go(l->body);
        if (l->lifted) go(l->lifted->body);
    }
}

static std::string symbolOf(const CallNode& c, const std::map<std::string,std::string>& external) {
    auto it = external.find(c.callee);
    return it == external.end() ? "" : it->second;
}

bool callsC(const Node& n, const std::map<std::string,std::string>& external, const std::string& symbol) {
    if (!n) return false;
    if (auto c = dynamic_cast<CallNode*>(n.get()); c && symbolOf(*c,external)==symbol) return true;
    bool found = false;
    children(n,[&](const Node& child) { found = found || callsC(child,external,symbol); });
    return found;
}

std::string fieldOf(const Node& n) {
    auto access = dynamic_cast<AccessExpression*>(n.get());
    if (!access || access->notation!="." || identifier(access->expression).empty()) return "";
    auto field = dynamic_cast<AccessExpression*>(access->nextAccess.get());
    if (!field || field->nextAccess || identifier(field->expression).empty()) return "";
    return identifier(access->expression) + "." + identifier(field->expression);
}

namespace {
struct Finder {
    const std::map<std::string,std::string>& external;
    AddressList list;
    struct Assignment { std::string name, type; Node value; bool declared; };
    std::vector<Assignment> assignments;
    unsigned queries = 0;
    bool looped = false;

    void collect(const Node& n, bool loop) {
        if (auto v = dynamic_cast<VariableAssignNode*>(n.get()))
            assignments.push_back({v->name,v->type ? v->type->toString() : "",v->expression,true});
        if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) assignments.push_back({v->name,"",v->expression,false});
        if (auto f = dynamic_cast<ForNode*>(n.get())) assignments.push_back({f->varName,"",nullptr,true});
        if (auto c = dynamic_cast<CallNode*>(n.get()); c && symbolOf(*c,external)=="getaddrinfo") {
            ++queries;
            looped = looped || loop;
            list.query = c;
        }
        // Второй вызов в цикле перезаписал бы голову, а узлы первого списка остались бы в переменных
        loop = loop || dynamic_cast<ForNode*>(n.get()) || dynamic_cast<WhileNode*>(n.get()) || dynamic_cast<LambdaNode*>(n.get());
        children(n,[&](const Node& child) { collect(child,loop); });
    }

    bool tracked(const std::string& name) const { return list.nodes.contains(name) || list.entries.contains(name); }
    bool isNext(const Node& n) const {
        auto field = fieldOf(n);
        auto dot = field.find('.');
        return dot!=std::string::npos && list.entries.contains(field.substr(0,dot)) && field.substr(dot+1)==list.next;
    }
    bool isNode(const Node& n) const {
        return dynamic_cast<NullNode*>(n.get()) || list.nodes.contains(identifier(n)) || isNext(n);
    }
    bool isEntry(const Node& n) const {
        auto c = callOf(n);
        return c && c->ffiBuiltin=="load" && c->arguments.size()==1 && list.nodes.contains(identifier(c->arguments[0]));
    }

    // Узлы можно только читать, сравнивать с null и освобождать. Всё остальное (отдать функции, взять адрес,
    // сохранить в поле, захватить лямбдой) могло бы освободить или подменить список незаметно для нас
    bool allowed(const Node& n) const {
        if (!n) return true;
        if (auto id = dynamic_cast<IdentifierNode*>(n.get())) return !tracked(id->name);
        if (auto v = dynamic_cast<VariableAssignNode*>(n.get())) return tracked(v->name) || allowed(v->expression);
        if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) return tracked(v->name) || allowed(v->expression);
        if (auto m = dynamic_cast<ReassignMemberNode*>(n.get()))
            return !tracked(fieldOf(m->accessExpression).substr(0,fieldOf(m->accessExpression).find('.'))) &&
                   allowed(m->accessExpression) && allowed(m->expression);
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            auto symbol = symbolOf(*c,external);
            for (size_t i=0; i<c->arguments.size(); ++i) {
                auto& arg = c->arguments[i];
                if (c==list.query && i==3) continue;
                if ((c->ffiBuiltin=="load" || c->ffiBuiltin=="ptrNull" || symbol=="freeaddrinfo") &&
                    list.nodes.contains(identifier(arg))) continue;
                if (c->ffiBuiltin=="ptrNull" && isNext(arg)) continue;
                if (c->ffiBuiltin=="addr" && !fieldOf(arg).empty() &&
                    tracked(fieldOf(arg).substr(0,fieldOf(arg).find('.')))) return false;
                if (!allowed(arg)) return false;
            }
            return allowed(c->calleeValue);
        }
        if (auto a = dynamic_cast<AccessExpression*>(n.get())) {
            if (isNext(n)) return false;
            if (auto field = fieldOf(n); !field.empty() && list.entries.contains(field.substr(0,field.find('.')))) return true;
            if (!allowed(a->expression)) return false;
            // Имя поля это не переменная, даже если совпало
            for (auto link = a; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if ((link->notation=="[]" || identifier(next->expression).empty()) && !allowed(next->expression)) return false;
            return true;
        }
        bool ok = true;
        children(n,[&](const Node& child) { ok = ok && allowed(child); });
        return ok;
    }
};
}

std::optional<AddressList> findAddressList(const FunctionNode& fn, const std::map<std::string,std::string>& external,
                                           const Layouts& layouts, bool windows) {
    Finder f{external};
    if (!fn.body) return {};
    f.collect(fn.body,false);
    if (f.queries!=1 || f.looped || f.list.query->arguments.size()!=4) return {};
    auto& list = f.list;
    auto output = callOf(list.query->arguments[3]);
    if (!output || output->ffiBuiltin!="addr" || output->arguments.size()!=1) return {};
    list.head = identifier(output->arguments[0]);

    // Структуру описал пользователь: верим ей, только если нужные поля стоят там же, где у struct addrinfo
    std::string pointer, record;
    for (auto& a : f.assignments) if (a.name==list.head) pointer = a.type;
    if (list.head.empty() || !pointer.starts_with("ptr<")) return {};
    record = pointer.substr(4,pointer.size()-5);
    auto layout = layouts.find(record);
    if (layout == layouts.end()) return {};
    for (auto& field : layout->second) {
        const bool isPointer = field.type.starts_with("ptr<");
        if (field.count) continue;
        if (field.offset==16 && field.width==(windows ? 8u : 4u) && isIntegerTypeName(field.type)) {
            list.length = field.name;
            list.lengthWidth = field.width*8;
        }
        if (field.offset==(windows ? 32u : 24u) && isPointer) list.address = field.name;
        if (field.offset==40 && field.type==pointer) list.next = field.name;
    }
    if (list.length.empty() || list.address.empty() || list.next.empty()) return {};

    for (auto& a : f.assignments) if (a.declared) {
        if (a.type==pointer) list.nodes.insert(a.name);
        if (a.type==record) list.entries.insert(a.name);
    }
    auto drop = [&](const std::string& name) { return list.nodes.erase(name) + list.entries.erase(name) > 0; };
    for (auto& [_,name] : fn.parameters) drop(name);
    for (auto& [_,name] : fn.captures) drop(name);
    for (bool changed = true; changed;) {
        changed = false;
        for (auto& a : f.assignments) {
            bool wrongType = a.declared && a.type!=pointer && a.type!=record;
            if (list.nodes.contains(a.name) && (wrongType || a.type==record || !a.value || !f.isNode(a.value))) changed |= drop(a.name);
            if (list.entries.contains(a.name) && (wrongType || a.type==pointer || !a.value || !f.isEntry(a.value))) changed |= drop(a.name);
        }
    }
    unsigned heads = 0;
    for (auto& a : f.assignments) if (a.name==list.head) ++heads;
    if (heads!=1 || !list.nodes.contains(list.head) || !f.allowed(fn.body)) return {};
    return list;
}
}
