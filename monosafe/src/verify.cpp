#include <monosafe/verify.h>
#include "flow.h"
#include "memory.h"

namespace monosafe {
namespace {
// Even i1 is a bit vector. Only solver predicates have Boolean sort.
z3::expr truth(const z3::expr& v) { return v != 0; }
z3::expr bit(const z3::expr& b) {
    return z3::ite(b, b.ctx().bv_val(1, 1), b.ctx().bv_val(0, 1));
}

// Widen - расширяет или сужает битовую ширину значения до указанной ширины, учитывая знак и тип исходного значения
Value widen(z3::expr v, const std::string& from, unsigned width) {
    unsigned size = v.get_sort().bv_size();
    if (size > width) return {}; // narrowing can panic
    if (size == width) return v;
    return size == 1 || isUnsignedTypeName(from) ? z3::zext(v, width-size) : z3::sext(v, width-size);
}

Value binary(const std::string& op, z3::expr a, z3::expr b) {
    if (op == "add") return a + b;
    if (op == "sub") return a - b;
    if (op == "mul") return a * b;
    if (op == "and") return bit(truth(a) && truth(b));
    if (op == "or") return bit(truth(a) || truth(b));
    if (op == "band") return a & b;
    if (op == "bor") return a | b;
    if (op == "xor") return a ^ b;
    if (op == "icmp_eq") return bit(a == b);
    if (op == "icmp_ne") return bit(a != b);
    if (op == "icmp_slt") return bit(a < b);
    if (op == "icmp_sle") return bit(a <= b);
    if (op == "icmp_sgt") return bit(a > b);
    if (op == "icmp_sge") return bit(a >= b);
    if (op == "icmp_ult") return bit(z3::ult(a,b));
    if (op == "icmp_ule") return bit(z3::ule(a,b));
    if (op == "icmp_ugt") return bit(z3::ugt(a,b));
    if (op == "icmp_uge") return bit(z3::uge(a,b));
    return {};
}

class Analysis {
    z3::context ctx;
    z3::solver solver{ctx};
    std::map<std::string, const FunctionNode*> functions;
    std::vector<const FunctionNode*> methods;
    std::map<std::pair<std::string,std::string>,const FunctionNode*> methodIndex;
    std::map<std::string,std::vector<const VariableAssignNode*>> arrayFields;
    const FunctionNode* currentFn = nullptr;
    unsigned panicDepth = 0;
    std::vector<Finding> findings;
    Flow flow;
    Memory memory{ctx};
    std::map<std::string,std::string> external;
    Scalars inputs, constants;

    Env entryEnv(const FunctionNode& fn) const {
        Env env;
        env.vars = constants;
        for (auto& [_,name] : fn.parameters) env.vars.erase(name);
        for (auto& [_,name] : fn.captures) env.vars.erase(name);
        env.vars.erase("result");
        return env;
    }
    std::map<const CallNode*, z3::expr> results;
    std::map<const CallNode*, Shape> loopOutputs;
    unsigned fresh = 0;
    unsigned uncertainControl = 0;
    unsigned cleanupDepth = 0;
    std::set<std::string> signedInputs;
    unsigned budget = 512;

