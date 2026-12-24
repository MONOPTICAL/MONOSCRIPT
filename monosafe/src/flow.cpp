#include "flow.h"
#include "datalog.h"
#include <queue>

namespace monosafe {
#ifndef MS_SOUFFLE
// Small worklist implementation for installations without the Souffle compiler.
void solveFlow(Facts& f) {
    std::map<int,std::vector<int>> successors;
    for (auto [a,b] : f.edge) successors[a].push_back(b);
    std::queue<int> work;
    for (int n : f.entry) work.push(n);
    while (!work.empty()) {
        int n = work.front(); work.pop();
        if (f.reach.insert(n).second)
            for (int next : successors[n]) work.push(next);
    }
    std::map<int,int> owner(f.owner.begin(), f.owner.end());
    for (auto [site,target] : f.invoke)
        if (f.reach.count(site)) f.calls.emplace(owner.at(site), target);
    for (auto [origin,v] : f.write) {
        if (!f.reach.count(origin)) continue;
        for (auto it = f.inside.lower_bound({origin,0}); it != f.inside.end() && it->first == origin; ++it)
            f.changed.emplace(it->second,v);
        std::set<int> seen;
        for (int n : successors[origin]) work.push(n);
        while (!work.empty()) {
            int n = work.front(); work.pop();
            if (!seen.insert(n).second) continue;
            if (f.read.count({n,v})) f.depends.emplace(n,origin);
            if (!f.write.count({n,v}))
                for (int next : successors[n]) work.push(next);
        }
    }
}
#endif

std::vector<const VariableAssignNode*> defaults(const StructNode& record) {
    std::vector<const VariableAssignNode*> found;
    if (auto body = dynamic_cast<BlockNode*>(record.body.get()))
        for (auto& member : body->statements)
            if (auto field = dynamic_cast<VariableAssignNode*>(member.get()); field && !field->isLate) found.push_back(field);
    return found;
}

std::string constructed(const CallNode& call, const Structs& structs) {
    if (call.functionValueType || call.calleeValue) return "";
    auto type = call.callee;
    if (call.makeElementType) type = call.makeElementType->toString();
    else if (type=="resize" && !call.arguments.empty() && call.arguments[0]->inferredType) {
        type = call.arguments[0]->inferredType->toString();
        type = type.starts_with("array<") ? type.substr(6,type.size()-7) : "";
    }
    return structs.contains(type) ? type : "";
}

const FunctionNode* initOf(const StructNode& record, const std::string& chosen) {
    if (auto body = dynamic_cast<BlockNode*>(record.body.get()))
        for (auto& member : body->statements)
            if (auto fn = dynamic_cast<FunctionNode*>(member.get()))
                if (chosen.empty() ? (fn->name=="init" || fn->name.starts_with("init(")) && fn->parameters.size()==1 : fn->name==chosen) return fn;
    return nullptr;
}

namespace {
using Node = std::shared_ptr<ASTNode>;
struct Graph {
    const Structs& structs;
    Facts facts;
    std::vector<const ASTNode*> nodes{nullptr};
    std::map<std::string,int> functions, names;
    std::vector<int> loops;
    int owner = 0;
    std::map<std::pair<std::string,std::string>,int> methods;
    std::map<const FunctionNode*,int> entries;
    std::map<int,const CallNode*> guarded;
    std::set<int> open;
    using Slot = std::pair<int,std::string>;
    struct Binding {
        std::set<int> targets;
        std::set<Slot> sources;
        bool unknown = false;
    };
    std::map<Slot, Binding> bindings;
    struct Invocation { int site; Slot slot; const CallNode* call; };
    std::vector<Invocation> indirect;

    void bind(const Slot& slot, const Node& arg) {
        auto& binding = bindings[slot];
        const FunctionNode* fn = nullptr;
        if (auto lambda = dynamic_cast<LambdaNode*>(arg.get())) fn = lambda->lifted.get();
        if (auto id = dynamic_cast<IdentifierNode*>(arg.get())) {
            if (!id->referencedFunction) {
                binding.sources.emplace(owner,id->name);
                return;
            }
            fn = id->referencedFunction.get();
        }
        if (fn && functions.contains(fn->name) && nodes[functions.at(fn->name)]==fn)
            binding.targets.insert(functions.at(fn->name));
        else binding.unknown = true;
    }

