#include "memory.h"

namespace monosafe {
void Env::join(const Env& other, const Value& condition) {
    auto different = [](auto& a, auto& b) { return !z3::eq(a,b); };

    auto merge = [&](Scalars& mine, const Scalars& theirs) {
        for (auto it = mine.begin(); it != mine.end();) {
            auto otherIt = theirs.find(it->first);

            // Переменной нет во второй ветке
            if (otherIt == theirs.end()) {
                it = mine.erase(it);
                continue;
            }

            auto& left = it->second;
            const auto& right = otherIt->second;

            // Значения различаются
            if (different(left, right)) {
                // Без условия или при разных типах объединить не можем
                if (!condition || !z3::eq(left.get_sort(), right.get_sort())) {
                    it = mine.erase(it);
                    continue;
                }

                // Сохраняем оба возможных значения
                left = z3::ite(*condition, left, right);
            }

            ++it;
        }
    };
    merge(vars,other.vars);
    merge(floats,other.floats);
    merge(facts,other.facts);
    merge(fields,other.fields);

    std::erase_if(buffers,[&](auto& e) {
        auto it = other.buffers.find(e.first);
        if (it == other.buffers.end()) return true;
        auto& a = e.second; auto& b = it->second;
        if (a.id != b.id && !(a.string && b.string)) return true; // Строка не меняется, какая из двух это будет, не важно
        a.parameter = a.parameter || b.parameter;
        if (different(a.length,b.length)) { // Массив тот же, но одна из веток поменяла его длину
            if (!condition) return true;
            a.length = z3::ite(*condition,a.length,b.length);
        }
        if (a.capacity && (!b.capacity || different(*a.capacity,*b.capacity))) {
            if (condition && b.capacity) a.capacity = z3::ite(*condition,*a.capacity,*b.capacity);
            else a.capacity.reset();
        }
        return false;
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
    return {++serial,stride(type),length,cap,type == "string",true,type};
    /*
    Возвращаем структуру Shape, которая содержит информацию о массиве:
    - уникальный идентификатор serial
    - ширину элементов массива stride(type) в байтах
    - длину массива length
    - опциональную емкость cap
    - флаг string, указывающий, является ли массив строкой
    - флаг parameter, указывающий, является ли массив параметром функции
    - тип массива: массивы разных типов не бывают одним и тем же массивом
    */
}

std::string Memory::cell(const z3::expr& index) {
    pins.push_back(index.simplify());
    uint64_t number = 0;
    if (pins.back().is_numeral_u64(number)) return "[" + std::to_string(number) + "]"; // a[1] одно и то же место, какой бы ширины ни была единица
    return "[#" + std::to_string(Z3_get_ast_id(ctx,pins.back())) + "]";
}

std::string Memory::place(const Node& n, const Eval& eval) {
    if (auto name = placeOf(n); !name.empty()) return name;
    auto access = dynamic_cast<AccessExpression*>(n.get());
    auto place = access ? identifier(access->expression) : "";
    for (auto link = access; link && !place.empty() && link->nextAccess;) {
        auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get());
        if (!next) return "";
        auto type = link==access ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "";
        if (link->notation==".") {
            auto name = identifier(next->expression);
            place = name.empty() ? "" : place + "." + name;
        } else {
            auto index = type.starts_with("array<") ? eval(next->expression) : Value{};
            place = index ? place + cell(*index) : "";
        }
        link = next;
    }
    return place;
}

z3::expr Memory::anyLength(unsigned atMost) {
    auto any = ctx.bv_const(("$len"+std::to_string(++serial)).c_str(),32);
    return z3::ite(any >= 0 && any <= ctx.bv_val(atMost,32),any,ctx.bv_val(0,32));
}

void Memory::ensureShape(const Node& n, Env& env, z3::expr& path, const Eval& eval) {
    auto key = place(n,eval);
    auto type = typeOf(n);
    if (key.empty() || env.buffers.contains(key) || (type != "string" && !type.starts_with("array<"))) return;
    auto id = ++serial;
    auto length = ctx.bv_const(("$len"+std::to_string(id)).c_str(),32);
    path = path && length >= 0;
    env.buffers.emplace(key, Shape{id,stride(type),length,{},type == "string",true,type});
}

std::optional<Shape> Memory::shape(const Node& n, const Env& env, const Eval& eval, const std::string& declared) {
    auto key = place(n,eval);
    if (auto it = env.buffers.find(key); it != env.buffers.end()) return it->second;
    auto string = [&](z3::expr length) { return Shape{++serial,1,length,{},true,false,"string"}; };
    if (auto text = dynamic_cast<StringNode*>(n.get())) return string(ctx.bv_val(static_cast<unsigned>(text->value.size()),32));
    if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->op=="scat" && !b->overload) {
        auto left = shape(b->left,env,eval), right = shape(b->right,env,eval);
        if (!left || !right) return {};
        // Строка длиннее 2^31 - 1 не бывает: склейка остановила бы программу
        auto sum = z3::zext(left->length,1) + z3::zext(right->length,1), most = ctx.bv_val(2147483647,33);
        return string(z3::ite(z3::ule(sum,most),sum,most).extract(31,0));
    }
    if (auto c = callOf(n); c && c->arguments.size()==1 && !custom(c->callee) && (c->callee=="cstr" || c->callee=="toArray" || c->callee.starts_with("toString_"))) {
        if (c->callee=="toArray") {
            auto text = shape(c->arguments[0],env,eval);
            if (!text || !text->string) return {};
            return Shape{++serial,1,text->length,{},false,false,"array<char>"};
        }
        if (c->callee=="toString_char") return string(ctx.bv_val(1,32));
        auto text = c->callee=="cstr" || c->callee=="toString_char_array";
        if (!text) return string(anyLength(40)); // Такой буфер у toString_* в std/strings
        auto source = shape(c->arguments[0],env,eval);
        if (source) return string(source->length);
        return {};
    }
    auto type = declared.starts_with("array<") ? declared : typeOf(n);
    if (!type.starts_with("array<")) return {};
    auto width = stride(type);
    auto list = dynamic_cast<BlockNode*>(n.get());
    if (list || dynamic_cast<NoneNode*>(n.get())) {
        auto count = list ? static_cast<unsigned>(list->statements.size()) : 0;
        auto length = ctx.bv_val(count,32);
        Value cap;
        if (count || width) cap = ctx.bv_val(count ? count : 16/width,32);
        return Shape{++serial,width,length,cap,false,false,type};
    }
    auto call = callOf(n);
    if (call && call->callee=="copy" && call->arguments.size()==1 && !custom("copy")) { // Новый массив той же длины
        auto source = shape(call->arguments[0],env,eval);
        if (source && !source->string) return Shape{++serial,width,source->length,{},false,false,type};
        return {};
    }
    if (call && call->makeElementType && !call->arguments.empty()) {
        auto len = eval(call->arguments.front());
        auto cap = eval(call->arguments.back());
        if (len && len->get_sort().bv_size()==32) return Shape{++serial,width,*len,cap,false,false,type};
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

bool Memory::arrayOp(const CallNode& c, Env& env, const Eval& eval, const Check& check) {
    auto& a = c.arguments;
    if (a.empty()) return false;
    auto& op = c.callee;
    if (c.makeElementType) {
        auto len = eval(a.front()), cap = eval(a.back());
        Value valid;
        if (len && cap) valid = *len >= 0 && *cap >= *len;
        check("make length and capacity",valid,false);
        return true;
    }
    if (op!="push" && op!="pop" && op!="reserve" && op!="resize" && op!="copyInto") return false;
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
        env.dropCells();
        return true;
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
            env.buffers.emplace(identifier(a[0]),Shape{++serial,stride(typeOf(a[0])),*size,{},false,true,typeOf(a[0])});
        return true;
    }
    if (op!="reserve") dst->length = *size;
    if (op=="pop" || op=="resize") env.dropCells();
    if (op!="pop" && dst->capacity) dst->capacity = grown(*dst->capacity,*size);
    env.mutate(*dst);
    return true;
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

Pointer Memory::lent(unsigned width, unsigned bytes) {
    return Pointer{++serial,width,zero(),ctx.bv_val(bytes,64),ctx.bool_val(true),false,false,false,true}; // readOnly значило бы строку с нулём в конце
}

// То же, что pointer, плюс адреса, которые точно живы прямо в этом вызове: addr(переменная) и errno.
// В переменную такой указатель не запоминаем: она может пережить то, на что он смотрит
std::optional<Pointer> Memory::borrowed(const Node& n, const Env& env, const Eval& eval) {
    auto c = callOf(n);
    unsigned size = 0;
    if (c && c->ffiBuiltin=="addr" && c->arguments.size()==1 && !identifier(c->arguments[0]).empty() && c->inferredType) {
        auto type = c->inferredType->toString();
        type = type.starts_with("ptr<") ? type.substr(4,type.size()-5) : "";
        auto record = records.find(type);
        size = record != records.end() ? record->second : scalarSize(type);
    }
    if (c && c->arguments.empty())
        if (auto it = external.find(c->callee); it != external.end() && it->second=="__errno_location") size = 4;
    if (size) return Pointer{++serial,size,zero(),ctx.bv_val(size,64),ctx.bool_val(true),false,false,false,false};
    return pointer(n,env,eval);
}

// buffer и length это номера аргументов. inOut: длина лежит по указателю, и туда же запишут новую
struct Range { size_t buffer, length; bool write, inOut; const char* what; };
struct Signature { size_t arguments; std::vector<Range> ranges; };
static const std::map<std::string,Signature> signatures = {
    {"recv",{4,{{1,2,true,false,"buffer"}}}},
    {"send",{4,{{1,2,false,false,"buffer"}}}},
    {"recvfrom",{6,{{1,2,true,false,"buffer"},{4,5,true,true,"address"}}}},
    {"sendto",{6,{{1,2,false,false,"buffer"},{4,5,false,false,"address"}}}},
    {"connect",{3,{{1,2,false,false,"address"}}}},
    {"bind",{3,{{1,2,false,false,"address"}}}},
    {"accept",{3,{{1,2,true,true,"address"}}}},
    {"getsockname",{3,{{1,2,true,true,"address"}}}},
    {"ms_lookup_next",{3,{{1,2,true,false,"address"}}}},
    {"setsockopt",{5,{{3,4,false,false,"option"}}}}};

static const std::map<std::string,size_t> plain = { // Указателей не берут, память испортить не могут
    {"__errno_location",0}, {"WSAGetLastError",0}, {"WSACleanup",0}, {"close",1}, {"closesocket",1},
    {"ntohs",1}, {"ntohl",1}, {"listen",2}, {"shutdown",2}, {"socket",3},
    // Рантайм std. Указатель сюда приходит из закрытого поля NetSocket, где бывает только null или ответ ms_handle_new,
    // а чужой extern с именем ms_ парсер не пропустит
    {"ms_handle_new",1}, {"ms_handle_enter",1}, {"ms_handle_leave",1}, {"ms_handle_close",1},
    {"ms_connect_deadline",1}, {"ms_socket_blocking",2}, {"ms_connect_wait",4},
    {"ms_cancel_new",0}, {"ms_cancel_set",1}, {"ms_cancel_get",1}, {"ms_lookup_new",4}, {"ms_lookup_run",3}, {"ms_lookup_free",1}};

// Функции C, про которые знаем всё: пишут только туда, куда им дали указатель, и это место мы проверяем. Указатель бывает
// на числа и структуры C, поэтому длину массива MONOSCRIPT они поменять не могут
bool Memory::modeled(const std::string& name) {
    static const std::set<std::string> known{"malloc","free","memcpy","memmove","memcmp","strstr","WSAStartup","getaddrinfo","freeaddrinfo",
                                             "strlen","gmtime_r","qsort",
                                             "addr","data","load","store","ptrNull","ptrAdd"};
    return known.contains(name) || signatures.contains(name) || plain.contains(name);
}

bool Memory::writes(const std::string& name) {
    static const std::set<std::string> silent{"malloc","free","memcmp","strstr","strlen","freeaddrinfo","addr","data","load","ptrNull","ptrAdd"};
    if (silent.contains(name) || plain.contains(name)) return false;
    auto it = signatures.find(name);
    return it==signatures.end() || std::any_of(it->second.ranges.begin(),it->second.ranges.end(),[](auto& range){ return range.write; });
}

// Адрес нужен функции только на время вызова, она его нигде не оставит
bool Memory::borrows(const CallNode& c, size_t argument) const {
    if (c.ffiBuiltin=="load" || c.ffiBuiltin=="store" || c.ffiBuiltin=="ptrNull") return argument==0;
    auto it = external.find(c.callee);
    if (it != external.end() && it->second=="gmtime_r") return argument==0; // Второй адрес она возвращает
    return it != external.end() && (signatures.contains(it->second) || it->second=="memcmp" || it->second=="WSAStartup" ||
                                     it->second=="getaddrinfo");
}

// Что сокеты делают с памятью, по их документации. Ядро не проверит, что буфер и правда такой длины.
bool Memory::socketOp(const CallNode& c, const std::string& name, Env& env, const Eval& eval, const Check& check) {
    auto& a = c.arguments;
    if (auto it = plain.find(name); it != plain.end()) return a.size()==it->second;

    if (name=="WSAStartup" && a.size()==2) { // Пишет WSADATA, на 64-битной Windows это 408 байт
        auto info = borrowed(a[1],env,eval);
        Value valid;
        if (info) valid = info->present && !info->freed && !info->readOnly && info->offset>=0 &&
                          z3::ule(info->offset,info->bytes) && z3::uge(info->bytes-info->offset,408);
        check("WSAStartup buffer bounds and lifetime",valid,true);
        return true;
    }

    auto it = signatures.find(name);
    if (it == signatures.end() || a.size()!=it->second.arguments) return false;

    auto fits = [](const Pointer& p, z3::expr n, bool write) {
        if (p.freed || (write && p.readOnly)) return n==0;
        return n==0 || (p.present && p.offset>=0 && z3::ule(p.offset,p.bytes) && z3::ule(n,p.bytes-p.offset));
    };
    for (auto& range : it->second.ranges) {
        auto target = borrowed(a[range.buffer],env,eval);
        Value length, valid;
        if (!range.inOut) length = bytes64(eval(a[range.length]));
        else if (auto size = callOf(a[range.length]); size && borrowed(a[range.length],env,eval))
            if (auto old = stored.find(size); old != stored.end() && old->second.get_sort().bv_size()==32)
                length = bytes64(old->second);
        if (target && length) valid = fits(*target,*length,range.write);
        check(name+" "+range.what+" bounds and lifetime",valid,true);
    }
    return true;
}

bool Memory::nativeOp(const CallNode& c, const std::string& name, Env& env, const Eval& eval, const Check& check) {
    auto& a = c.arguments;
    if (name=="malloc") return true;
    if (socketOp(c,name,env,eval,check)) return true;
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
        dst = borrowed(a[0],env,eval);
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
    if (name=="strlen" && a.size()==1) { // У string в конце всегда есть ноль, про другую память этого не знаем
        Value valid;
        if (typeOf(a[0])=="string") valid = ctx.bool_val(true);
        else if (dst && dst->readOnly) valid = dst->present && !dst->freed && dst->offset>=0 && z3::ule(dst->offset,dst->bytes);
        check("strlen pointer bounds and lifetime",valid,true);
        return true;
    }
    if (name=="gmtime_r" && a.size()==2) { // time_t и struct tm в 64-битных glibc, musl и macOS
        auto seconds = borrowed(a[0],env,eval), out = borrowed(a[1],env,eval);
        Value valid;
        if (seconds && out) valid = fits(*seconds,ctx.bv_val(8,64),false) && fits(*out,ctx.bv_val(56,64),true);
        check("gmtime_r buffer bounds and lifetime",valid,true);
        return true;
    }
    if (name=="qsort" && a.size()==4 && sorts.contains(&c)) {
        auto count = eval(a[1]);
        Value valid;
        if (dst && count && count->get_sort().bv_size()==64) // Делим, а не умножаем: произведение может переполниться
            valid = fits(*dst,ctx.bv_val(0,64),true) && z3::ule(*count,z3::udiv(dst->bytes - dst->offset,ctx.bv_val(sorts.at(&c),64)));
        check("qsort bounds and lifetime",valid,true);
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