    // приобразования ast выражение в z3 выражение
    Value eval(const Node& n, const Env& env, const z3::expr& path) {

        // Если выражение не является целочисленным, возвращаем пустое значение
        if (!n || !isIntegerTypeName(typeOf(n))) return {};

        // Получаем ширину целочисленного типа выражения
        auto width = integerWidth(typeOf(n));

        // Обрабатываем литералы чисел
        if (auto num = dynamic_cast<NumberNode*>(n.get()))
            return ctx.bv_val(num->value, width);

        Value value;

        // Обрабатываем вызовы функций и встроенные функции FFI
        if (auto c = callOf(n); c && results.contains(c)) 
        {
            value = results.at(c);
        }

        // Обрабатываем вызовы встроенных функций, которые не являются определенными функциями MONOSCRIPT и имеют один аргумент
        else if (c && !functions.count(c->callee) && c->arguments.size()==1) 
        {
            auto evalArg = [&](const Node& arg){ return eval(arg,env,path); };
            
            if (c->callee=="len" || c->callee=="capacity") 
            {
                if (auto s = memory.shape(c->arguments[0],env,evalArg))
                    value = c->callee=="len" ? Value(s->length) : s->capacity;
            } 
            else if (c->ffiBuiltin=="ptrNull") 
            {
                if (auto p = memory.pointer(c->arguments[0],env,evalArg)) value = bit(!p->present);
            }
        } 
        // Обрабатываем идентификаторы переменных
        else if (auto id = dynamic_cast<IdentifierNode*>(n.get())) 
        {
            if (auto i = env.vars.find(id->name); i != env.vars.end()) value = i->second;
        } 
        // Обрабатываем унарные операции
        else if (auto u = dynamic_cast<UnaryOpNode*>(n.get())) {
            auto v = eval(u->operand, env, path);
            if (!v) return {};
            if (u->op == "neg") value = -(*v);
            if (u->op == "not") value = bit(!truth(*v));
            if (u->op == "bnot") value = ~(*v);
        } 
        // Обрабатываем бинарные операции
        else if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && !b->overload) 
        {
            auto a = eval(b->left, env, path);
            auto r = eval(b->right, env, path);

            if (!a || !r) return {};

            auto common = std::max(a->get_sort().bv_size(), r->get_sort().bv_size());

            // Расширяем или сужаем левый и правый операнды до общей битовой ширины
            auto left = *widen(*a, typeOf(b->left), common);
            auto right = *widen(*r, typeOf(b->right), common);
            if (b->op == "sdiv" || b->op == "udiv" || b->op == "srem" || b->op == "urem") {
                // в Z3 деление всегда определено. Используем его только когда MONOSCRIPT не может вызвать панику здесь.
                
                if (!budget) return {}; // Если исчерпан бюджет, прекращаем вычисление
                --budget; // Уменьшаем оставшийся бюджет на вычисления

                // budget для ограничения глубины рекурсивного вычисления выражений, чтобы избежать бесконечных циклов или чрезмерного расхода ресурсов.

                // Проверяем, не является ли деление недопустимым (деление на ноль или переполнение для знакового деления)
                auto invalid = right == 0;

                if (b->op == "sdiv" && common > 1) {
                    auto minimum = ctx.bv_val(uint64_t{1} << (common - 1), common);
                    invalid = invalid || (left == minimum && right == -1);
                }
                solver.reset();
                solver.add(path && invalid);
                if (solver.check() != z3::unsat) return {};

                // Если деление безопасно, выполняем его с учетом знака и битовой ширины
                if (b->op == "sdiv") value = common == 1 ? z3::udiv(left, right) : left / right;
                if (b->op == "udiv") value = z3::udiv(left, right);
                if (b->op == "srem") value = common == 1 ? z3::urem(left, right) : z3::srem(left, right);
                if (b->op == "urem") value = z3::urem(left, right);
            } else value = binary(b->op, left, right);
        }
        if (!value || !n->inferredType) return {};
        return widen(*value, n->inferredType->toString(), width);
    }

    void check(const Node& site, const Node& clause, const std::string& description,
               const z3::expr& path, const Value& condition, bool native = false) {
        if (path.is_false()) return;
        Finding f{Verdict::Unknown, site->line, site->column, clause ? clause->line : -1, description, {}, native};
        if (condition && budget) {
            --budget;
            solver.reset();
            solver.add(path);
            auto test = [&](z3::expr assumption) { return solver.check(1, &assumption); };
            auto ok = condition->is_bool() ? *condition : truth(*condition);
            // An unreachable return or short-circuited call is not a proof.
            auto reachable = solver.check();
            if (reachable == z3::unsat) return;
            auto fail = reachable == z3::sat ? test(!ok) : z3::unknown;
            if (fail == z3::unsat) f.verdict = Verdict::Proven;
            if (fail == z3::sat) {
                auto model = solver.get_model();
                auto pass = test(ok);
                if (pass == z3::unsat) {
                    f.verdict = uncertainControl ? Verdict::Possible : Verdict::Violated;
                    if (panicDepth && clause && !native) f.verdict = Verdict::Caught;
                }
                if (pass == z3::sat) {
                    f.verdict = Verdict::Possible;
                    for (auto& [name, var] : inputs) {
                        auto value = model.eval(z3::bv2int(var, signedInputs.contains(name)), true);
                        if (!f.witness.empty()) f.witness += ", ";
                        std::string number;
                        if (value.is_numeral(number)) f.witness += name + "=" + number;
                        else f.witness += name + "=" + value.to_string();
                    }
                }
            }
        }
        findings.push_back(std::move(f));
    }