    void invoke(int site, int target, const std::vector<Node>& arguments, size_t offset = 0) {
        facts.invoke.emplace(site,target);
        auto fn = static_cast<const FunctionNode*>(nodes[target]);
        for (size_t i=offset; i<fn->parameters.size(); ++i) {
            auto& [type,name] = fn->parameters[i];
            if (!type->toString().starts_with("func<")) continue;
            Node arg = i-offset<arguments.size() ? arguments[i-offset] : nullptr;
            bind({target,name},arg);
            if (auto id = dynamic_cast<IdentifierNode*>(arg.get()); id && id->referencedFunction && guarded.contains(target)) ++caughtNames[id->referencedFunction.get()];
            if (guarded.contains(target))
                if (auto lambda = dynamic_cast<LambdaNode*>(arg.get()); lambda && lambda->lifted)
                    caught.insert(lambda->lifted.get());
        }
    }

    // Propagate actual arguments through forwarding and recursive calls.
    // An unbound source must keep the invocation open even if another
    // caller supplied a concrete target.
    void resolveCallbacks(Flow& out) {
        for (auto& [slot,b] : bindings)
            if (open.contains(slot.first)) b.unknown = true;
        bool changed;
        do {
            changed = false;
            for (auto& [slot,b] : bindings) for (auto& source : b.sources) {
                auto it = bindings.find(source);
                if (it == bindings.end()) { b.unknown = true; continue; }
                auto before = b.targets.size();
                b.targets.insert(it->second.targets.begin(),it->second.targets.end());
                changed |= before!=b.targets.size();
            }
        } while (changed);
        do {
            changed = false;
            for (auto& [slot,b] : bindings) if (!b.unknown) {
                for (auto& source : b.sources) {
                    auto& src = bindings.at(source);
                    if (src.unknown || src.targets.empty()) {
                        b.unknown = changed = true;
                        break;
                    }
                }
            }
        } while (changed);
        for (auto& use : indirect) {
            auto& b = bindings[use.slot];
            for (int entry : b.targets) {
                facts.invoke.emplace(use.site,entry);
                if (!b.unknown)
                    out.callbacks[use.call].push_back(static_cast<const FunctionNode*>(nodes[entry]));
            }
        }
    }
    std::set<const FunctionNode*> caught;
    std::map<const FunctionNode*,int> mentioned, caughtNames; // Сколько раз функцию назвали по имени и сколько из них для assert_panics

    // Recognize a callback invoked only in a guarded block, as in
    // mono.tests.assert_panics. A matching name alone is insufficient.
    void registerGuard(int entry, const FunctionNode& fn) {
        if (fn.parameters.size()!=1 || fn.parameters[0].first->toString()!="func<void>") return;
        auto body = dynamic_cast<BlockNode*>(fn.body.get());
        if (!body || body->statements.empty() || body->statements.size()>2) return;
        if (body->statements.size()==2) {
            auto fail = dynamic_cast<CallNode*>(body->statements.back().get());
            if (!fail || fail->callee!="panic" || fail->arguments.size()!=1 ||
                !dynamic_cast<StringNode*>(fail->arguments.front().get())) return;
        }
        auto guard = dynamic_cast<AttemptNode*>(body->statements.front().get());
        if (!guard || !guard->panicBody || guard->errorBody || guard->finallyBody ||
            guard->body->statements.size()!=1 || guard->panicBody->statements.size()!=1) return;
        auto ret = dynamic_cast<ReturnNode*>(guard->panicBody->statements.front().get());
        auto invoke = dynamic_cast<CallNode*>(guard->body->statements.front().get());
        if (ret && dynamic_cast<NullNode*>(ret->expression.get()) && invoke && invoke->functionValueType &&
            invoke->callee==fn.parameters[0].second && invoke->arguments.empty())
            guarded.emplace(entry,invoke);
    }

    int id(const ASTNode* n) {
        nodes.push_back(n);
        int i = static_cast<int>(nodes.size()-1);
        facts.owner.emplace(i,owner);
        for (int loop : loops) facts.inside.emplace(i,loop);
        return i;
    }
    int variable(const std::string& name) {
        return names.emplace(name, names.size()+1).first->second;
    }

    // a + b у структуры и P(...) это тоже вызовы методов
    void method(int site, const FunctionNode& fn, const std::vector<Node>& arguments, bool fresh) {
        if (auto it = entries.find(&fn); it != entries.end()) invoke(site,it->second,arguments,1);
        if (mutates(fn,fresh)) facts.write.emplace(site,0);
    }
    void construct(int site, const std::string& type, const std::string& init, const std::vector<Node>& arguments) {
        for (auto field : defaults(*structs.at(type))) {
            auto t = field->type ? field->type->toString() : "";
            if (field->expression) expression(site,field->expression);
            else if (structs.contains(t)) construct(site,t,"",{});
        }
        if (auto fn = initOf(*structs.at(type),init)) method(site,*fn,arguments,true);
    }

