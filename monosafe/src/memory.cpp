#include "memory.h"

namespace monosafe {
void Env::join(const Env& other, const Value& condition) {
    auto different = [](auto& a, auto& b) { return !z3::eq(a,b); };

    for (auto it = vars.begin(); it != vars.end();) {
        auto otherIt = other.vars.find(it->first);

        // Переменной нет во второй ветке
        if (otherIt == other.vars.end()) {
            it = vars.erase(it);
            continue;
        }

        auto& left = it->second;
        const auto& right = otherIt->second;

        // Значения различаются
        if (different(left, right)) {
            // Без условия или при разных типах объединить не можем
            if (!condition || !z3::eq(left.get_sort(), right.get_sort())) {
                it = vars.erase(it);
                continue;
            }

            // Сохраняем оба возможных значения
            left = z3::ite(*condition, left, right);
        }

        ++it;
    }

    std::erase_if(buffers,[&](auto& e) {
        auto it = other.buffers.find(e.first);
        if (it == other.buffers.end()) return true;
        auto& a = e.second; auto& b = it->second;
        return a.id != b.id || different(a.length,b.length) || bool(a.capacity) != bool(b.capacity)
            || (a.capacity && different(*a.capacity,*b.capacity));
    });
    
    std::erase_if(pointers,[&](auto& e) {
        auto it = other.pointers.find(e.first);
        return it == other.pointers.end() || e.second.id != it->second.id ||
               e.second.freed != it->second.freed || different(e.second.offset,it->second.offset);
    });
}

Shape Memory::parameter(const std::string& name, const std::string& type, z3::expr& path) {
    // чисто добавляет в контекст z3 правила что длина массива не может быть отрицательной
    // и то что длина массива не может превышать его capacity, если она задана
    auto length = ctx.bv_const(("len("+name+")").c_str(),32);
    path = path && length >= 0;
    Value cap;
    if (type != "string") {
        cap = ctx.bv_const(("capacity("+name+")").c_str(),32);
        path = path && *cap >= length;
    }
    return {++serial,stride(type),length,cap,type == "string",true};
    /*
    Возвращаем структуру Shape, которая содержит информацию о массиве:
    - уникальный идентификатор serial
    - ширину элементов массива stride(type) в байтах
    - длину массива length
    - опциональную емкость cap
    - флаг string, указывающий, является ли массив строкой
    - флаг parameter, указывающий, является ли массив параметром функции
    */
}

void Memory::ensureShape(const Node& n, Env& env, z3::expr& path) {
    auto key = identifier(n);
    if (auto access = dynamic_cast<AccessExpression*>(n.get()); access && access->notation == ".") {
        auto field = dynamic_cast<AccessExpression*>(access->nextAccess.get());
        if (field && !field->nextAccess && !identifier(field->expression).empty())
            key = identifier(access->expression) + "." + identifier(field->expression);
    }
    auto type = typeOf(n);
    if (key.empty() || env.buffers.contains(key) || (type != "string" && !type.starts_with("array<"))) return;
    auto id = ++serial;
    auto length = ctx.bv_const(("$len"+std::to_string(id)).c_str(),32);
    path = path && length >= 0;
    env.buffers.emplace(key, Shape{id,stride(type),length,{},type == "string",true});
}

std::optional<Shape> Memory::shape(const Node& n, const Env& env, const Eval& eval, const std::string& declared) {
    auto key = identifier(n);
    if (auto access = dynamic_cast<AccessExpression*>(n.get()); access && access->notation == ".") {
        auto field = dynamic_cast<AccessExpression*>(access->nextAccess.get());
        if (field && !field->nextAccess && !identifier(field->expression).empty())
            key = identifier(access->expression) + "." + identifier(field->expression);
    }
    if (auto it = env.buffers.find(key); it != env.buffers.end()) return it->second;
    if (auto text = dynamic_cast<StringNode*>(n.get()))
        return Shape{++serial,1,ctx.bv_val(static_cast<unsigned>(text->value.size()),32),{},true,false};
    auto type = declared.starts_with("array<") ? declared : typeOf(n);
    if (!type.starts_with("array<")) return {};
    auto width = stride(type);
    auto list = dynamic_cast<BlockNode*>(n.get());
    if (list || dynamic_cast<NoneNode*>(n.get())) {
        auto count = list ? static_cast<unsigned>(list->statements.size()) : 0;
        auto length = ctx.bv_val(count,32);
        Value cap;
        if (count || width) cap = ctx.bv_val(count ? count : 16/width,32);
        return Shape{++serial,width,length,cap,false,false};
    }
    auto call = callOf(n);
    if (call && call->makeElementType && !call->arguments.empty()) {
        auto len = eval(call->arguments.front());
        auto cap = eval(call->arguments.back());
        if (len && len->get_sort().bv_size()==32) return Shape{++serial,width,*len,cap,false,false};
    }
    return {};
}

std::optional<Pointer> Memory::pointer(const Node& n, const Env& env, const Eval& eval) {
    if (auto it = env.pointers.find(identifier(n)); it != env.pointers.end()) return it->second;
    auto c = callOf(n);
    if (!c || c->arguments.empty()) return {};
    auto& arg = c->arguments.front();
    if (c->ffiBuiltin == "data") {
        auto b = shape(arg,env,eval);
        if (!b || !b->width) return {};
        return Pointer{b->id,b->width,zero(),z3::zext(b->length,32)*static_cast<int>(b->width),
                       b->capacity ? *b->capacity > 0 : ctx.bool_val(true),false,b->string,false,b->parameter};
    }
    if (c->ffiBuiltin == "ptrAdd") {
        auto base = pointer(arg,env,eval);
        auto delta = eval(c->arguments.at(1));
        if (!base || !delta || delta->get_sort().bv_size()!=32) return {};
        base->offset = base->offset + z3::sext(*delta,32)*static_cast<int>(base->width);
        return base;
    }
    return {};
}

// Exact growth policy of ms_array_ensure in mono/std/core/rt.d.
static z3::expr grown(z3::expr cap, z3::expr requested) {
    auto max = cap.ctx().bv_val(2147483647,32);
    auto doubled = z3::ite(cap > 1073741823,max,cap*2);
    auto larger = z3::ite(cap < 4,cap.ctx().bv_val(4,32),doubled);
    return z3::ite(requested <= cap,cap,z3::ite(larger < requested,requested,larger));
}

void Memory::arrayOp(const CallNode& c, Env& env, const Eval& eval, const Check& check) {
    auto& a = c.arguments;
    if (a.empty()) return;
    auto& op = c.callee;
    if (c.makeElementType) {
        auto len = eval(a.front()), cap = eval(a.back());
        Value valid;
        if (len && cap) valid = *len >= 0 && *cap >= *len;
        check("make length and capacity",valid,false);
        return;
    }
    if (op!="push" && op!="pop" && op!="reserve" && op!="resize" && op!="copyInto") return;
    auto dst = shape(a[0],env,eval);
    if (op=="copyInto") {
        bool full = a.size()==3;
        auto src = shape(a.at(2),env,eval);
        auto d = eval(a[1]);
        auto s = full ? Value(ctx.bv_val(0,32)) : eval(a.at(3));
        auto count = full ? (src ? Value(src->length) : Value{}) : eval(a.at(4));
        Value valid;
        if (dst && src && d && s && count)
            valid = *d >= 0 && *s >= 0 && *count >= 0 && *d <= dst->length && *s <= src->length &&
                    *count <= dst->length - *d && *count <= src->length - *s;
        check("copyInto bounds",valid,false);
        return;
    }
    Value valid, size;
    if (op=="resize" || op=="reserve") {
        size = eval(a.at(1));
        if (size) valid = *size >= 0;
    } else if (dst) {
        valid = op=="pop" ? dst->length > 0 : dst->length < 2147483647;
        size = op=="pop" ? dst->length - 1 : dst->length + 1;
    }
    check(op+" bounds",valid,false);
    if (!dst || !size) {
        env.invalidate();
        // After a successful resize the length is known even if the old
        // shape was discarded at a loop header. Capacity remains unknown.
        if (op=="resize" && size && !identifier(a[0]).empty())
            env.buffers.emplace(identifier(a[0]),Shape{++serial,stride(typeOf(a[0])),*size,{},false,true});
        return;
    }
    if (op!="reserve") dst->length = *size;
    if (op!="pop" && dst->capacity) dst->capacity = grown(*dst->capacity,*size);
    env.mutate(*dst);
}

static Value bytes64(Value n) {
    if (!n) return {};
    unsigned bits = n->get_sort().bv_size();
    return bits == 64 ? *n : z3::zext(*n,64-bits);
}

std::optional<Pointer> Memory::allocation(const CallNode& call, const Eval& eval) {
    if (call.arguments.size()!=1) return {};
    auto n = bytes64(eval(call.arguments[0]));
    if (!n) return {};
    auto id = ++serial;
    return Pointer{id,1,zero(),*n,ctx.bool_const(("$malloc"+std::to_string(id)).c_str()),true,false,false,false};
}

bool Memory::nativeOp(const CallNode& c, const std::string& name, Env& env, const Eval& eval, const Check& check) {
    auto& a = c.arguments;
    if (name=="malloc") return true;
    if (a.empty()) return false;
    auto dst = pointer(a[0],env,eval);
    if (name=="free") {
        Value valid;
        if (dst) {
            valid = !dst->present || (dst->offset==0 && dst->heap && !dst->freed);
            for (auto& [key,p] : env.pointers) if (p.id==dst->id) p.freed = true;
        }
        check("free ownership and lifetime",valid,true);
        if (!dst) env.pointers.clear();
        return true;
    }
    if (name=="ptrAdd") {
        auto offset = a.size()==2 ? eval(a[1]) : Value{};
        Value valid;
        if (dst && offset && offset->get_sort().bv_size()==32) {
            auto next = dst->offset + z3::sext(*offset,32)*static_cast<int>(dst->width);
            valid = dst->present && !dst->freed && next>=0 && z3::ule(next,dst->bytes);
        }
        check("ptrAdd bounds",valid,true);
        return true;
    }
    auto fits = [](const Pointer& p, z3::expr n, bool write) {
        return p.present && !p.freed && !(write && p.readOnly) && p.offset>=0 &&
               z3::ule(p.offset,p.bytes) && z3::ule(n,p.bytes-p.offset);
    };
    if (name=="load" || name=="store") {
        Value valid;
        if (dst && c.ffiType) {
            auto size = scalarSize(c.ffiType->toString());
            if (size) {
                valid = fits(*dst,ctx.bv_val(size,64),name=="store");
                // load(data(text) + len(text)) reads the terminating NUL.
                if (dst->readOnly && name=="load" && size==1)
                    valid = *valid || dst->offset==dst->bytes;
            }
        }
        check(name+" bounds and lifetime",valid,true);
        return true;
    }
    if (name=="strstr" && a.size()==2) {
        auto src = pointer(a[1],env,eval);
        Value valid;
        if (dst && src)
            valid = dst->present && !dst->freed && dst->offset>=0 && z3::ule(dst->offset,dst->bytes) &&
                    src->present && !src->freed && src->offset>=0 && z3::ule(src->offset,src->bytes);
        check("strstr pointer bounds and lifetime",valid,true);
        return true;
    }
    if ((name!="memcpy" && name!="memmove" && name!="memcmp") || a.size()!=3) return false;
    auto src = pointer(a[1],env,eval);
    auto count = bytes64(eval(a[2]));
    Value valid;
    if (count && dst && src) {
        valid = fits(*dst,*count,name!="memcmp") && fits(*src,*count,false);
        if (name=="memcpy" && dst->id==src->id)
            valid = *valid && (z3::ule(dst->offset+*count,src->offset) || z3::ule(src->offset+*count,dst->offset));
    } else if (count && (dst || src)) {
        auto known = dst ? fits(*dst,*count,name!="memcmp") : fits(*src,*count,false);
        if (known.simplify().is_false()) valid = known;
    }
    check(name+" byte bounds and lifetime",valid,true);
    if (name=="memcpy" && dst && src && dst->id!=src->id &&
        dst->parameter && src->parameter && !src->readOnly)
        check("memcpy non-overlap of borrowed buffers",{},true);
    return true;
}
}