    // A successful checked operation narrows the normal continuation. Native
    // memory operations have no such runtime guarantee.
    void calls(const Node& n, Env& env, z3::expr& path) {
        if (!n || path.is_false()) return;
        auto evaluate = [&](const Node& arg) { return eval(arg,env,path); };
        auto obligation = [&](const std::string& label, Value condition, bool native) {
            check(n,{},label,path,condition,native);
            if (!native && condition) path = path && *condition;
        };
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get())) {
            calls(b->left,env,path);
            if (b->op=="and" || b->op=="or") {
                auto lhs = evaluate(b->left);
                Env right = env;
                auto taken = path;
                if (lhs) taken = taken && (b->op=="and" ? truth(*lhs) : !truth(*lhs));
                else ++uncertainControl;
                calls(b->right,right,taken);
                if (!lhs) --uncertainControl;
                for (auto& [k,s] : right.buffers)
                    if (!env.buffers.contains(k) && !s.capacity && s.parameter) {
                        env.buffers.emplace(k,s);
                        path = path && s.length >= 0;
                    }
                env.join(right);
            } else calls(b->pipe ? b->pipe : b->right,env,path);
            return;
        }
        if (auto u = dynamic_cast<UnaryOpNode*>(n.get())) {
            calls(u->operand,env,path);
            if (u->fallback || u->errorBody) {
                ++uncertainControl;
                if (u->fallback) {
                    auto alt = env;
                    auto taken = path;
                    calls(u->fallback,alt,taken);
                    env.join(alt);
                }
                if (u->errorBody && currentFn) {
                    auto alt = env;
                    auto end = walk(u->errorBody,*currentFn,alt,path);
                    if (!end.is_false()) env.join(alt);
                }
                --uncertainControl;
            }
            return;
        }
        if (auto list = dynamic_cast<BlockNode*>(n.get())) {
            for (auto& item : list->statements) calls(item,env,path);
            return;
        }
        if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            calls(access->expression,env,path);
            if (access->notation=="[]") {
                auto next = dynamic_cast<AccessExpression*>(access->nextAccess.get());
                if (!next) return;
                calls(next->expression,env,path);
                auto type = typeOf(access->expression);
                if (type=="string" || type.starts_with("array<")) {
                    auto buffer = memory.shape(access->expression,env,evaluate);
                    auto index = evaluate(next->expression);
                    Value valid;
                    if (buffer && index) {
                        auto i = *widen(*index,typeOf(next->expression),64);
                        valid = i>=0 && i<z3::zext(buffer->length,32);
                    }
                    obligation("index bounds for " + access->baseName,valid,false);
                }
                if (next->nextAccess) {
                    auto tail = dynamic_cast<AccessExpression*>(next->nextAccess.get());
                    bool simpleField = next->notation=="." && tail && !tail->nextAccess &&
                                       !callOf(tail->expression) && !identifier(tail->expression).empty();
                    if (!simpleField) obligation("nested access",{},false);
                }
            } else if (access->nextAccess) {
                auto next = dynamic_cast<AccessExpression*>(access->nextAccess.get());
                if (auto method = next ? callOf(next->expression) : nullptr) {
                    for (auto& arg : method->arguments) calls(arg,env,path);
                    auto found = methodIndex.find({typeOf(access->expression),method->callee});
                    if (found == methodIndex.end() || method->functionValueType) {
                        obligation("method call " + access->memberName,{},false);
                        env.invalidate();
                    } else {
                        checkCall(n,*found->second,method,env,path,access->expression);
                    }
                    if (next->nextAccess) {
                    auto tail = dynamic_cast<AccessExpression*>(next->nextAccess.get());
                    bool simpleField = next->notation=="." && tail && !tail->nextAccess &&
                                       !callOf(tail->expression) && !identifier(tail->expression).empty();
                    if (!simpleField) obligation("nested access",{},false);
                }
                }
            }
            return;
        }
        auto call = dynamic_cast<CallNode*>(n.get());
        if (!call) return;
        for (auto& arg : call->arguments) calls(arg,env,path);
        if (call->functionValueType || call->calleeValue) {
            auto targets = flow.callbacks.find(call);
            if (targets == flow.callbacks.end()) {
                obligation("indirect call",{},false);
                env.invalidate();
                return;
            }
            if (targets->second.size()==1) {
                auto fn = targets->second.front();
                checkCall(n,*fn,call,env,path,{});
                if (!fn->inferredEffects.empty()) env.invalidate();
                return;
            }
            // Each candidate gets its own path. No individual postcondition
            // holds unconditionally after a dispatch with multiple targets.
            ++uncertainControl;
            for (auto fn : targets->second) {
                auto local = env;
                auto branch = path;
                checkCall(n,*fn,call,local,branch,{});
                results.erase(call);
            }
            --uncertainControl;
            env.invalidate();
            return;
        }
        if (external.count(call->callee) || !call->ffiBuiltin.empty()) {
            bool foreign = external.count(call->callee);
            auto name = foreign ? external.at(call->callee) : call->ffiBuiltin;
            // Once scalar storage escapes through addr(), direct assignments
            // are no longer the only way its value can change.
            if (call->ffiBuiltin=="addr" && !call->arguments.empty())
                env.forget(identifier(call->arguments.front()));
            if (!memory.nativeOp(*call,name,env,evaluate,obligation) && foreign) {
                obligation("unmodeled FFI call " + call->callee,{},true);
                env.invalidate();
            }
            return;
        }
        auto found = functions.find(call->callee);
        if (found == functions.end()) {
            if (call->callee=="len" && call->arguments.size()==1)
                memory.ensureShape(call->arguments[0],env,path);
            if (auto it = loopOutputs.find(call); it!=loopOutputs.end())
                env.buffers.insert_or_assign(identifier(call->arguments.front()),it->second);
            memory.arrayOp(*call,env,evaluate,obligation);
            return;
        }
        checkCall(n,*found->second,call,env,path,{});
    }

    void checkCall(const Node& n, const FunctionNode& fn, const CallNode* call,
                   Env& env, z3::expr& path, const Node& receiver) {
        auto evaluate = [&](const Node& arg) { return eval(arg,env,path); };
        Env args = entryEnv(fn);
        const size_t offset = receiver ? 1 : 0;
        if (fn.parameters.size()!=call->arguments.size()+offset) {
            check(n,{},"call " + fn.name,path,{});
            env.invalidate();
            return;
        }
        if (receiver && !identifier(receiver).empty()) {
            auto prefix = identifier(receiver) + ".";
            for (auto& [key,shape] : env.buffers)
                if (key.starts_with(prefix)) args.buffers.emplace("self."+key.substr(prefix.size()),shape);
        }
        for (size_t i = offset; i < fn.parameters.size(); ++i) {
            auto& [type,name] = fn.parameters[i];
            auto& arg = call->arguments[i-offset];
            if (auto s = memory.shape(arg,env,evaluate,type->toString())) args.buffers.emplace(name,*s);
            if (!isIntegerTypeName(type->toString())) continue;
            if (auto v = evaluate(arg))
                if (auto w = widen(*v,typeOf(arg),integerWidth(type->toString()))) args.vars.emplace(name,*w);
        }
        for (auto& pre : fn.contracts.pre) {
            auto cond = eval(pre,args,path);
            check(n,pre,"requires in " + fn.name,path,cond);
            if (cond) path = path && truth(*cond);
        }
        const bool pure = std::find(fn.labels.begin(),fn.labels.end(),"@pure") != fn.labels.end();
        if (pure && !fn.contracts.post.empty() && isIntegerTypeName(fn.returnType->toString())) {
            // A normal return passed the runtime postconditions. Only result
            // and old() are stable here; formals may have been reassigned.
            Env post = entryEnv(fn);
            auto result = ctx.bv_const(("$return"+std::to_string(++fresh)).c_str(),
                                       integerWidth(fn.returnType->toString()));
            post.vars.emplace("result",result);
            for (auto& [key,expr] : fn.contracts.snapshots)
                if (auto v = eval(expr,args,path)) post.vars.emplace(key,*v);
            for (auto& clause : fn.contracts.post)
                if (auto v = eval(clause,post,path)) path = path && truth(*v);
            results.insert_or_assign(call,result);
        }
        if (!pure) {
            if (receiver) env.invalidate();
            for (auto& arg : call->arguments) {
                auto t = typeOf(arg);
                if (!isIntegerTypeName(t) && t!="string" && t!="char" && t!="float" && t!="f64") env.invalidate();
            }
        }
    }

    void assign(const std::string& name, const Node& expr, const std::string& type, Env& env, z3::expr& path) {
        calls(expr,env,path);
        auto evaluate = [&](const Node& arg){ return eval(arg,env,path); };
        auto value = evaluate(expr);
        auto shape = memory.shape(expr,env,evaluate,type);
        auto ptr = memory.pointer(expr,env,evaluate);
        if (auto c = callOf(expr); c && external.count(c->callee) && external.at(c->callee)=="malloc")
            ptr = memory.allocation(*c,evaluate);
        env.forget(name);
        // Only direct default construction gives fresh, known field lengths.
        // An explicit init can replace the arrays or mutate their contents.
        if (auto c = callOf(expr); c && c->callee == type && c->init.empty() &&
            !functions.contains(c->callee) && !c->functionValueType && arrayFields.contains(type)) {
            for (auto field : arrayFields.at(type)) {
                auto& value = field->expression;
                if (!dynamic_cast<BlockNode*>(value.get()) && !dynamic_cast<NoneNode*>(value.get())) continue;
                if (auto buffer = memory.shape(value,env,evaluate,field->type->toString()))
                    env.buffers.emplace(name + "." + field->name,*buffer);
            }
        }
        if (shape) env.buffers.emplace(name,*shape);
        if (ptr) env.pointers.emplace(name,*ptr);
        if (value && isIntegerTypeName(type)) {
            if (auto w = widen(*value,typeOf(expr),integerWidth(type))) env.vars.emplace(name,*w);
        } else if (isIntegerTypeName(type)) {
            env.vars.emplace(name,ctx.bv_const(("$val"+std::to_string(++fresh)).c_str(),integerWidth(type)));
        }
    }

    static bool mentions(const Node& n, const std::string& name) {
        if (!n) return false;
        if (auto id = dynamic_cast<IdentifierNode*>(n.get())) return id->name == name;
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()))
            return mentions(b->left,name) || mentions(b->right,name) || mentions(b->pipe,name);
        if (auto u = dynamic_cast<UnaryOpNode*>(n.get()))
            return mentions(u->operand,name) || mentions(u->fallback,name) || mentions(u->errorBody,name);
        if (auto a = dynamic_cast<AccessExpression*>(n.get()))
            return a->baseName == name || mentions(a->expression,name) || mentions(a->nextAccess,name);
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            if (c->callee == name || mentions(c->calleeValue,name)) return true;
            for (auto& arg : c->arguments) if (mentions(arg,name)) return true;
            return false;
        }
        if (auto block = dynamic_cast<BlockNode*>(n.get())) {
            for (auto& s : block->statements) if (mentions(s,name)) return true;
            return false;
        }
        if (auto v = dynamic_cast<VariableAssignNode*>(n.get()))
            return v->name == name || mentions(v->expression,name);
        if (auto v = dynamic_cast<VariableReassignNode*>(n.get()))
            return v->name == name || mentions(v->expression,name);
        if (auto m = dynamic_cast<ReassignMemberNode*>(n.get()))
            return mentions(m->accessExpression,name) || mentions(m->expression,name);
        if (auto r = dynamic_cast<ReturnNode*>(n.get())) return mentions(r->expression,name);
        if (auto i = dynamic_cast<IfNode*>(n.get()))
            return mentions(i->condition,name) || mentions(i->thenBlock,name) || mentions(i->elseBlock,name);
        if (auto f = dynamic_cast<ForNode*>(n.get()))
            return f->varName == name || mentions(f->iterable,name) || mentions(f->body,name);
        if (auto w = dynamic_cast<WhileNode*>(n.get()))
            return mentions(w->condition,name) || mentions(w->body,name);
        if (auto a = dynamic_cast<AttemptNode*>(n.get()))
            return mentions(a->body,name) || mentions(a->panicBody,name) ||
                   mentions(a->errorBody,name) || mentions(a->finallyBody,name);
        if (auto l = dynamic_cast<LambdaNode*>(n.get()))
            return mentions(l->body,name) || (l->lifted && mentions(l->lifted->body,name));
        return false;
    }

    // A fresh output array followed by at most one append per iteration on
    // any path cannot grow faster than the loop index, provided the output
    // array never escapes or gets mutated elsewhere in the loop body.
    std::vector<const CallNode*> singleAppend(const ForNode& loop, const VariableAssignNode* local) {
        if (!local || !local->type || !local->type->toString().starts_with("array<") ||
            !typeOf(loop.iterable).starts_with("array<") || identifier(loop.iterable).empty() ||
            identifier(loop.iterable)==local->name) return {};
        auto empty = dynamic_cast<NoneNode*>(local->expression.get());
        if (!empty || !empty->isEmptyLiteral) return {};
        const auto& dst = local->name;
        std::vector<const CallNode*> appends;
        struct PathInfo { bool ok, anyPush, fallPush, exits; };
        std::function<PathInfo(const Node&)> scan = [&](const Node& stmt) -> PathInfo {
            if (!stmt) return {true, false, false, false};
            if (auto block = dynamic_cast<BlockNode*>(stmt.get())) {
                bool anyPush = false, fallPush = false;
                for (auto& s : block->statements) {
                    auto info = scan(s);
                    if (!info.ok || (fallPush && info.anyPush)) return {false, false, false, false};
                    anyPush = anyPush || info.anyPush;
                    if (info.exits) return {true, anyPush, false, true};
                    fallPush = fallPush || info.fallPush;
                }
                return {true, anyPush, fallPush, false};
            }
            if (auto branch = dynamic_cast<IfNode*>(stmt.get())) {
                if (mentions(branch->condition,dst)) return {false, false, false, false};
                auto t = scan(branch->thenBlock);
                auto e = branch->elseBlock ? scan(branch->elseBlock) : PathInfo{true, false, false, false};
                if (!t.ok || !e.ok) return {false, false, false, false};
                bool fallPush = (!t.exits && t.fallPush) || (!e.exits && e.fallPush);
                return {true, t.anyPush || e.anyPush, fallPush, t.exits && e.exits};
            }
            if (dynamic_cast<ContinueNode*>(stmt.get()) || dynamic_cast<BreakNode*>(stmt.get()))
                return {true, false, false, true};
            if (auto ret = dynamic_cast<ReturnNode*>(stmt.get()))
                return {!mentions(ret->expression,dst), false, false, true};
            if (auto push = callOf(stmt); push && push->callee=="push" && push->arguments.size()==2 &&
                !push->functionValueType && !functions.contains("push") &&
                identifier(push->arguments.front())==dst) {
                if (mentions(push->arguments.back(),dst)) return {false, false, false, false};
                appends.push_back(push);
                return {true, true, true, false};
            }
            if (auto c = callOf(stmt); c && c->callee=="panic")
                return {!mentions(stmt,dst), false, false, true};
            if (mentions(stmt,dst)) return {false, false, false, false};
            return {true, false, false, false};
        };
        if (!scan(loop.body).ok) return {};
        return appends;
    }

    // Havoc loop-carried writes before modeling an arbitrary iteration. The
    // range bounds are evaluated only once, before any body effects.
    void loop(const Node& node, const FunctionNode& fn, Env& env, z3::expr& path, const VariableAssignNode* previous) {
        auto counter = dynamic_cast<ForNode*>(node.get());
        auto test = dynamic_cast<WhileNode*>(node.get());
        auto range = counter ? callOf(counter->iterable) : nullptr;
        Value first, end;
        if (counter) calls(counter->iterable,env,path);
        if (range && range->callee=="range") {
            auto bits = integerWidth(counter->varType->toString());
            first = range->arguments.size()==1 ? Value(ctx.bv_val(0,bits)) : eval(range->arguments[0],env,path);
            end = eval(range->arguments.back(),env,path);
        }
        // The first guard sees initial values. Later iterations see arbitrary
        // values of scalars written on back edges, constrained by the guard.
        auto entry = test ? eval(test->condition,env,path) : Value{};
        std::map<std::string,unsigned> modified;
        for (auto& name : flow.changed[node.get()]) {
            if (auto it = env.vars.find(name); it!=env.vars.end())
                modified.emplace(name,it->second.get_sort().bv_size());
            env.forget(name);
        }
        auto appends = counter ? singleAppend(*counter,previous) : std::vector<const CallNode*>{};
        Value sourceLength, writtenLength;
        if (!appends.empty()) {
            auto src = env.buffers.find(identifier(counter->iterable));
            auto dst = env.buffers.find(previous->name);
            if (src!=env.buffers.end() && dst!=env.buffers.end() && dst->second.id!=src->second.id) {
                sourceLength = src->second.length;
                auto buffer = dst->second;
                buffer.length = ctx.bv_const(("$written"+std::to_string(++fresh)).c_str(),32);
                buffer.capacity.reset();
                writtenLength = buffer.length;
                for (auto* append : appends) loopOutputs.emplace(append,buffer);
            }
        }
        if (flow.effects.count(node.get())) env.invalidate();
        Env iteration = env;
        for (auto& [name,bits] : modified)
            iteration.vars.emplace(name,ctx.bv_const(("$loop"+std::to_string(++fresh)).c_str(),bits));
        auto active = path;
        bool uncertain = false;
        if (test) {
            calls(test->condition,iteration,active);
            if (entry) active = active && truth(*entry);
            if (auto cond = eval(test->condition,iteration,active)) active = active && truth(*cond);
            else uncertain = true;
        } else if (first && end && first->get_sort().bv_size()==end->get_sort().bv_size()) {
            auto id = "$iteration"+std::to_string(++fresh);
            auto i = ctx.bv_const(id.c_str(),first->get_sort().bv_size());
            iteration.vars.insert_or_assign(counter->varName,i);
            active = active && i>=*first && i<*end;
        } else uncertain = true;
        if (counter && !range) {
            auto name = identifier(counter->iterable);
            if (auto it = env.buffers.find(name); it != env.buffers.end()) {
                active = active && it->second.length > 0;
                uncertain = false;
            }
        }
        if (sourceLength && writtenLength) {
            active = active && *writtenLength>=0 && *writtenLength<*sourceLength;
        }
        if (uncertain) ++uncertainControl;
        walk(test ? test->body : counter->body,fn,iteration,active);
        if (uncertain) --uncertainControl;
        for (auto* append : appends) loopOutputs.erase(append);
    }

    z3::expr walk(const Node& node, const FunctionNode& fn, Env& env, z3::expr path,
                  const VariableAssignNode* previous = nullptr) 
    {
        // Если нету node'ы, возвращаем текущий путь без изменений
        if (!node) return path;

        // Обрабатываем блоки кода и другие узлы AST в зависимости от их типа
        if (auto block = dynamic_cast<BlockNode*>(node.get())) 
        {
            previous = nullptr; // Сбрасываем предыдущую переменную перед обработкой блока
            // Обрабатываем каждое выражение в блоке по очереди
            for (auto& stmt : block->statements) 
            {
                if (path.is_false()) break; // Прерываем обработку блока, если путь недостижим
                path = walk(stmt,fn,env,path,previous); // Обрабатываем текущее выражение в блоке
                previous = dynamic_cast<VariableAssignNode*>(stmt.get()); // Сохраняем текущую переменную для последующей обработки
            }
            return path;
        }

        // Если node'а недостижима, возвращаем текущий путь без изменений
        if (!flow.reachable.count(node.get())) return path;

        if (auto branch = dynamic_cast<IfNode*>(node.get())) 
        {
            // calls потому что условие может быть не только x > 10, а и divide(100,x) > 10
            // так что проверяем вызовы функций внутри условия
            calls(branch->condition,env,path);

            auto pred = eval(branch->condition,env,path);

            // если eval смогла вычислить выражение в предикат, используем его для условия, иначе создаем новый булевский символ
            auto condition = pred ? truth(*pred) : ctx.bool_const(("$branch"+std::to_string(++fresh)).c_str());
            
            Env yes = env, no = env;

            // Если предикат не определен, увеличиваем счетчик неопределенного управления
            // uncertainControl показывает глубину вложенности неопределенного управления
            if (!pred) ++uncertainControl;

            // Обрабатываем ветвление с учетом условия и возможной неопределенности
            auto a = walk(branch->thenBlock,fn,yes,path && condition);
            auto b = walk(branch->elseBlock,fn,no,path && !condition);

            if (!pred) --uncertainControl;

            // Проверяем закончились ли ветки, при встречи с Return, Break, Continue или другими управляющими конструкциями
            // Walk возвращает ctx.bool_val(false), и если путь недостижим, мы выбираем другую ветку как текущую среду и путь
            if (a.is_false()) { env = no; return b; }
            if (b.is_false()) { env = yes; return a; }

            // Если же обе ветки достижимы, объединяем их среды и пути
            yes.join(no, condition);
            env = std::move(yes);
            return (a || b).simplify();
        }

        if (dynamic_cast<ForNode*>(node.get()) || dynamic_cast<WhileNode*>(node.get())) 
        {
            loop(node,fn,env,path,previous);
        } 
        else if (auto attempt = dynamic_cast<AttemptNode*>(node.get())) 
        {
            ++uncertainControl;
            if (attempt->finallyBody) ++cleanupDepth;
            Env body = env;
            if (attempt->panicBody) ++panicDepth;
            walk(attempt->body,fn,body,path);
            if (attempt->panicBody) --panicDepth;
            if (attempt->finallyBody) --cleanupDepth;
            for (auto& handler : {attempt->panicBody,attempt->errorBody,attempt->finallyBody}) {
                Env local;
                walk(handler,fn,local,path);
            }
            env = {};
            --uncertainControl;
        } 
        else if (auto ret = dynamic_cast<ReturnNode*>(node.get())) 
        {
            assign("result",ret->expression,fn.returnType->toString(),env,path);
            for (auto& post : fn.contracts.post)
                check(node,post,"ensures in "+fn.name,path,cleanupDepth ? Value{} : eval(post,env,path));
            return ctx.bool_val(false);
        } 
        else if (auto local = dynamic_cast<VariableAssignNode*>(node.get())) 
        {
            assign(local->name,local->expression,local->type ? local->type->toString() : "",env,path);
        } 
        else if (auto set = dynamic_cast<VariableReassignNode*>(node.get())) 
        {
          assign(set->name,set->expression,typeOf(set->expression),env,path);
        } 
        else if (auto m = dynamic_cast<ReassignMemberNode*>(node.get())) 
        {
            calls(m->accessExpression,env,path);
            calls(m->expression,env,path);
            if (typeOf(m->accessExpression).starts_with("array<")) env.invalidate();
        } 
        else if (dynamic_cast<BreakNode*>(node.get()) || dynamic_cast<ContinueNode*>(node.get())) 
        {
            return ctx.bool_val(false);
        } 
        else 
        {
            calls(node,env,path);
            if (auto c = callOf(node); c && c->callee=="panic") return ctx.bool_val(false);
        }
        return path;
    }

    void analyzeFunction(const FunctionNode& fn) {
        currentFn = &fn;
        panicDepth = flow.caughtLambdas.contains(&fn) ? 1 : 0;
        inputs.clear();
        results.clear();
        signedInputs.clear();
        auto env = entryEnv(fn);
        auto path = ctx.bool_val(true);
        for (auto& [type,name] : fn.parameters) 
        {
            auto t = type->toString();

            if (isIntegerTypeName(t)) 
            {
                auto v = ctx.bv_const(name.c_str(),integerWidth(t));
                inputs.emplace(name,v);
                env.vars.emplace(name,v);
                if (!isUnsignedTypeName(t) && t!="i1") signedInputs.insert(name);
            } 
            else if (arrayFields.contains(t)) 
            {
                for (auto field : arrayFields.at(t)) 
                {
                    auto key = name + "." + field->name;
                    auto s = memory.parameter(key,field->type->toString(),path);
                    inputs.emplace("len("+key+")",s.length);
                    env.buffers.emplace(key,s);
                }
            } 
            else if (t=="string" || t.starts_with("array<")) 
            {
                auto s = memory.parameter(name,t,path);
                inputs.emplace("len("+name+")",s.length);
                env.buffers.emplace(name,s);
            }
        }

        // Проверяем requires (предусловия)  функции перед анализом тела функции
        for (auto& pre : fn.contracts.pre)
            if (auto v = eval(pre,env,path)) path = path && truth(*v);

        // Фотографирум значения переменных для снапшотов (snapshots) перед выполнением тела функции
        // Чтобы потом можно было проверять ensures (постусловия) функции
        for (auto& [name,expr] : fn.contracts.snapshots)
            if (auto v = eval(expr,env,path)) env.vars.emplace(name,*v);

        auto end = walk(fn.body,fn,env,path);
        if (!end.is_false() && fn.returnType->toString()=="void")
            for (auto& post : fn.contracts.post)
                check(post,post,"ensures in "+fn.name,end,eval(post,env,end));
    }

    void collect(const Node& n, const std::string& prefix = {}) {
        if (auto f = dynamic_cast<FunctionNode*>(n.get())) {
            if (!f->foreignLibrary.empty()) {
                external.emplace(f->name, f->foreignLibrary=="c" || f->foreignLibrary=="ucrtbase" ? f->foreignSymbol : "");
                return;
            }
            if (!f->body || !f->typeParameters.empty()) return;
            if (f->associated.empty()) functions.emplace(f->name,f);
            else {
                methods.push_back(f);
                methodIndex.emplace(std::make_pair(f->associated,f->name),f);
                if (!prefix.empty() && !f->associated.starts_with(prefix + "."))
                    methodIndex.emplace(std::make_pair(prefix + "." + f->associated,f->name),f);
            }
            collect(f->body,prefix);
        } else if (auto record = dynamic_cast<StructNode*>(n.get())) {
            if (!record->typeParameters.empty()) return;
            if (auto body = dynamic_cast<BlockNode*>(record->body.get()))
                for (auto& member : body->statements) {
                    if (auto field = dynamic_cast<VariableAssignNode*>(member.get());
                        field && !field->isLate && field->type && field->type->toString().starts_with("array<")) {
                        arrayFields[record->name].push_back(field);
                        if (!prefix.empty() && !record->name.starts_with(prefix + "."))
                            arrayFields[prefix + "." + record->name].push_back(field);
                    }
                    if (auto m = dynamic_cast<FunctionNode*>(member.get()); m && m->body && m->typeParameters.empty())
                        methodIndex.emplace(std::make_pair(record->name,m->name),m);
                }
            collect(record->body,prefix);
        } else if (auto ns = dynamic_cast<NamespaceNode*>(n.get())) {
            collect(ns->body, prefix.empty() ? ns->name : prefix + "." + ns->name);
        } else if (auto block = dynamic_cast<BlockNode*>(n.get()))
            for (auto& stmt : block->statements) collect(stmt,prefix);
    }