    void expression(int site, const Node& n) {
        if (auto ident = dynamic_cast<IdentifierNode*>(n.get())) {
            facts.read.emplace(site, variable(ident->name));
            if (ident->referencedFunction) ++mentioned[ident->referencedFunction.get()];
            if (ident->referencedFunction && functions.contains(ident->referencedFunction->name))
                open.insert(functions.at(ident->referencedFunction->name));
        } else if (auto b = dynamic_cast<BinaryOpNode*>(n.get())) {
            expression(site,b->left);
            expression(site,b->pipe ? b->pipe : b->right);
            if (b->overload) method(site,*b->overload,{b->right},false);
        } else if (auto u = dynamic_cast<UnaryOpNode*>(n.get())) {
            expression(site,u->operand);
            expression(site,u->fallback);
            if (u->errorBody) {
                if (int handler = build(u->errorBody,0)) facts.edge.emplace(site,handler);
            }
        } else if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            expression(site,access->expression);
            // a.b.c.method(x): тип получателя лежит на звене перед вызовом, у первого звена на самом выражении
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) {
                auto type = link==access ? (link->expression ? link->expression->inferredType : nullptr) : link->inferredType;
                auto method = dynamic_cast<CallNode*>(next->expression.get());
                if (link->notation!="." || !method || !type) {
                    expression(site,next->expression);
                    continue;
                }
                if (auto it = methods.find({type->toString(),method->callee}); it!=methods.end()) invoke(site,it->second,method->arguments,1);
                facts.write.emplace(site,0);
                for (auto& arg : method->arguments) expression(site,arg);
            }
        } else if (auto c = dynamic_cast<CallNode*>(n.get())) {
            auto target = functions.find(c->callee);
            if (c->functionValueType && !c->calleeValue) {
                indirect.push_back({site,{owner,c->callee},c});
                facts.write.emplace(site,0);
            } else if (target != functions.end() && !c->calleeValue) {
                invoke(site,target->second,c->arguments);
            }
            // Variable 0 represents an effect on potentially aliased storage.
            bool mutableArg = false;
            for (auto& arg : c->arguments) {
                auto t = arg->inferredType ? arg->inferredType->toString() : "";
                if (!isIntegerTypeName(t) && t!="char" && t!="string" && t!="float" && t!="f64") mutableArg = true;
            }
            auto called = target != functions.end() ? static_cast<const FunctionNode*>(nodes[target->second]) : nullptr;
            if (called ? mutates(*called) : c->changesArgument || (mutableArg && !c->ffiBuiltin.empty() && c->ffiBuiltin!="data" && c->ffiBuiltin!="ptrAdd" && c->ffiBuiltin!="sizeof")) facts.write.emplace(site,0);
            if (c->ffiBuiltin=="addr" && !c->arguments.empty())
                if (auto id=dynamic_cast<IdentifierNode*>(c->arguments.front().get()))
                    facts.write.emplace(site,variable(id->name));
            for (auto& arg : c->arguments) expression(site,arg);
            if (auto type = called ? "" : constructed(*c,structs); !type.empty())
                construct(site,type,c->init,c->callee==type ? c->arguments : std::vector<Node>{});
        } else if (auto pair = dynamic_cast<KeyValueNode*>(n.get())) {
            expression(site,pair->key);
            expression(site,pair->value);
        } else if (auto lit = dynamic_cast<BlockNode*>(n.get())) {
            for (auto& e : lit->statements) expression(site,e);
        }
    }