public:
    explicit Analysis(unsigned timeout) { solver.set("timeout",timeout); }
    Report run(const ProgramNode& program, const Progress& progress) {
        Report report;
        if (progress) progress("MONOSAFE: building control-flow graphs");
        for (auto& node : program.body) {
            collect(node); 
            // Собираем информацию о функциях, методах, полях массивов и namespaces
            auto global = dynamic_cast<VariableAssignNode*>(node.get()); 
            // Проверяем, является ли узел глобальной переменной
            if (!global || !global->isConst || !global->type || !isIntegerTypeName(global->type->toString())) continue;
            // Если глобалки нету нихуя, пропускаем этот узел
            if (auto literal = dynamic_cast<NumberNode*>(global->expression.get()))
                constants.emplace(global->name,ctx.bv_val(literal->value,integerWidth(global->type->toString())));
            // Если глобальная переменная является числовым литералом, добавляем её в константы
        }
        std::vector<const FunctionNode*> all; // Собираем все функции и методы для анализа
        for (auto& [name,fn] : functions) all.push_back(fn); // Добавляем все функции в список для анализа
        all.insert(all.end(),methods.begin(),methods.end()); // Добавляем все методы в список для анализа
        flow = buildFlow(all,report,progress); // Строим графы потока управления для всех функций и методов
        if (progress) progress("MONOSAFE: Z3 contracts and memory bounds");
        for (auto fn : all) if (flow.active.count(fn)) {
            if (!fn->inferredEffects.empty())
                report.activeEffects.push_back({fn->name, fn->line, {fn->inferredEffects.begin(), fn->inferredEffects.end()}});
            analyzeFunction(*fn);
        }
        report.findings = std::move(findings);
        return report;
    }
};
}

Report analyze(const ProgramNode& program, Progress progress, unsigned timeoutMs) {
    return Analysis(timeoutMs).run(program,progress);
}

std::vector<Finding> verify(const ProgramNode& program, unsigned timeoutMs) {
    return analyze(program,{},timeoutMs).findings;
}
}