    // Build backwards so every normal, break and continue edge has a known destination.
    int build(const Node& node, int next, int stop = 0, int step = 0) {
        if (!node) return next;
        if (auto block = dynamic_cast<BlockNode*>(node.get())) {
            for (auto i = block->statements.rbegin(); i != block->statements.rend(); ++i)
                next = build(*i,next,stop,step);
            return next;
        }
        int n = id(node.get());
        auto edge = [&](int to) { if (to) facts.edge.emplace(n,to); };
        if (auto branch = dynamic_cast<IfNode*>(node.get())) {
            expression(n,branch->condition);
            edge(build(branch->thenBlock,next,stop,step));
            edge(build(branch->elseBlock,next,stop,step));
        } else if (auto loop = dynamic_cast<ForNode*>(node.get())) {
            expression(n,loop->iterable);
            facts.write.emplace(n,variable(loop->varName));
            loops.push_back(n);
            edge(build(loop->body,n,next,n));
            loops.pop_back();
            edge(next);
        } else if (auto loop = dynamic_cast<WhileNode*>(node.get())) {
            expression(n,loop->condition);
            facts.inside.emplace(n,n);
            loops.push_back(n);
            edge(build(loop->body,n,next,n));
            loops.pop_back();
            edge(next);
        } else if (auto a = dynamic_cast<AttemptNode*>(node.get())) {
            // Overapproximate exceptional exits. Their exact unwind state stays unknown.
            int cleanup = build(a->finallyBody,next,stop,step);
            edge(build(a->body,cleanup,stop,step));
            edge(build(a->panicBody,cleanup,stop,step));
            edge(build(a->errorBody,cleanup,stop,step));
            edge(cleanup);
        } else if (dynamic_cast<ContinueNode*>(node.get())) edge(step);
        else if (dynamic_cast<BreakNode*>(node.get())) edge(stop);
        else if (auto ret = dynamic_cast<ReturnNode*>(node.get())) expression(n,ret->expression);
        else {
            if (auto v = dynamic_cast<VariableAssignNode*>(node.get())) {
                if (v->type && v->type->toString().starts_with("func<")) bind({owner,v->name},v->expression);
                facts.write.emplace(n,variable(v->name));
                expression(n,v->expression);
            } else if (auto v = dynamic_cast<VariableReassignNode*>(node.get())) {
                if (v->inferredType && v->inferredType->toString().starts_with("func<"))
                    bindings[{owner,v->name}].unknown = true;
                facts.write.emplace(n,variable(v->name));
                expression(n,v->expression);
            } else if (auto m = dynamic_cast<ReassignMemberNode*>(node.get())) {
                expression(n,m->accessExpression);
                expression(n,m->expression);
                // a[i] = x не меняет ни одной длины, а запись в поле может подменить массив
                bool element = false;
                for (auto link = dynamic_cast<AccessExpression*>(m->accessExpression.get()); link && link->nextAccess;
                     link = dynamic_cast<AccessExpression*>(link->nextAccess.get())) element = link->notation=="[]";
                if (!element) facts.write.emplace(n,0);
            } else expression(n,node);
            auto call = dynamic_cast<CallNode*>(node.get());
            if (!call || call->callee != "panic") edge(next);
        }
        return n;
    }
};
}

Flow buildFlow(const std::vector<const FunctionNode*>& functions, const Structs& structs, Report& report, const Progress& progress) {
    Graph g{structs};
    for (auto fn : functions) {
        int entry = g.id(fn);
        g.facts.entry.insert(entry);
        g.entries.emplace(fn,entry);
        if (fn->associated.empty()) {
            g.functions.emplace(fn->name,entry);
            g.registerGuard(entry,*fn);
        } else g.methods.emplace(std::make_pair(fn->associated,fn->name),entry);
    }
    for (auto fn : functions) {
        ++g.owner;
        for (auto& [type,name] : fn->parameters) g.facts.write.emplace(g.owner,g.variable(name));
        int first = g.build(fn->body,0);
        if (first) g.facts.edge.emplace(g.owner,first);
    }
#ifdef MS_SOUFFLE
    report.souffle = true;
#endif
    if (progress) progress(report.souffle ? "MONOSAFE: Souffle reachability and data flow" : "MONOSAFE: native reachability and data flow");
    Flow out;
    std::set<int> called; // Напрямую
    for (auto& [_,target] : g.facts.invoke) called.insert(target);
    for (auto& [fn,times] : g.caughtNames)
        if (auto it = g.entries.find(fn); it!=g.entries.end() && times==g.mentioned[fn] && !called.contains(it->second)) g.caught.insert(fn);
    g.resolveCallbacks(out);
    solveFlow(g.facts);
    report.nodes = g.nodes.size()-1;
    report.edges = g.facts.edge.size();
    report.calls = g.facts.calls.size();
    report.dependencies = g.facts.depends.size();
    report.reachable = g.facts.reach.size();
    out.caughtLambdas = std::move(g.caught);
    for (auto& [entry,_] : g.guarded) out.guarded.insert(static_cast<const FunctionNode*>(g.nodes[entry]));
    for (int entry : g.open) out.open.insert(static_cast<const FunctionNode*>(g.nodes[entry]));
    // Check all user definitions and the transitive closure of direct imports they call.
    std::queue<int> pending;
    for (int entry : g.facts.entry) {
        auto fn = functions.at(entry-1);
        if (!fn->library && out.active.insert(fn).second) pending.push(entry);
    }
    while (!pending.empty()) {
        int src = pending.front(); pending.pop();
        for (auto i=g.facts.calls.lower_bound({src,0}); i!=g.facts.calls.end() && i->first==src; ++i)
            if (out.active.insert(functions.at(i->second-1)).second) pending.push(i->second);
    }
    std::vector<std::string> names(g.names.size()+1);
    for (auto& [name,i] : g.names) names[i] = name;
    for (int i : g.facts.reach) out.reachable.insert(g.nodes[i]);
    for (auto [loop,v] : g.facts.changed) {
        if (v) out.changed[g.nodes[loop]].insert(names[v]);
        else out.effects.insert(g.nodes[loop]);
    }
    return out;
}
}
