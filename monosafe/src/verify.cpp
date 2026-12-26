#include <monosafe/verify.h>
#include "flow.h"
#include "memory.h"
#include "addrinfo.h"
#include <bit>
#include <chrono>
#include <cmath>
#include <utility>

namespace monosafe {
namespace {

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

// Явный каст целого в целое: сужение оставляет младшие биты, а в i1 истина это всё, что не ноль
z3::expr cast(z3::expr v, const std::string& from, unsigned width) {
    if (width==1) return v.get_sort().bv_size()==1 ? v : bit(v != 0);
    if (v.get_sort().bv_size() > width) return v.extract(width-1,0);
    return *widen(v,from,width);
}

bool isFloat(const std::string& type) { return type=="float" || type=="f64"; }
z3::expr real(z3::expr v, const std::string& type) { // float <-> f64
    auto sort = type=="float" ? v.ctx().fpa_sort(8,24) : v.ctx().fpa_sort(11,53);
    return z3::eq(v.get_sort(),sort) ? v : z3::fpa_to_fpa(v,sort);
}

// Влезет ли число в целый тип. Дробная часть отбрасывается, поэтому в i8 помещается и -128.9. NaN не помещается никуда
z3::expr fits(const z3::expr& v, const std::string& type) {
    const int width = integerWidth(type);
    if (width==1) return z3::fp_eq(v,v);
    auto edge = [&](double x) { return z3::fpa_to_fpa(v.ctx().fpa_val(x),v.get_sort()); };
    if (isUnsignedTypeName(type)) return v > edge(-1) && v < edge(std::ldexp(1.0,width));
    const double low = -std::ldexp(1.0,width-1);
    const bool exact = width-1 < static_cast<int>(v.get_sort().fpa_sbits()); // Помещается ли low - 1 в мантиссу
    return (exact ? v > edge(low-1) : v >= edge(low)) && v < edge(-low);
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
    // На наших коротких вопросах такая цепочка в несколько раз быстрее обычного решателя. Он остаётся про запас, см. patiently
    z3::solver solver{(z3::tactic(ctx,"simplify") & z3::tactic(ctx,"propagate-values") & z3::tactic(ctx,"solve-eqs") & z3::tactic(ctx,"smt")).mk_solver()};
    z3::solver thorough{ctx};
    std::map<std::string, const FunctionNode*> functions;
    std::vector<const FunctionNode*> methods;
    std::map<std::pair<std::string,std::string>,const FunctionNode*> methodIndex;
    std::set<std::string> globals; // Их может поменять любой вызов
    Scalars members; // Константы внутри enum и namespace: "json.Kind.Null" -> 0
    std::map<const FunctionNode*,unsigned> comparators; // Зовёт их только qsort -> по сколько байт за адресами в аргументах
    std::set<const FunctionNode*> values; // Функции и лямбды, которые где-то берут как значение
    bool foreignValue = false; // Среди них есть такая, чьего кода мы не видим
    std::map<const FunctionNode*,Footprint> footprints;
    mutable std::map<const FunctionNode*,bool> poking; // Пишет ли функция через указатель, сама или через других
    struct Answer { Scalars facts, fields; std::map<std::string,Shape> buffers; }; // Ключи без имени: ".kind", а длина самого ответа под ""
    std::map<const CallNode*,Answer> answers; // Что ensures обещает об объекте, строке или массиве из ответа
    std::map<std::string,std::vector<const VariableAssignNode*>> arrayFields;
    Structs structs;
    std::map<const ASTNode*,CallNode> hidden; // Вызовы, которых в коде не видно: a.op_add(b) у a + b, init() у make<P>(n)
    const FunctionNode* currentFn = nullptr;
    unsigned panicDepth = 0;
    std::vector<Finding> findings;
    Flow flow;
    Memory memory{ctx};
    std::map<std::string,std::string>& external = memory.external;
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
    Layouts layouts;
    bool windows = false; // extern из ws2_32: struct addrinfo там устроена иначе
    std::optional<AddressList> list; // Обход getaddrinfo в текущей функции, если он нам понятен
    std::set<std::string> leaked; // Переменные текущей функции, чей адрес сохранили: их могут менять в обход присваиваний
    std::set<std::string> shared; // Переменные текущей функции, на чей массив или объект может смотреть и кто-то другой
    std::set<std::string> own; // map, который создали в этой функции и никому не отдали: второго имени у него нет
    std::vector<std::pair<Node,const FunctionNode*>> expected; // Вызовы assert_panics и что в них передали
    std::set<const FunctionNode*> panicking; // Лямбды, которые паникуют всегда
    std::set<const ASTNode*> delegated; // Паники из проверок в начале функции: за них отвечает тот, кто её вызвал
    Node written; // Место, в которое пишут или которое проверяют через defined: само оно не читается
    std::map<std::string,unsigned> texts; // Номера строковых литералов
    std::map<std::string,std::pair<Shape,bool>> lasting; // Глобальный массив, который никто не укорачивает; точна ли длина
    std::map<const FunctionNode*,bool> keepers;
    unsigned fresh = 0;
    unsigned uncertainControl = 0;
    unsigned cleanupDepth = 0;
    bool testing = false;   // Функция с @test: её зовёт только ms test, он ловит панику и пишет, что тест не прошёл
    bool asserting = false; // Проверяем assert внутри такой функции
    std::set<std::string> signedInputs;
    // Лёгкая проверка стоит меньше миллисекунды, дорого только ждать решатель, который сдастся по таймауту.
    // Поэтому считаем таймауты, свои у каждой функции: после patience штук ждём меньше, но проверяем всё.
    // Пропускать проверку нельзя: доказуемое нарушение стало бы молчаливым unknown
    static constexpr unsigned maxTimeouts = 100, hurriedMs = 10;
    const unsigned timeoutMs;
    unsigned patience = maxTimeouts;
    unsigned spareMs = 3000;
    // Поиск инвариантов: тело цикла проходим вхолостую, ничего не сообщая
    unsigned silent = 0, effort = 0;
    bool anyElement = false, usedElement = false; // Прочитанный элемент массива считать любым числом своего типа
    using States = std::vector<std::pair<Env,z3::expr>>;
    States* backEdges = nullptr; // Состояния, с которыми continue уходит на новый виток
    States* exits = nullptr;     // И те, с которыми break выходит из цикла
    bool inferring = false; // Искать ли инварианты циклов. Многим функциям они не нужны, см. analyzeFunction
    bool spanning = false; // Произведение дробных нужно для проверки каста: оцениваем, в каких оно границах

    z3::check_result solve(z3::expr* assumption = nullptr) {
        auto answer = assumption ? solver.check(1,assumption) : solver.check();
        if (answer == z3::unknown && patience && !--patience) solver.set("timeout",std::min(timeoutMs,hurriedMs));
        return answer;
    }

    // Последняя попытка: ждём дольше обычного, чтобы ответ не зависел от того, насколько занят компьютер.
    // Лишнее время одно на всю программу
    z3::check_result patiently(const z3::expr& question) {
        const auto limit = std::min(spareMs,10*timeoutMs);
        thorough.reset();
        thorough.add(question);
        thorough.set("timeout",std::max(limit,hurriedMs));
        const auto start = std::chrono::steady_clock::now();
        auto answer = thorough.check();
        const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        spareMs -= std::min<unsigned>(spareMs,static_cast<unsigned>(spent));
        return answer;
    }

    // Дробное в целое
    Value truncated(const Value& number, const std::string& type, const z3::expr& path) {
        if (!number || !always(path,fits(*number,type))) return {};
        const auto width = integerWidth(type);
        ctx.set_rounding_mode(z3::RTZ);
        auto whole = width==1 ? bit(z3::abs(*number) >= z3::fpa_to_fpa(ctx.fpa_val(1.0),number->get_sort())) :
            isUnsignedTypeName(type) ? z3::fpa_to_ubv(*number,width) : z3::fpa_to_sbv(*number,width);
        ctx.set_rounding_mode(z3::RNE);
        return whole;
    }

    // приобразования ast выражение в z3 выражение
    Value eval(const Node& n, const Env& env, const z3::expr& path) {

        // Если выражение не является целочисленным, возвращаем пустое значение
        if (!n || !isIntegerTypeName(typeOf(n))) return {};

        // Получаем ширину целочисленного типа выражения
        auto width = integerWidth(typeOf(n));

        // Обрабатываем литералы чисел
        if (auto num = dynamic_cast<NumberNode*>(n.get()))
            return ctx.bv_val(width==1 ? int64_t{num->value != 0} : num->value, width);

        const auto from = rawType(n);
        if (isFloat(from)) { // Каст дробного: значение знаем, только если оно точно влезло
            return truncated(evalReal(n,env,path),typeOf(n),path);
        }
        if (!isIntegerTypeName(from)) return {};
        auto value = evalRaw(n,env,path);
        return value ? Value(cast(*value,from,width)) : value;
    }

    // Верно ли условие на этом пути всегда
    bool always(const z3::expr& path, const z3::expr& claim) {
        auto simple = claim.simplify();
        if (simple.is_true()) return true;
        solver.reset();
        solver.add(path && !simple);
        return solve() == z3::unsat;
    }

    // Дробное число. Если n приводят к целому, то значение до каста
    Value evalReal(const Node& n, const Env& env, const z3::expr& path) {
        if (!n || !n->inferredType) return {};
        const auto from = rawType(n), to = n->implicitCastTo && isFloat(typeOf(n)) ? typeOf(n) : "";
        if (!isFloat(from) && to.empty()) return {};
        if (auto literal = dynamic_cast<FloatNumberNode*>(n.get())) // Литерал без каста кодген считает в f64, хоть тип у него и float
            return real(ctx.fpa_val(literal->value),to.empty() ? "f64" : to);
        if (auto literal = dynamic_cast<NumberNode*>(n.get())) {
            if (std::abs(static_cast<double>(literal->value)) > 9007199254740992.0) return {}; // 2^53: дальше double округляет
            return real(ctx.fpa_val(static_cast<double>(literal->value)),to.empty() ? from : to);
        }
        if (isIntegerTypeName(from)) {
            auto whole = evalRaw(n,env,path);
            if (!whole) return {};
            auto sort = real(ctx.fpa_val(0.0),to).get_sort();
            return from=="i1" || isUnsignedTypeName(from) ? z3::ubv_to_fpa(*whole,sort) : z3::sbv_to_fpa(*whole,sort);
        }
        if (!isFloat(from)) return {};
        Value value;
        if (auto c = callOf(n)) {
            if (auto it = results.find(c); it != results.end()) value = it->second;
        } else if (auto id = identifier(n); !id.empty()) {
            if (auto it = env.floats.find(id); it != env.floats.end()) value = it->second;
        } else if (auto it = env.fields.find(placeAt(n,env,path)); it != env.fields.end()) value = it->second;
        else if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="cast") {
            const auto inner = typeOf(u->operand);
            if (isFloat(inner)) value = evalReal(u->operand,env,path);
            else if (auto whole = eval(u->operand,env,path)) {
                auto sort = real(ctx.fpa_val(0.0),from).get_sort();
                value = inner=="i1" || isUnsignedTypeName(inner) ? z3::ubv_to_fpa(*whole,sort) : z3::sbv_to_fpa(*whole,sort);
            }
            if (value) value = real(*value,from);
        } else if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="neg") {
            if (auto v = evalReal(u->operand,env,path)) value = -*v;
        } else if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && !b->overload) {
            auto both = operands(*b,env,path);
            if (!both) return {};
            auto& [left,right] = *both;
            if (b->op=="fadd") value = left + right;
            if (b->op=="fsub") value = left - right;
            // Произведение неизвестных дробных Z3 не осиливает, и каждая проверка после него ждёт таймаута
            const auto x = left.simplify(), y = right.simplify();
            const bool known = Z3_is_numeral_ast(ctx,x) && Z3_is_numeral_ast(ctx,y);
            if (known && b->op=="fmul") value = (x * y).simplify();
            if (known && b->op=="fdiv") value = (x / y).simplify();
            if (!known && spanning && (b->op=="fmul" || b->op=="fdiv")) value = between(b->op=="fdiv",x,y,path);
        }
        return value && !to.empty() ? Value(real(*value,to)) : value;
    }

    // В каких границах лежит дробное число. Ищем грубо, среди степеней двойки
    std::optional<std::pair<double,double>> span(const z3::expr& v, const z3::expr& path) {
        if (Z3_is_numeral_ast(ctx,v)) {
            auto exact = real(v,"f64").simplify();
            for (double x : {0.0,1.0}) if (exact.is_app() && z3::eq(exact,ctx.fpa_val(x))) return std::pair{x,x};
            double low = 0, high = 0;
            const auto bits = z3::expr(ctx,Z3_mk_fpa_to_ieee_bv(ctx,exact)).simplify();
            uint64_t raw = 0;
            if (!bits.is_numeral_u64(raw)) return {};
            low = high = std::bit_cast<double>(raw);
            return std::isfinite(low) ? std::optional(std::pair{low,high}) : std::nullopt;
        }
        auto edge = [&](double x) { return z3::fpa_to_fpa(ctx.fpa_val(x),v.get_sort()); };
        for (int power : {10,20,31,53,64}) {
            const double most = std::ldexp(1.0,power);
            auto always = [&](z3::expr claim) { return patiently((path && !claim).simplify())==z3::unsat; }; // Быстрый решатель в дробных слаб
            if (!always(v >= edge(-most) && v <= edge(most))) continue;
            return std::pair{always(v >= edge(0)) ? 0 : -most,most};
        }
        return {};
    }
    // Произведение или частное: любое число в тех границах, куда оно точно попадает
    Value between(bool divided, const z3::expr& x, const z3::expr& y, const z3::expr& path) {
        auto a = span(x,path), b = a ? span(y,path) : a;
        if (!b || (divided && b->first<=0 && b->second>=0)) return {};
        double low = HUGE_VAL, high = -HUGE_VAL;
        for (double left : {a->first,a->second}) for (double right : {b->first,b->second}) {
            const double edge = divided ? left / right : left * right;
            low = std::min(low,edge);
            high = std::max(high,edge);
        }
        if (!(std::abs(low) < 1e30 && std::abs(high) < 1e30)) return {};
        low -= std::abs(low) * 1e-6 + 1e-30; // С запасом на округление float
        high += std::abs(high) * 1e-6 + 1e-30;
        auto edge = [&](double v) { return z3::fpa_to_fpa(ctx.fpa_val(v),x.get_sort()); };
        auto any = ctx.constant(("$about.product"+std::to_string(++fresh)).c_str(),x.get_sort());
        return z3::ite(any >= edge(low) && any <= edge(high),any,edge(0));
    }

    // Обе части дробной операции в общем типе
    std::optional<std::pair<z3::expr,z3::expr>> operands(const BinaryOpNode& b, const Env& env, const z3::expr& path) {
        auto left = evalReal(b.left,env,path), right = evalReal(b.right,env,path);
        if (!left || !right || !isFloat(typeOf(b.left)) || !isFloat(typeOf(b.right))) return {};
        // Смотрим на сами значения: литерал без каста это f64, хоть тип у него и float
        const std::string common = left->get_sort().fpa_sbits()==53 || right->get_sort().fpa_sbits()==53 ? "f64" : "float";
        return std::pair{real(*left,common),real(*right,common)};
    }

    // Когда целая операция останавливает программу
    Value invalid(const std::string& op, const z3::expr& left, const z3::expr& right) {
        const unsigned width = right.get_sort().bv_size();
        if (op=="udiv" || op=="srem" || op=="urem" || (op=="sdiv" && width==1)) return right == 0;
        if (op=="sdiv") return right == 0 || (left == ctx.bv_val(uint64_t{1} << (width-1),width) && right == -1);
        if (op=="shl" || op=="shr" || op=="lshr") return width==1 ? right == 1 : z3::uge(right,static_cast<int>(width));
        if (op=="ipow" && width>1) return right < 0;
        if (op=="ipow" || op=="upow") return ctx.bool_val(false);
        return {};
    }

    static const CallNode* lastCall(const Node& n) { // a.b.method(): ответ это последнее звено
        auto c = callOf(n);
        for (auto link = dynamic_cast<AccessExpression*>(n.get()); link && !c; link = dynamic_cast<AccessExpression*>(link->nextAccess.get()))
            if (!link->nextAccess) c = callOf(link->expression);
        return c;
    }

    // Константа из enum или namespace. Семантика уже подставила полное имя: json.Kind.Null
    Value member(const Node& n) const {
        auto it = members.find(placeOf(n));
        return it==members.end() || (dynamic_cast<AccessExpression*>(n.get()) && dynamic_cast<AccessExpression&>(*n).nextAccess) ? Value{} : it->second;
    }

    std::string placeAt(const Node& n, const Env& env, const z3::expr& path) {
        return memory.place(n,[&](const Node& index){ return eval(index,env,path); });
    }
    // Длина строки или массива, и если это ответ функции
    std::optional<Shape> shapeOf(const Node& n, const Env& env, const z3::expr& path, const std::string& declared = {}) {
        if (auto known = memory.shape(n,env,[&](const Node& arg){ return eval(arg,env,path); },declared)) return known;
        auto it = answers.find(lastCall(n));
        if (it==answers.end()) return {};
        auto whole = it->second.buffers.find("");
        return whole==it->second.buffers.end() ? std::nullopt : std::optional(whole->second);
    }
    // Запоминает прочитанный элемент: a[i], a[i].n. При следующем чтении он тот же, пока в массивы ничего не писали
    void ensureCell(const Node& n, Env& env, z3::expr& path) {
        auto access = dynamic_cast<AccessExpression*>(n.get());
        if (!access || !n->inferredType || !placeOf(n).empty()) return;
        const auto type = rawType(n);
        const bool buffer = type=="string" || type.starts_with("array<");
        if (!isIntegerTypeName(type) && !isFloat(type) && !buffer) return;
        for (auto link = access; link; link = dynamic_cast<AccessExpression*>(link->nextAccess.get())) {
            auto owner = link==access ? access->expression->inferredType : link->inferredType;
            if (link->nextAccess && (!owner || layouts.contains(owner->toString()))) return; // Туда можно писать и через addr
        }
        auto evaluate = [&](const Node& arg){ return eval(arg,env,path); };
        auto key = memory.place(n,evaluate);
        if (nameless(key) || env.fields.contains(key)) return;
        if (buffer) return memory.ensureShape(n,env,path,evaluate);
        auto sort = isFloat(type) ? real(ctx.fpa_val(0.0),type).get_sort() : ctx.bv_sort(integerWidth(type));
        env.fields.emplace(key,ctx.constant(("$about.element"+std::to_string(++fresh)).c_str(),sort));
    }

    // Значение целого выражения до каста
    Value evalRaw(const Node& n, const Env& env, const z3::expr& path) {
        Value value;

        // Обрабатываем вызовы функций и встроенные функции FFI
        auto c = lastCall(n);
        if (c && results.contains(c))
        {
            value = results.at(c);
        }

        else if (auto constant = member(n)) value = constant;
        else if (auto known = factOf(n,env,path)) value = known;

        // Обрабатываем вызовы встроенных функций, которые не являются определенными функциями MONOSCRIPT и имеют один аргумент
        else if (c && !functions.count(c->callee) && c->arguments.size()==1) 
        {
            auto evalArg = [&](const Node& arg){ return eval(arg,env,path); };
            
            if (c->callee=="len" || c->callee=="capacity") 
            {
                if (auto s = shapeOf(c->arguments[0],env,path))
                    value = c->callee=="len" ? Value(s->length) : s->capacity;
                else if (c->callee=="len" && callOf(c->arguments[0])) // Длину ответа функции не знаем, но она не меньше нуля
                    value = z3::zext(ctx.bv_const(("$about"+std::to_string(++fresh)).c_str(),31),1);
            } 
            else if (c->ffiBuiltin=="ptrNull") 
            {
                if (auto known = env.vars.find(nullKey(c->arguments[0])); known != env.vars.end()) value = known->second;
                else if (auto p = memory.pointer(c->arguments[0],env,evalArg)) value = bit(!p->present);
            }
        } 
        // Обрабатываем идентификаторы переменных
        else if (auto id = dynamic_cast<IdentifierNode*>(n.get())) 
        {
            if (auto i = env.vars.find(id->name); i != env.vars.end()) value = i->second;
        } 
        // Поле узла из getaddrinfo: остальные поля в vars не попадают
        else if (auto field = env.vars.find(fieldOf(n)); field != env.vars.end()) value = field->second;
        else if (auto place = placeAt(n,env,path); env.fields.contains(place)) {
            value = env.fields.at(place);
            usedElement = usedElement || place.find('[')!=std::string::npos;
        }
        else if (anyElement && n->inferredType && dynamic_cast<AccessExpression*>(n.get())) {
            usedElement = true;
            auto type = rawType(n);
            if (!isIntegerTypeName(type)) return {};
            value = ctx.bv_const(("$element"+std::to_string(++fresh)).c_str(),integerWidth(type));
        }
        // Обрабатываем унарные операции
        else if (auto u = dynamic_cast<UnaryOpNode*>(n.get())) {
            const auto inner = typeOf(u->operand);
            if (u->op == "cast" && isFloat(inner)) return truncated(evalReal(u->operand,env,path),rawType(n),path);
            auto v = eval(u->operand, env, path);
            if (!v) return {};
            if (u->op == "cast") value = cast(*v,inner,integerWidth(rawType(n)));
            if (u->op == "neg") value = -(*v);
            if (u->op == "not") value = bit(!truth(*v));
            if (u->op == "bnot") value = ~(*v);
        } 
        // Обрабатываем бинарные операции
        else if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && !b->overload) 
        {
            auto a = eval(b->left, env, path);
            auto r = eval(b->right, env, path);

            if (b->op.starts_with("fcmp_")) {
                auto both = operands(*b,env,path);
                if (!both) return {};
                auto& [left,right] = *both;
                if (b->op=="fcmp_eq") return bit(z3::fp_eq(left,right));
                if (b->op=="fcmp_ne") return bit(!z3::fp_eq(left,right));
                if (b->op=="fcmp_slt") return bit(left < right);
                if (b->op=="fcmp_sgt") return bit(left > right);
                if (b->op=="fcmp_sle") return bit(left <= right);
                if (b->op=="fcmp_sge") return bit(left >= right);
                return {};
            }

            if (!a || !r) return {};

            auto common = std::max(a->get_sort().bv_size(), r->get_sort().bv_size());

            // Расширяем или сужаем левый и правый операнды до общей битовой ширины
            auto left = *widen(*a, typeOf(b->left), common);
            auto right = *widen(*r, typeOf(b->right), common);
            if (auto stops = invalid(b->op,left,right)) {
                // в Z3 деление и сдвиг определены всегда. Используем их только когда MONOSCRIPT не может вызвать панику здесь.
                if (!always(path,!*stops)) return {};

                // Если деление безопасно, выполняем его с учетом знака и битовой ширины
                if (b->op == "sdiv") value = common == 1 ? z3::udiv(left, right) : left / right;
                if (b->op == "udiv") value = z3::udiv(left, right);
                if (b->op == "srem") value = common == 1 ? z3::urem(left, right) : z3::srem(left, right);
                if (b->op == "urem") value = z3::urem(left, right);
                if (b->op == "shl") value = z3::shl(left, right);
                if (b->op == "shr") value = z3::ashr(left, right);
                if (b->op == "lshr") value = z3::lshr(left, right);
                if (b->op == "ipow" || b->op == "upow") {
                    uint64_t power = 0; // Неизвестная степень решателю не по силам
                    if (!right.simplify().is_numeral_u64(power) || power > 64) return {};
                    value = ctx.bv_val(1, common);
                    while (power--) value = *value * left;
                }
            } else value = binary(b->op, left, right);
        }
        return value;
    }

    static bool approximate(const z3::expr& root) {
        std::set<unsigned> seen;
        std::vector<z3::expr> work{root};
        while (!work.empty()) {
            auto e = work.back(); work.pop_back();
            if (!e.is_app() || !seen.insert(e.id()).second) continue;
            if (e.num_args()==0 && e.decl().name().kind()==Z3_STRING_SYMBOL && e.decl().name().str().starts_with("$about")) return true;
            for (unsigned i=0; i<e.num_args(); ++i) work.push_back(e.arg(i));
        }
        return false;
    }

    // Решатель сдался. Чаще всего он тонет в умножении и делении двух неизвестных, а доказательству они не нужны:
    // ставим вместо них любые числа. Верно для любых, значит, верно и для настоящих
    bool provenLight(const z3::expr& path, const z3::expr& claim) {
        auto goal = path && !claim;
        z3::expr_vector heavy(ctx), any(ctx);
        std::set<unsigned> seen;
        std::vector<z3::expr> work{goal};
        while (!work.empty()) {
            auto e = work.back(); work.pop_back();
            if (!e.is_app() || !seen.insert(e.id()).second) continue;
            switch (e.decl().decl_kind()) {
                case Z3_OP_BMUL: case Z3_OP_BSDIV: case Z3_OP_BUDIV: case Z3_OP_BSREM: case Z3_OP_BUREM:
                case Z3_OP_BSDIV_I: case Z3_OP_BUDIV_I: case Z3_OP_BSREM_I: case Z3_OP_BUREM_I:
                    if (e.arg(0).is_numeral() || e.arg(1).is_numeral()) break;
                    [[fallthrough]];
                case Z3_OP_FPA_MUL: case Z3_OP_FPA_DIV:
                    heavy.push_back(e);
                    any.push_back(ctx.constant(("$any"+std::to_string(++fresh)).c_str(),e.get_sort()));
                    continue;
                default: break;
            }
            for (unsigned i=0; i<e.num_args(); ++i) work.push_back(e.arg(i));
        }
        if (heavy.empty()) return false;
        solver.reset();
        solver.add(goal.substitute(heavy,any));
        return solve()==z3::unsat;
    }

    std::string example(z3::model model) {
        std::string text;
        for (auto& [name, var] : inputs) {
            auto value = model.eval(z3::bv2int(var, signedInputs.contains(name)), true);
            if (!text.empty()) text += ", ";
            std::string number;
            text += name + "=" + (value.is_numeral(number) ? number : value.to_string());
        }
        return text;
    }

    size_t started = 0; // С какой находки началась текущая функция
    // Быстрый проход уже наткнулся на то, чего без инвариантов не доказать: дальше проверять незачем, функцию пройдём заново
    bool hopeless() const {
        return !inferring && findings.size()>started && findings.back().verdict!=Verdict::Proven && findings.back().verdict!=Verdict::Caught;
    }

    void check(const Node& site, const Node& clause, const std::string& description,
               const z3::expr& path, const Value& condition, bool native = false) {
        if (silent || path.is_false() || hopeless()) return;
        Finding f{Verdict::Unknown, site->line, site->column, clause ? clause->line : -1, description, {}, native};
        if (condition) {
            solver.reset();
            solver.add(path);
            auto test = [&](z3::expr assumption) { return solve(&assumption); };
            auto ok = condition->is_bool() ? *condition : truth(*condition);
            // An unreachable return or short-circuited call is not a proof.
            auto reachable = solve();
            if (reachable == z3::unsat) return;
            auto fail = reachable == z3::sat ? test(!ok) : z3::unknown;
            // Вопрос с предположением Z3 решает по шагам, а заданный целиком сначала упрощает: иногда этого хватает
            auto plain = [&] { return patiently((path && !ok).simplify())==z3::unsat; };
            if (fail == z3::unsat || (fail == z3::unknown && (provenLight(path,ok) || plain()))) f.verdict = Verdict::Proven;
            // Достижимо ли место, решатель не понял, но условие ложно всегда: молчать об этом нельзя
            if (f.verdict == Verdict::Unknown && fail == z3::unknown && ok.simplify().is_false()) f.verdict = Verdict::Possible;
            if (fail == z3::sat) {
                auto model = solver.get_model();
                auto pass = test(ok);
                if (pass == z3::unsat) {
                    // После цикла значения известны не точно: место может оказаться недостижимым
                    f.verdict = uncertainControl || approximate(path) || approximate(ok) ? Verdict::Possible : Verdict::Violated;
                    if (panicDepth && clause && !native) f.verdict = Verdict::Caught;
                }
                if (pass == z3::sat) {
                    f.verdict = Verdict::Possible;
                    f.witness = example(model);
                }
            }
        }
        if (asserting && f.verdict!=Verdict::Proven) f.verdict = Verdict::Caught;
        findings.push_back(std::move(f));
    }

    // A successful checked operation narrows the normal continuation. Native
    // memory operations have no such runtime guarantee.
    void calls(const Node& n, Env& env, z3::expr& path) {
        inside(n,env,path);
        if (!n || path.is_false()) return;
        if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="cast" && isFloat(typeOf(u->operand)) && isIntegerTypeName(rawType(n)))
            castRange(n,evalSpanning(u->operand,env,path),rawType(n),path);
        if (!isFloat(rawType(n)) || !isIntegerTypeName(typeOf(n))) return;
        castRange(n,evalSpanning(n,env,path),typeOf(n),path);
    }
    Value evalSpanning(const Node& n, const Env& env, const z3::expr& path) {
        spanning = true;
        auto number = evalReal(n,env,path);
        spanning = false;
        return number;
    }
    void castRange(const Node& n, const Value& number, const std::string& type, z3::expr& path) {
        auto valid = number ? Value(fits(*number,type)) : Value{};
        if (dynamic_cast<FloatNumberNode*>(n.get()) && valid && valid->simplify().is_true()) return;
        check(n,{},"cast range for " + type,path,valid);
        if (valid) path = path && *valid;
    }

    // Значение, в котором элементы массивов считаются любыми числами. usedElement скажет, были ли такие
    Value anyValue(const Node& n, const Env& env, const z3::expr& path) {
        anyElement = true;
        auto value = eval(n,env,path);
        anyElement = false;
        return value;
    }

    void arithmetic(const Node& n, const BinaryOpNode& b, const Env& env, z3::expr& path) {
        const auto leftType = typeOf(b.left), rightType = typeOf(b.right);
        if (b.pipe || !isIntegerTypeName(leftType) || !isIntegerTypeName(rightType)) return;
        const unsigned width = std::max(integerWidth(leftType),integerWidth(rightType));
        auto zero = ctx.bv_val(0,width);
        if (!invalid(b.op,zero,zero)) return; // Эта операция не останавливает программу никогда
        usedElement = false;
        auto right = anyValue(b.right,env,path);
        if (right) right = widen(*right,rightType,width);
        auto demand = [&](const char* what, Value valid) {
            if (valid && dynamic_cast<NumberNode*>(b.right.get()) && valid->simplify().is_true()) return; // x / 10
            // С любым элементом годится: доказано. Иначе мы просто не знаем, что в нём лежит
            if (valid && usedElement && !holds(path,valid)) valid = {};
            check(n,{},what,path,valid);
            if (valid) path = path && *valid;
        };
        if (b.op=="shl" || b.op=="shr" || b.op=="lshr") return demand("shift amount",right ? Value(!*invalid(b.op,zero,*right)) : right);
        if (b.op=="upow" || (b.op=="ipow" && width==1)) return;
        if (b.op=="ipow") return demand("nonnegative exponent",right ? Value(*right >= 0) : right);
        demand("nonzero divisor",right ? Value(*right != 0) : right);
        if (b.op=="srem" || b.op=="urem") {
            // Сам Z3 выводит это слишком долго: остаток меньше делителя и того же знака, что делимое
            auto x = eval(b.left,env,path), y = eval(b.right,env,path);
            if (!x || !y) return;
            x = widen(*x,leftType,width);
            y = widen(*y,rightType,width);
            if (b.op=="urem") path = path && z3::implies(*y != 0,z3::ult(z3::urem(*x,*y),*y));
            else {
                auto rest = z3::srem(*x,*y);
                path = path && z3::implies(*y > 0,rest < *y && rest > -*y) && z3::implies(*y != 0 && *x >= 0,rest >= 0);
            }
            return;
        }
        if (b.op!="sdiv" || width==1 || !right) return;
        // Самое маленькое число на -1 не делится. Делимого можно и не знать, если делитель точно не -1
        auto left = anyValue(b.left,env,path);
        Value valid = *right != -1;
        if (left) valid = !(*widen(*left,leftType,width) == ctx.bv_val(uint64_t{1} << (width-1),width) && *right == -1);
        else if (!always(path,*valid)) valid = {};
        demand("quotient range",valid);
    }

    bool isLate(const std::string& type, const std::string& name) const {
        auto it = structs.find(type);
        auto body = it==structs.end() ? nullptr : dynamic_cast<BlockNode*>(it->second->body.get());
        if (body) for (auto& member : body->statements)
            if (auto field = dynamic_cast<VariableAssignNode*>(member.get()); field && field->name==name) return field->isLate;
        return false;
    }
    bool nameless(const std::string& place) const { return place.empty() || leaked.contains(rootOf(place)); }
    void learnFactAs(const std::string& key, const z3::sort& sort, Env& env) {
        if (nameless(key.substr(0,key.find('$'))) || env.facts.contains(key)) return;
        env.facts.emplace(key,ctx.constant(("$about."+key+std::to_string(++fresh)).c_str(),sort));
    }
    void learnBit(const std::string& key, Env& env) { learnFactAs(key,ctx.bv_sort(1),env); }
    void learnMap(const std::string& place, Env& env) {
        if (place.empty()) return;
        learnFactAs(place + "$keys",ctx.array_sort(ctx.bv_sort(64),ctx.bool_sort()),env);
        learnFactAs(place + "$ver",ctx.bv_sort(32),env);
    }
    static bool named(const Node& n) { // Ключ, который сравниваем по номеру, а не по значению
        auto type = typeOf(n);
        return type=="string" || type=="char";
    }
    // Заводит имена тому, что узел читает: has(m, k), defined e.name, r.ok, ?r, ключ-строка
    void learnFact(const Node& n, Env& env) {
        if (auto c = callOf(n); c && !functions.contains(c->callee)) {
            if (c->callee=="defined" && c->arguments.size()==1) learnBit(placeOf(c->arguments[0]) + "$set",env);
            if (c->callee=="has" && c->arguments.size()==2) {
                learnMap(placeOf(c->arguments[0]),env);
                learnFact(c->arguments[1],env);
            }
        }
        if (auto place = placeOf(n); !place.empty()) {
            if (named(n)) learnFactAs(place + "$text",ctx.bv_sort(64),env);
            if (auto result = resultOf(n); !result.empty()) learnBit(result + "$ok",env);
        } else if (auto result = resultOf(n); !result.empty()) learnBit(result + "$ok",env);
    }
    // r в r.ok и в ?r
    static std::string resultOf(const Node& n) {
        if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="nullcheck" && typeOf(u->operand).starts_with("result<")) return placeOf(u->operand);
        auto access = dynamic_cast<AccessExpression*>(n.get());
        auto type = access ? typeOf(access->expression) : "";
        for (auto link = access; link; link = dynamic_cast<AccessExpression*>(link->nextAccess.get())) {
            auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get());
            if (link!=access) type = link->inferredType ? link->inferredType->toString() : "";
            if (next && !next->nextAccess && link->notation=="." && link->memberName=="ok" && type.starts_with("result<")) {
                auto place = placeOf(n);
                return place.empty() ? "" : place.substr(0,place.rfind('.'));
            }
        }
        return "";
    }
    // То же для всего выражения, которое calls не обходит: requires, условие проверки в чужой функции
    void prepare(const Node& n, Env& env, z3::expr& path) {
        if (!n || dynamic_cast<LambdaNode*>(n.get())) return;
        ++silent;
        ensureField(n,env);
        ensureCell(n,env,path);
        if (auto c = callOf(n); c && c->callee=="len" && c->arguments.size()==1 && !functions.contains("len"))
            memory.ensureShape(c->arguments[0],env,path,[&](const Node& arg){ return eval(arg,env,path); });
        --silent;
        learnFact(n,env);
        children(n,[&](const Node& child) { if (!dynamic_cast<AccessExpression*>(n.get()) || callOf(child)) prepare(child,env,path); });
    }
    Value factOf(const Node& n, const Env& env, const z3::expr& path) {
        auto known = [&](const std::string& key) -> Value {
            auto it = env.facts.find(key);
            return it==env.facts.end() ? Value{} : it->second;
        };
        if (auto result = resultOf(n); !result.empty()) return known(result + "$ok");
        auto c = callOf(n);
        if (!c || functions.contains(c->callee)) return {};
        if (c->callee=="defined" && c->arguments.size()==1) return known(placeOf(c->arguments[0]) + "$set");
        if (c->callee!="has" || c->arguments.size()!=2) return {};
        auto keys = known(placeOf(c->arguments[0]) + "$keys");
        auto key = keyOf(c->arguments[1],env,path);
        return keys && key ? Value(bit(z3::select(*keys,*key))) : Value{};
    }
    Value keyOf(const Node& n, const Env& env, const z3::expr& path) {
        if (auto text = dynamic_cast<StringNode*>(n.get()))
            return ctx.bv_val(static_cast<uint64_t>(texts.emplace(text->value,texts.size()+1).first->second),64);
        if (isIntegerTypeName(typeOf(n))) {
            auto value = eval(n,env,path);
            return value ? widen(*value,typeOf(n),64) : value;
        }
        auto it = named(n) ? env.facts.find(placeOf(n) + "$text") : env.facts.end();
        return it==env.facts.end() ? Value{} : it->second;
    }
    z3::expr anyKey() { return ctx.bv_const(("$about.key"+std::to_string(++fresh)).c_str(),64); }

    void mapAccess(const Node& n, const std::string& place, const Node& keyNode, Env& env, z3::expr& path) {
        learnMap(place,env);
        learnFact(keyNode,env);
        auto keys = env.facts.find(place + "$keys");
        auto key = keyOf(keyNode,env,path);
        Value present;
        if (!place.empty() && key && keys!=env.facts.end()) present = z3::select(keys->second,*key);
        check(n,{},"key presence" + (place.empty() ? "" : " in " + place),path,present);
        if (present) path = path && *present;
    }
    // Ключ добавили или удалили. Под другим именем это мог быть тот же map
    void changeMap(const std::string& place, const Value& key, bool insert, Env& env) {
        auto k = key ? *key : anyKey();
        auto after = [&](const std::string& name, const Value& same) {
            auto keys = env.facts.find(name + "$keys"), ver = env.facts.find(name + "$ver");
            if (keys==env.facts.end() || ver==env.facts.end()) return;
            auto version = insert ? z3::ite(z3::select(keys->second,k),ver->second,ver->second+1) : ver->second+1;
            auto changed = z3::store(keys->second,k,ctx.bool_val(insert));
            ver->second = same ? z3::ite(*same,version,ver->second) : version;
            keys->second = same ? z3::ite(*same,changed,keys->second) : changed;
        };
        if (!place.empty()) learnMap(place,env);
        std::vector<std::string> names;
        for (auto& [name,_] : env.facts) if (name.ends_with("$keys")) names.push_back(name.substr(0,name.size()-5));
        for (auto& name : names) {
            if (name==place) after(name,{});
            else if (!own.contains(name) && !own.contains(place))
                after(name,ctx.bool_const(("$about.alias"+std::to_string(++fresh)).c_str()));
        }
    }
    // Последним звеном записи m[k] = v: сам map и ключ
    static std::pair<std::string,Node> mapWrite(const ReassignMemberNode& m) {
        auto access = dynamic_cast<AccessExpression*>(m.accessExpression.get());
        auto place = access ? identifier(access->expression) : "";
        auto type = access ? typeOf(access->expression) : "";
        for (auto link = access; auto next = link ? dynamic_cast<AccessExpression*>(link->nextAccess.get()) : nullptr; link = next) {
            if (link!=access) type = link->inferredType ? link->inferredType->toString() : "";
            if (!next->nextAccess) return link->notation=="[]" && type.starts_with("map<") ? std::pair{place,next->expression} : std::pair{std::string{},Node{}};
            auto name = identifier(next->expression);
            place = link->notation=="." && !place.empty() && !name.empty() ? place + "." + name : "";
        }
        return {};
    }
    void forgetMaps(Env& env) {
        std::erase_if(env.facts,[&](const auto& e) {
            return (e.first.ends_with("$keys") || e.first.ends_with("$ver")) && !own.contains(e.first.substr(0,e.first.find('$')));
        });
    }
    // Может ли код добавить или удалить ключ хоть в каком-то map
    bool touchesMaps(const FunctionNode& fn, std::set<const FunctionNode*>& seen) const {
        return seen.insert(&fn).second && touchesMaps(fn.body,seen);
    }
    bool touchesMaps(const Node& n) const {
        std::set<const FunctionNode*> seen;
        return touchesMaps(n,seen);
    }
    bool touchesMaps(const Node& n, std::set<const FunctionNode*>& seen) const {
        if (!n || dynamic_cast<LambdaNode*>(n.get())) return false;
        if (auto m = dynamic_cast<ReassignMemberNode*>(n.get()); m && mapWrite(*m).second) return true;
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload && touchesMaps(*b->overload,seen)) return true;
        if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            if (touchesMaps(access->expression,seen)) return true;
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) {
                auto method = callOf(next->expression);
                if (!method) {
                    if (touchesMaps(next->expression,seen)) return true;
                    continue;
                }
                auto found = methodIndex.find({link==access ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "",method->callee});
                if (found==methodIndex.end() || method->functionValueType || touchesMaps(*found->second,seen)) return true;
                for (auto& arg : method->arguments) if (touchesMaps(arg,seen)) return true;
            }
            return false;
        }
        if (auto c = dynamic_cast<CallNode*>(n.get()); c) {
            if (c->functionValueType || c->calleeValue) return true;
            auto fn = functions.find(c->callee);
            if (fn!=functions.end()) { if (touchesMaps(*fn->second,seen)) return true; }
            else if (c->callee=="del") return true;
            else if (auto type = constructed(*c,structs); !type.empty()) { if (buildTouchesMaps(type,c->init,seen)) return true; }
            else if (c->changesArgument && c->callee!="push" && !external.contains(c->callee))
                for (auto& arg : c->arguments) if (auto t = typeOf(arg); t.starts_with("map<") || t.starts_with("func<")) return true;
        }
        bool found = false;
        children(n,[&](const Node& child) { found = found || touchesMaps(child,seen); });
        return found;
    }
    bool buildTouchesMaps(const std::string& type, const std::string& init, std::set<const FunctionNode*>& seen) const {
        for (auto field : defaults(*structs.at(type))) {
            auto t = field->type ? field->type->toString() : "";
            if (field->expression ? touchesMaps(field->expression,seen) : structs.contains(t) && t!=type && buildTouchesMaps(t,"",seen)) return true;
        }
        auto fn = initOf(*structs.at(type),init);
        return fn && touchesMaps(*fn,seen);
    }

    void findOwn(const FunctionNode& fn) {
        std::map<std::string,bool> fresh;
        std::function<void(const Node&)> scan = [&](const Node& n) {
            if (!n) return;
            auto note = [&](const std::string& name, const Node& value) {
                auto c = callOf(value);
                const bool made = dynamic_cast<BlockNode*>(value.get()) || dynamic_cast<NoneNode*>(value.get()) || (c && c->callee=="copy" && !functions.contains("copy"));
                auto [it,first] = fresh.emplace(name,made);
                if (!first) it->second = it->second && made;
            };
            if (auto v = dynamic_cast<VariableAssignNode*>(n.get()); v && v->type && v->type->toString().starts_with("map<")) note(v->name,v->expression);
            else if (v) fresh.insert_or_assign(v->name,false);
            if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) note(v->name,v->expression);
            if (auto f = dynamic_cast<ForNode*>(n.get())) fresh.insert_or_assign(f->varName,false);
            if (!dynamic_cast<LambdaNode*>(n.get())) children(n,scan);
        };
        scan(fn.body);
        for (auto& [_,name] : fn.parameters) fresh.erase(name);
        for (auto& [_,name] : fn.captures) fresh.erase(name);
        for (auto& [name,made] : fresh)
            if (made && !shared.contains(name) && !leaked.contains(name) && !globals.contains(name) && !handedOver(fn.body,name)) own.insert(name);
    }
    // Отдали ли переменную функции, которая что-то меняет: она могла и поменять её, и сохранить у себя
    bool handedOver(const Node& n, const std::string& name) const {
        auto given = [&](const CallNode& c) { return std::any_of(c.arguments.begin(),c.arguments.end(),[&](auto& arg){ return identifier(arg)==name; }); };
        if (auto access = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if (auto method = callOf(next->expression); method && given(*method)) return true;
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->pipe && mentions(b->left,name)) return true;
        if (auto c = dynamic_cast<CallNode*>(n.get()); c && given(*c)) {
            auto fn = functions.find(c->callee);
            if (c->functionValueType || c->calleeValue || (fn!=functions.end() && mutates(*fn->second))) return true;
            if (fn==functions.end() && c->changesArgument && c->callee!="del") return true;
        }
        bool found = false;
        children(n,[&](const Node& child) { found = found || handedOver(child,name); });
        return found;
    }

    Scalars factsAt(const std::string& place, const Env& env) const {
        Scalars found;
        for (auto& [key,fact] : env.facts)
            if (under(key,place)) found.emplace(key.substr(place.size()),fact);
        return found;
    }
    // Что известно о значении выражения: "$ok" у ok(1), "$keys" у {"a": 1}, ".name$set" у нового объекта
    Scalars factsFrom(const Node& n, const Env& env, const z3::expr& path, unsigned depth = 4) {
        Scalars found;
        if (!n || !depth) return found;
        if (auto place = placeOf(n); !place.empty()) return nameless(place) ? found : factsAt(place,env);
        if (dynamic_cast<StringNode*>(n.get())) found.emplace("$text",*keyOf(n,env,path));
        {
            auto pairs = dynamic_cast<BlockNode*>(n.get()); // {"a": 1}, а у [1, 2] ниже найдётся не пара
            if (pairs || dynamic_cast<NoneNode*>(n.get())) {
                auto keys = z3::const_array(ctx.bv_sort(64),ctx.bool_val(false));
                if (pairs) for (auto& item : pairs->statements) {
                    auto pair = dynamic_cast<KeyValueNode*>(item.get());
                    if (!pair) return found;
                    auto key = keyOf(pair->key,env,path);
                    keys = z3::store(keys,key ? *key : anyKey(),ctx.bool_val(true));
                }
                found.emplace("$keys",keys);
                found.emplace("$ver",ctx.bv_val(0,32));
            }
        }
        auto call = callOf(n);
        if (!call || functions.contains(call->callee) || call->functionValueType || call->calleeValue) return found;
        if (call->callee=="ok" || call->callee=="err") found.emplace("$ok",bit(ctx.bool_val(call->callee=="ok")));
        if (call->callee=="copy" && call->arguments.size()==1 && typeOf(n).starts_with("map<")) {
            auto keys = env.facts.find(placeOf(call->arguments[0]) + "$keys");
            if (keys!=env.facts.end()) {
                found.emplace("$keys",keys->second);
                found.emplace("$ver",ctx.bv_val(0,32));
            }
        }
        auto type = constructed(*call,structs);
        if (type.empty() || type!=call->callee) return found;
        if (auto init = initOf(*structs.at(type),call->init)) { // init мог поменять что угодно, верим только тому, что видно сразу
            for (auto& [field,set] : fills(*init)) found.emplace("." + field + "$set",bit(ctx.bool_val(set)));
            return found;
        }
        if (auto body = dynamic_cast<BlockNode*>(structs.at(type)->body.get()))
            for (auto& member : body->statements)
                if (auto field = dynamic_cast<VariableAssignNode*>(member.get())) {
                    if (field->isLate) found.emplace("." + field->name + "$set",bit(ctx.bool_val(false)));
                    else for (auto& [suffix,fact] : factsFrom(field->expression,Env{},path,depth-1)) found.emplace("." + field->name + suffix,fact);
                }
        return found;
    }

    // Число, о котором ещё ничего не известно: любое, но при каждом чтении одно и то же, пока его не поменяли
    void learn(const std::string& name, const std::string& type, Env& env) {
        if (leaked.contains(name) || env.vars.contains(name) || env.floats.contains(name) || members.contains(name)) return;
        auto id = "$about."+name+std::to_string(++fresh);
        if (isFloat(type)) env.floats.emplace(name,ctx.constant(id.c_str(),real(ctx.fpa_val(0.0),type).get_sort()));
        if (!isIntegerTypeName(type)) return;
        auto value = ctx.bv_const(id.c_str(),integerWidth(type));
        env.vars.emplace(name,value);
        if (silent) return;
        inputs.insert_or_assign(name,value);
        signedInputs.erase(name);
        if (!isUnsignedTypeName(type) && type!="i1") signedInputs.insert(name);
    }

    void inside(const Node& n, Env& env, z3::expr& path) {
        if (!n || path.is_false()) return;
        learnFact(n,env);
        if (auto id = dynamic_cast<IdentifierNode*>(n.get())) {
            if (id->inferredType) learn(id->name,rawType(n),env);
            if (auto it = lasting.find(id->name); it!=lasting.end() && !env.buffers.contains(id->name)) {
                auto shape = it->second.first;
                if (!it->second.second) { // Могли только дописать
                    auto now = memory.anyLength();
                    shape.length = z3::ite(now >= shape.length,now,shape.length);
                }
                env.buffers.emplace(id->name,shape);
            }
            return;
        }
        auto evaluate = [&](const Node& arg) { return eval(arg,env,path); };
        auto obligation = [&](const std::string& label, Value condition, bool native) {
            check(n,{},label,path,condition,native);
            if (!native && condition) path = path && *condition;
        };
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get())) {
            calls(b->left,env,path);
            if (b->overload) {
                calls(b->right,env,path);
                auto& call = hidden.try_emplace(b,b->overload->name,std::vector<Node>{b->right}).first->second;
                checkCall(n,*b->overload,&call,env,path,b->left);
                return;
            }
            if (b->op=="and" || b->op=="or") {
                bool lhs = true;
                auto left = guess(b->left,env,path,lhs);
                Env right = env;
                const auto runs = b->op=="and" ? left : !left; // Дошли ли до правой части
                const auto start = path && runs;
                auto taken = start;
                if (!lhs) ++uncertainControl;
                calls(b->right,right,taken);
                if (!lhs) --uncertainControl;
                // Если дошли, то верно и то, что пообещала вызванная там функция. Остальное и так доказано, решателю оно только мешает
                if (!z3::eq(taken,start) && promises(b->right)) path = path && z3::implies(runs,taken);
                for (auto& [k,s] : right.buffers)
                    if (!env.buffers.contains(k) && !s.capacity && s.parameter && !s.length.is_numeral()) {
                        env.buffers.emplace(k,s);
                        path = path && s.length >= 0;
                    }
                for (auto& [k,v] : right.fields) env.fields.emplace(k,v);
                for (auto& [k,v] : right.vars) env.vars.emplace(k,v);
                for (auto& [k,v] : right.floats) env.floats.emplace(k,v);
                for (auto& [k,v] : right.facts) if (v.is_const() && !v.is_numeral()) env.facts.emplace(k,v); // Только имена: что правая часть поменяла, сюда не идёт
                env.join(right);
            } else {
                calls(b->pipe ? b->pipe : b->right,env,path);
                arithmetic(n,*b,env,path);
            }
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
        if (auto pair = dynamic_cast<KeyValueNode*>(n.get())) {
            calls(pair->key,env,path);
            calls(pair->value,env,path);
            return;
        }
        if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            calls(access->expression,env,path);
            ensureField(n,env);
            auto place = identifier(access->expression); // Что уже прошли: "a", "a.b". Пусто, если место не назвать
            // Идём до конца цепочки: вызов или индекс, который мы пропустили молча, выглядел бы как доказанный
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) {
                const bool head = link==access;
                const auto type = head ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "";
                const bool target = n==written && !next->nextAccess; // Сюда пишут, а не читают
                const auto here = std::exchange(place,link->notation=="." && !place.empty() && !callOf(next->expression) ? place + "." + identifier(next->expression) : "");
                if (link->notation==".") {
                    auto name = next->baseName;
                    if (!target && isLate(type,name)) {
                        if (!here.empty()) learnBit(here + "." + name + "$set",env);
                        auto set = env.facts.find(here + "." + name + "$set");
                        obligation("late field " + name + " being set",set!=env.facts.end() ? Value(truth(set->second)) : Value{},false);
                    }
                    if (type.starts_with("result<") && link->memberName=="value") {
                        if (!here.empty()) learnBit(here + "$ok",env);
                        auto ok = env.facts.find(here + "$ok");
                        obligation(".ok before " + (here.empty() ? "" : here) + ".value",ok!=env.facts.end() ? Value(truth(ok->second)) : Value{},false);
                    }
                }
                if (link->notation=="[]") {
                    calls(next->expression,env,path);
                    if (type.starts_with("map<") && !target) mapAccess(n,here,next->expression,env,path);
                    if (type=="string" || type.starts_with("array<")) {
                        std::optional<Shape> buffer;
                        if (head) buffer = shapeOf(link->expression,env,path);
                        else if (auto it = env.buffers.find(here); it!=env.buffers.end()) buffer = it->second;
                        anyElement = true;
                        usedElement = false;
                        auto index = evaluate(next->expression);
                        anyElement = false;
                        Value valid;
                        if (buffer && index) {
                            auto i = *widen(*index,typeOf(next->expression),64);
                            valid = i>=0 && i<z3::zext(buffer->length,32);
                            // С любым элементом годится: доказано. Иначе мы просто не знаем, что в нём лежит
                            if (usedElement && !holds(path,valid)) valid = {};
                        }
                        obligation("index bounds for " + (here.find('.')==std::string::npos || here.find('[')!=std::string::npos ? access->baseName : here),valid,false);
                        if (auto index = here.empty() || !type.starts_with("array<") ? Value{} : evaluate(next->expression)) place = here + memory.cell(*index);
                    }
                } else if (auto method = callOf(next->expression)) {
                    for (auto& arg : method->arguments) calls(arg,env,path);
                    auto found = methodIndex.find({type,method->callee});
                    if (method->functionValueType) dispatch(n,*method,"method call " + link->memberName,env,path);
                    else if (found == methodIndex.end()) {
                        obligation("method call " + link->memberName,{},false);
                        env.invalidate();
                        forgetMaps(env);
                    } else checkCall(n,*found->second,method,env,path,head ? link->expression : next->expression,false,here);
                }
            }
            if (n!=written) ensureCell(n,env,path);
            return;
        }
        auto call = dynamic_cast<CallNode*>(n.get());
        if (!call) return;
        const bool builtin = !functions.contains(call->callee) && !call->functionValueType && !call->calleeValue;
        auto outer = written;
        if (builtin && call->callee=="defined") written = call->arguments.front(); // Само поле defined не читает
        calls(call->calleeValue,env,path);
        for (auto& arg : call->arguments) calls(arg,env,path);
        written = outer;
        if (builtin && call->callee=="panic") return reachPanic(n,path);
        if (builtin && call->callee=="has" && call->arguments.size()==2) return;
        if (builtin && call->callee=="del" && call->arguments.size()==2) {
            auto place = placeOf(call->arguments[0]);
            mapAccess(n,place,call->arguments[1],env,path);
            changeMap(place,keyOf(call->arguments[1],env,path),false,env);
            return;
        }
        if (call->functionValueType || call->calleeValue) {
            auto targets = flow.callbacks.find(call);
            if (targets == flow.callbacks.end()) {
                return dispatch(n,*call,"indirect call",env,path);
            }
            if (targets->second.size()==1) {
                auto fn = targets->second.front();
                checkCall(n,*fn,call,env,path,{});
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
            Footprint changed;
            bool maps = false;
            for (auto fn : targets->second) if (mutates(*fn)) {
                include(changed,footprintOf(*fn));
                std::set<const FunctionNode*> seen;
                maps = maps || touchesMaps(*fn,seen);
            }
            changedOutside(env,maps,changed,reachOf(*call,{}, {}, stores(targets->second)));
            return;
        }
        if (external.count(call->callee) || !call->ffiBuiltin.empty()) {
            bool foreign = external.count(call->callee);
            auto name = foreign ? external.at(call->callee) : call->ffiBuiltin;
            // Once scalar storage escapes through addr(), direct assignments
            // are no longer the only way its value can change.
            if (call->ffiBuiltin=="addr" && !call->arguments.empty()) {
                memory.stored.erase(call);
                if (auto value = evaluate(call->arguments.front())) memory.stored.emplace(call,*value);
                env.forget(identifier(call->arguments.front()));
            }
            if (!addressListOp(*call,name,env,path,evaluate,obligation) &&
                !memory.nativeOp(*call,name,env,evaluate,obligation) && foreign) {
                obligation("unmodeled FFI call " + call->callee,{},true);
                env.invalidate();
            }
            env.dropCells(); // Через указатель пишут и в элементы
            return;
        }
        auto found = functions.find(call->callee);
        if (found == functions.end()) {
            if (call->callee=="len" && call->arguments.size()==1)
                memory.ensureShape(call->arguments[0],env,path,evaluate);
            const Check assumed = [&](const std::string&, Value condition, bool) { if (condition) path = path && *condition; };
            if (!memory.arrayOp(*call,env,evaluate,delegated.contains(call) ? assumed : Check(obligation)) && call->changesArgument) changedOutside(env,touchesMaps(n));
            auto type = constructed(*call,structs);
            if (type.empty()) return;
            // Собираем объект под временным именем: что про него узнали, станет ответом вызова
            const auto place = type==call->callee && !layouts.contains(type) ? "$new" + std::to_string(++fresh) : "";
            answers.erase(call);
            construct(n,type,*call,env,path,place);
            if (place.empty()) return;
            answers.insert_or_assign(call,about(place,env));
            env.forget(place);
            return;
        }
        checkCall(n,*found->second,call,env,path,{});
    }

    // Создание объекта: сначала значения полей, потом init. И то и другое это обычный код, он может поменять что угодно
    // place: имя нового объекта. Пусто, если их много или следить за ним нельзя
    void construct(const Node& n, const std::string& type, const CallNode& call, Env& env, z3::expr& path, const std::string& place = {}) {
        for (auto field : defaults(*structs.at(type))) {
            auto t = field->type ? field->type->toString() : "";
            const auto where = place.empty() || layouts.contains(type) ? "" : place + "." + field->name;
            if (!field->expression) {
                if (structs.contains(t)) construct(n,t,hidden.try_emplace(field,t,std::vector<Node>{}).first->second,env,path,layouts.contains(t) ? "" : where);
                continue;
            }
            Env own; // Локальных переменных того, кто создаёт объект, значение поля не видит
            own.vars = constants;
            calls(field->expression,own,path);
            if (changes(field->expression)) changedOutside(env,touchesMaps(field->expression),footprintOf(field->expression),{[](auto&){ return false; },[](auto&){ return false; }});
            if (!where.empty()) put(where,valueOf(field->expression,t,own,path),env);
        }
        if (auto body = dynamic_cast<BlockNode*>(structs.at(type)->body.get()); body && !place.empty())
            for (auto& member : body->statements)
                if (auto field = dynamic_cast<VariableAssignNode*>(member.get()); field && field->isLate)
                    env.facts.emplace(place + "." + field->name + "$set",bit(ctx.bool_val(false)));
        auto init = initOf(*structs.at(type),call.init);
        if (!init) return;
        // У make<P>(n) и resize(a, n) аргументы свои, init их не получает
        auto& args = call.callee==type ? call : hidden.try_emplace(&call,"init",std::vector<Node>{}).first->second;
        checkCall(n,*init,&args,env,path,n,true,place);
    }

    // Всё, что известно об этом месте, но без его имени
    static Answer about(const std::string& place, const Env& env) {
        Answer found;
        auto take = [&](auto& from, auto& to) { for (auto& [key,value] : from) if (key==place || under(key,place)) to.emplace(key.substr(place.size()),value); };
        take(env.facts,found.facts);
        take(env.fields,found.fields);
        take(env.buffers,found.buffers);
        return found;
    }
    static void put(const std::string& place, const Answer& known, Env& env) {
        for (auto& [suffix,fact] : known.facts) env.facts.emplace(place + suffix,fact);
        for (auto& [suffix,field] : known.fields) env.fields.emplace(place + suffix,field);
        for (auto& [suffix,buffer] : known.buffers) env.buffers.emplace(place + suffix,buffer);
    }
    // Что положат в поле или элемент такого типа: число под "", длина, числа и длины внутри
    Answer valueOf(const Node& n, const std::string& declared, const Env& env, const z3::expr& path, unsigned depth = 3) {
        Answer found;
        const auto type = scalar(declared);
        if (isIntegerTypeName(type)) {
            auto value = eval(n,env,path);
            if (auto wide = value ? widen(*value,typeOf(n),integerWidth(type)) : value) found.fields.emplace("",*wide);
        } else if (isFloat(type)) {
            auto value = isFloat(typeOf(n)) ? evalReal(n,env,path) : Value{};
            if (value) found.fields.emplace("",real(*value,type));
        } else if (type=="string") {
            if (auto text = shapeOf(n,env,path,type)) found.buffers.emplace("",*text);
        } else if (type.starts_with("array<") && (dynamic_cast<BlockNode*>(n.get()) || dynamic_cast<NoneNode*>(n.get()))) {
            if (auto whole = memory.shape(n,env,[&](const Node& arg){ return eval(arg,env,path); },type)) found.buffers.emplace("",*whole);
            if (auto list = dynamic_cast<BlockNode*>(n.get()); list && depth && list->statements.size()<=16)
                for (size_t i=0; i<list->statements.size(); ++i) {
                    auto inner = valueOf(list->statements[i],type.substr(6,type.size()-7),env,path,depth-1);
                    for (auto& [_,buffer] : inner.buffers) if (!buffer.string) buffer.parameter = true; // До него можно дойти и через элемент
                    Env cells;
                    put(memory.cell(ctx.bv_val(static_cast<unsigned>(i),32)),inner,cells);
                    found.fields.insert(cells.fields.begin(),cells.fields.end());
                    found.buffers.insert(cells.buffers.begin(),cells.buffers.end());
                }
        } else if (auto it = answers.find(callOf(n)); it!=answers.end() && structs.contains(type)) {
            found = it->second;
        }
        return found;
    }

    // Кому этот вызов показывает переменные того, кто зовёт
    Env::Reach reachOf(const CallNode& call, const Node& receiver, const std::string& place, bool keeps) const {
        return {[&call,receiver,place](const std::string& root) {
            if (rootOf(place)==root || (!callOf(receiver) && mentions(receiver,root))) return true;
            return std::any_of(call.arguments.begin(),call.arguments.end(),[&](auto& arg){ return !plain(typeOf(arg)) && mentions(arg,root); });
        },[keeps](auto&){ return keeps; }};
    }
    // Может ли функция оставить себе объект, который ей показали: положить его в поле, в массив, в глобальную переменную
    bool stores(const FunctionNode& fn) {
        auto [it,first] = keepers.emplace(&fn,true); // Пока не разобрались, считаем, что может: так и рекурсия не страшна
        if (first) it->second = stores(fn.body);
        return it->second;
    }
    bool stores(const std::vector<const FunctionNode*>& all) { return std::any_of(all.begin(),all.end(),[&](auto fn){ return stores(*fn); }); }
    static bool carries(const Node& n) { // Есть ли в значении чей-то объект
        if (!n || dynamic_cast<StringNode*>(n.get())) return false;
        if (dynamic_cast<LambdaNode*>(n.get())) return true;
        if (!identifier(n).empty() || (dynamic_cast<AccessExpression*>(n.get()) && !callOf(n))) return !plain(typeOf(n));
        bool found = false;
        children(n,[&](const Node& child) { found = found || carries(child); });
        return found;
    }
    bool stores(const Node& n) {
        if (!n) return false;
        if (dynamic_cast<LambdaNode*>(n.get())) return true;
        if (auto m = dynamic_cast<ReassignMemberNode*>(n.get()); m && carries(m->expression)) return true;
        if (auto v = dynamic_cast<VariableReassignNode*>(n.get()); v && globals.contains(v->name) && carries(v->expression)) return true;
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload && stores(*b->overload)) return true;
        if (auto access = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if (auto method = callOf(next->expression)) {
                    auto found = methodIndex.find({link==access ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "",method->callee});
                    if (found==methodIndex.end() || method->functionValueType || stores(*found->second)) return true;
                }
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            auto fn = functions.find(c->callee);
            if (c->functionValueType || c->calleeValue) return true;
            if (fn!=functions.end()) { if (stores(*fn->second)) return true; }
            else if (external.contains(c->callee) || !c->ffiBuiltin.empty()) return true;
            else if (auto type = constructed(*c,structs); !type.empty()) return true;
            else if (c->callee=="push") { if (c->arguments.size()!=2 || carries(c->arguments[1])) return true; }
            else if (c->changesArgument && c->callee!="pop" && c->callee!="reserve" && c->callee!="resize" && c->callee!="del" &&
                     (c->callee!="copyInto" || !scalarSize(elementOf(typeOf(c->arguments[0]))))) return true;
        }
        bool found = false;
        children(n,[&](const Node& child) { found = found || stores(child); });
        return found;
    }
    // Отдают ли здесь переменную тому, кто может её себе оставить. Что делает сам этот код, уже учёл findShared
    bool hands(const Node& n, const std::string& root) {
        if (!n || dynamic_cast<LambdaNode*>(n.get())) return false;
        auto given = [&](const CallNode& c) { return std::any_of(c.arguments.begin(),c.arguments.end(),[&](auto& arg){ return !plain(typeOf(arg)) && mentions(arg,root); }); };
        auto value = [&](const CallNode& c) {
            auto known = flow.callbacks.find(&c);
            auto targets = known!=flow.callbacks.end() ? std::optional(known->second) : candidates(c);
            return !targets || stores(*targets);
        };
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload && (mentions(b->left,root) || mentions(b->right,root)) && stores(*b->overload)) return true;
        if (auto access = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if (auto method = callOf(next->expression); method && (mentions(access->expression,root) || given(*method))) {
                    auto found = methodIndex.find({link==access ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "",method->callee});
                    if (method->functionValueType ? value(*method) : found==methodIndex.end() || stores(*found->second)) return true;
                }
        if (auto c = dynamic_cast<CallNode*>(n.get()); c && given(*c)) {
            auto fn = functions.find(c->callee);
            if (c->functionValueType || c->calleeValue ? value(*c) : fn!=functions.end() ? stores(*fn->second) : external.contains(c->callee) || !constructed(*c,structs).empty()) return true;
        }
        bool found = false;
        children(n,[&](const Node& child) { found = found || hands(child,root); });
        return found;
    }
    static std::string elementOf(const std::string& type) { return type.starts_with("array<") ? type.substr(6,type.size()-7) : ""; }

    void forgetChanged(const Node& n, Env& env) {
        std::function<void(const Node&)> names = [&](const Node& n) {
            if (auto v = dynamic_cast<VariableAssignNode*>(n.get())) env.forget(v->name);
            if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) env.forget(v->name);
            if (auto f = dynamic_cast<ForNode*>(n.get())) env.forget(f->varName);
            if (auto a = dynamic_cast<AttemptNode*>(n.get())) for (auto& name : {a->errorName,a->panicName}) if (!name.empty()) env.forget(name);
            if (!dynamic_cast<LambdaNode*>(n.get())) children(n,names);
        };
        names(n);
        const bool maps = touchesMaps(n);
        changedOutside(env,maps,footprintOf(n),{[&](auto& root){ return touches(n,root); },[&](auto& root){ return hands(n,root); }});
        if (maps) forgetMapsIn(n,env);
        env.pointers.clear();
        std::erase_if(env.vars,[](auto& e){ return e.first.find_first_of(".$")!=std::string::npos; }); // Узлы getaddrinfo
    }
    // Какие map могли поменять в самом этом куске кода
    void forgetMapsIn(const Node& n, Env& env) {
        std::erase_if(env.facts,[&](const auto& e) {
            auto place = e.first.substr(0,e.first.find('$'));
            return (e.first.ends_with("$keys") || e.first.ends_with("$ver")) && (place.find_first_of(".[")!=std::string::npos || touches(n,place));
        });
    }

    // maps: мог ли этот код поменять чей-то map
    void changedOutside(Env& env, bool maps = true, const Footprint& changed = {.all = true}, const Env::Reach& reach = {}) {
        env.change(changed,reach,[&]{ return memory.anyLength(); });
        if (maps) forgetMaps(env);
        for (auto& name : globals) env.forget(name);
    }

    // Значение поля узнаём при первом чтении. Поля @repr(C) не помним: их можно менять через addr
    void ensureField(const Node& n, Env& env) {
        auto key = placeOf(n);
        auto access = dynamic_cast<AccessExpression*>(n.get());
        if (!access || key.empty() || env.fields.contains(key) || env.vars.contains(key) || !n->inferredType || member(n)) return;
        auto type = rawType(n);
        if ((!isIntegerTypeName(type) && !isFloat(type)) || !access->expression->inferredType ||
            layouts.contains(access->expression->inferredType->toString())) return;
        for (auto link = dynamic_cast<AccessExpression*>(access->nextAccess.get()); link; link = dynamic_cast<AccessExpression*>(link->nextAccess.get()))
            if (link->nextAccess && (!link->inferredType || layouts.contains(link->inferredType->toString()))) return;
        if (isFloat(type)) {
            env.fields.emplace(key,ctx.constant(("$about."+key+std::to_string(++fresh)).c_str(),real(ctx.fpa_val(0.0),type).get_sort()));
            return;
        }
        auto value = ctx.bv_const(("$about."+key+std::to_string(++fresh)).c_str(),integerWidth(type));
        env.fields.emplace(key,value);
        if (silent) return;
        inputs.insert_or_assign(key,value); // Чтобы пример в предупреждении показал и поле
        if (!isUnsignedTypeName(type) && type!="i1") signedInputs.insert(key);
    }

    // Про узлы списка помним в vars: "p$null" пуст ли указатель, "entry.length" длина адреса, "$live" жив ли список
    static std::string nullKey(const Node& n) {
        auto name = identifier(n).empty() ? fieldOf(n) : identifier(n);
        return name.empty() ? "" : name + "$null";
    }
    z3::expr unknownBits(unsigned bits) {
        return ctx.bv_const(("$list"+std::to_string(++fresh)).c_str(),bits);
    }

    void assignNode(const std::string& name, const Node& expr, Env& env) {
        if (!list) return;
        auto set = [&](const std::string& key, const Value& value) {
            env.vars.erase(key);
            if (value) env.vars.emplace(key,*value);
        };
        if (list->nodes.contains(name)) {
            Value null;
            if (dynamic_cast<NullNode*>(expr.get())) null = bit(ctx.bool_val(true));
            else if (auto it = env.vars.find(nullKey(expr)); it != env.vars.end()) null = it->second;
            set(name + "$null",null);
        } else if (list->entries.contains(name)) {
            set(name + "." + list->length,unknownBits(list->lengthWidth));
            set(name + "." + list->address + "$null",unknownBits(1));
            set(name + "." + list->next + "$null",unknownBits(1));
        }
    }

    // Верим документации getaddrinfo так же, как malloc: при ответе 0 список есть и живёт до freeaddrinfo,
    // а в каждом узле address смотрит на length байт
    bool addressListOp(const CallNode& c, const std::string& name, Env& env, z3::expr& path, const Eval& evaluate, const Check& obligation) {
        auto live = env.vars.find("$live");
        auto known = [&](const std::string& key) -> Value {
            auto it = env.vars.find(key);
            return it == env.vars.end() ? Value{} : it->second;
        };
        if (name=="getaddrinfo" && c.arguments.size()==4 && c.inferredType && c.inferredType->toString()=="i32") {
            // Строка языка всегда кончается нулём, про чужой ptr<char> этого не знаем
            for (int i : {0,1})
                if (!c.arguments[i]->inferredType || c.arguments[i]->inferredType->toString()!="string") return false;
            for (auto [i,size,what] : {std::tuple{2,48,"hints"},std::tuple{3,8,"output"}}) {
                Value valid;
                if (i==2 && dynamic_cast<NullNode*>(c.arguments[i].get())) valid = ctx.bool_val(true);
                else if (auto p = memory.borrowed(c.arguments[i],env,evaluate))
                    valid = p->present && !p->freed && !p->readOnly && p->offset>=0 && z3::ule(p->offset,p->bytes) &&
                            z3::uge(p->bytes-p->offset,size);
                obligation(std::string("getaddrinfo ") + what + " bounds and lifetime",valid,true);
            }
            auto code = unknownBits(32);
            results.insert_or_assign(&c,code);
            if (list && list->query==&c) {
                auto null = unknownBits(1);
                path = path && (code!=0 || !truth(null));
                env.vars.insert_or_assign("$live",bit(code==0));
                env.vars.insert_or_assign(list->head + "$null",null);
            }
            return true;
        }
        if (name=="freeaddrinfo" && c.arguments.size()==1) {
            const bool head = list && identifier(c.arguments[0])==list->head;
            obligation("freeaddrinfo ownership and lifetime",head && live != env.vars.end() ? Value(truth(live->second)) : Value{},true);
            env.vars.erase("$live");
            if (head) env.vars.emplace("$live",bit(ctx.bool_val(false)));
            else env.pointers.clear();
            return true;
        }
        if (c.ffiBuiltin!="load" || !list || c.arguments.size()!=1 || !c.ffiType) return false;
        auto& arg = c.arguments[0];
        const bool node = list->nodes.contains(identifier(arg));
        auto field = fieldOf(arg);
        auto entry = field.substr(0,field.find('.'));
        if (!node && (!list->entries.contains(entry) || field!=entry+"."+list->address)) return false;
        auto null = known(nullKey(arg));
        Value valid;
        if (live != env.vars.end() && null) valid = truth(live->second) && !truth(*null);
        if (!node) {
            auto type = c.ffiType->toString();
            auto size = memory.records.contains(type) ? memory.records.at(type) : scalarSize(type);
            auto length = known(entry + "." + list->length);
            if (valid && length && size) valid = *valid && z3::uge(*length,ctx.bv_val(size,list->lengthWidth));
            else valid = {};
        }
        obligation("load bounds and lifetime",valid,true);
        return true;
    }

    // Параметры fn так, как их видит этот вызов. place: имя получателя, если оно есть
    Env bindArguments(const FunctionNode& fn, const CallNode* call, Env& env, const z3::expr& path, const Node& receiver, const std::string& place) {
        auto evaluate = [&](const Node& arg) { return eval(arg,env,path); };
        Env args = entryEnv(fn);
        const size_t offset = receiver ? 1 : 0;
        auto object = [&](const std::string& name, const Scalars& known, const std::string& from) {
            for (auto& [suffix,fact] : known) args.facts.emplace(name + suffix,fact);
            if (from.empty()) return;
            for (auto& [key,field] : env.fields)
                if (under(key,from)) args.fields.emplace(name + key.substr(from.size()),field);
            for (auto& [key,shape] : env.buffers)
                if (under(key,from)) args.buffers.emplace(name + key.substr(from.size()),shape);
        };
        if (receiver) object("self",place.empty() ? Scalars{} : factsAt(place,env),place.empty() ? identifier(receiver) : place);
        for (size_t i = offset; i < fn.parameters.size(); ++i) {
            auto& arg = call->arguments[i-offset];
            object(fn.parameters[i].second,factsFrom(arg,env,path),placeOf(arg));
            if (auto it = answers.find(lastCall(arg)); it!=answers.end() && placeOf(arg).empty()) put(fn.parameters[i].second,it->second,args);
        }
        for (size_t i = offset; i < fn.parameters.size(); ++i) {
            auto& [declared,name] = fn.parameters[i];
            const auto type = scalar(declared->toString());
            auto& arg = call->arguments[i-offset];
            if (auto s = shapeOf(arg,env,path,type)) args.buffers.insert_or_assign(name,*s);
            if (isFloat(type)) {
                if (std::any_of(call->arguments.begin()+(i-offset),call->arguments.end(),[&](auto& next){ return changes(next); })) continue;
                if (auto v = evalReal(arg,env,path); v && isFloat(typeOf(arg))) args.floats.emplace(name,real(*v,type));
                continue;
            }
            if (!isIntegerTypeName(type)) continue;
            // Число посчитали до того, как следующий аргумент поменял массив: check(len(a), pop(a))
            if (std::any_of(call->arguments.begin()+(i-offset),call->arguments.end(),[&](auto& next){ return changes(next); })) continue;
            if (type=="i1") { // Условие для assert: понятна может быть только его часть
                bool exact = true;
                args.vars.emplace(name,bit(guess(arg,env,path,exact)));
            } else if (auto v = evaluate(arg))
                if (auto w = widen(*v,typeOf(arg),integerWidth(type))) args.vars.emplace(name,*w);
        }
        return args;
    }

    void checkCall(const Node& n, const FunctionNode& fn, const CallNode* call,
                   Env& env, z3::expr& path, const Node& receiver, bool created = false, const std::string& place = {}) {
        const size_t offset = receiver ? 1 : 0;
        results.erase(call);
        if (fn.parameters.size()!=call->arguments.size()+offset) {
            check(n,{},"call " + fn.name,path,{});
            env.invalidate();
            forgetMaps(env);
            return;
        }
        Env args = bindArguments(fn,call,env,path,receiver,place);
        for (auto& pre : fn.contracts.pre) {
            prepare(pre,args,path);
            auto cond = eval(pre,args,path);
            check(n,pre,"requires in " + fn.name,path,cond);
            if (cond) path = path && truth(*cond);
        }
        for (auto& [_,expr] : fn.contracts.snapshots) prepare(expr,args,path);
        const auto answer = scalar(fn.returnType->toString());
        // Функция из одного return: ответ это само выражение, посчитанное с этими аргументами
        if (auto body = dynamic_cast<BlockNode*>(fn.body.get()); body && body->statements.size()==1 && isIntegerTypeName(answer))
            if (auto ret = dynamic_cast<ReturnNode*>(body->statements.front().get()); ret && !changes(ret->expression)) {
                prepare(ret->expression,args,path);
                if (auto value = eval(ret->expression,args,path))
                    if (auto wide = widen(*value,typeOf(ret->expression),integerWidth(answer))) results.insert_or_assign(call,*wide);
            }
        std::optional<Shape> text; // То же для строки: [string]build() -> cstr(self.buffer)
        if (auto body = dynamic_cast<BlockNode*>(fn.body.get()); body && body->statements.size()==1 && answer=="string")
            if (auto ret = dynamic_cast<ReturnNode*>(body->statements.front().get()); ret && !changes(ret->expression)) text = shapeOf(ret->expression,args,path);
        if (flow.guarded.contains(&fn) && !silent && !path.is_false() && !call->arguments.empty()) {
            auto lambda = dynamic_cast<LambdaNode*>(call->arguments.front().get());
            auto name = dynamic_cast<IdentifierNode*>(call->arguments.front().get());
            if (!testing) expected.emplace_back(n,lambda ? lambda->lifted.get() : name ? name->referencedFunction.get() : nullptr);
        }
        asserting = testing;
        guards(fn,args,path,n,!delegated.contains(call));
        asserting = false;
        // Что узнали про параметры внутри, верно и для того, что в них передали
        auto learned = [&](const Env& known, const std::string& from, const std::string& name, bool same) {
            if (nameless(from)) return;
            auto mine = [&](const std::string& key) { return under(key,name); };
            for (auto& [key,fact] : known.facts) if (mine(key)) env.facts.emplace(from + key.substr(name.size()),fact);
            for (auto& [key,field] : known.fields) if (mine(key)) env.fields.emplace(from + key.substr(name.size()),field);
            for (auto& [key,shape] : known.buffers) if (mine(key) || (key==name && same)) env.buffers.emplace(from + key.substr(name.size()),shape);
        };
        auto sameType = [&](size_t i) { return bare(typeOf(call->arguments[i-offset]))==bare(fn.parameters[i].first->toString()); }; // А не приведённый к string
        // Поле посчитали до того, как следующий аргумент положил в него другое: f(o.text, change(o))
        auto settled = [&](size_t i) {
            return placeOf(call->arguments[i]).find('.')==std::string::npos || std::none_of(call->arguments.begin()+i,call->arguments.end(),[&](auto& next){ return changes(next); });
        };
        const bool calm = std::none_of(call->arguments.begin(),call->arguments.end(),[&](auto& arg){ return changes(arg); });
        if (receiver && (calm || place.find('.')==std::string::npos)) learned(args,place,"self",false);
        for (size_t i = offset; i < fn.parameters.size(); ++i) if (settled(i-offset)) learned(args,placeOf(call->arguments[i-offset]),fn.parameters[i].second,sameType(i));
        const bool outside = mutates(fn,created);
        const bool changed = outside || (created && !place.empty());
        if (changed && !outside) { // init поменял только свой новый объект
            Env fresh;
            put(place,about(place,env),fresh);
            env.forget(place);
            std::set<const FunctionNode*> seen;
            fresh.change(footprintOf(fn),{[](auto&){ return true; },[&](auto&){ return stores(fn); }},[&]{ return memory.anyLength(); });
            if (touchesMaps(fn,seen)) forgetMaps(fresh);
            put(place,about(place,fresh),env);
        }
        if (outside) {
            std::set<const FunctionNode*> seen;
            changedOutside(env,touchesMaps(fn,seen),footprintOf(fn),reachOf(*call,receiver,place,stores(fn)));
        }
        answers.erase(call);
        if (text) answers[call].buffers.emplace("",*text);
        if (!fn.contracts.post.empty() && !path.is_false() && !cleans(fn.body)) {
            // Функция вернулась, значит, её ensures при запуске прошли. Верим им про то, что есть после вызова
            Env post = changed ? bindArguments(fn,call,env,path,receiver,place) : args;
            // Место после вызова то же, если по дороге к нему ничего не подменили
            auto stable = [&](const std::string& where) {
                if (where.empty() || globals.contains(rootOf(where))) return false;
                if (!changed || where.find('.')==std::string::npos) return true;
                auto& written = footprintOf(fn);
                if (written.all || written.foreign) return false;
                for (size_t from = where.find('.'); from!=std::string::npos;) {
                    auto next = where.find('.',from+1);
                    if (written.fields.contains(where.substr(from+1,next==std::string::npos ? next : next-from-1))) return false;
                    from = next;
                }
                return true;
            };
            std::vector<std::tuple<std::string,std::string,bool>> back; // параметр, место, которое он видит, и можно ли верить длине
            for (size_t i = 0; i < fn.parameters.size(); ++i) {
                auto& name = fn.parameters[i].second;
                const bool self = receiver && i==0;
                auto where = self ? place : placeOf(call->arguments[i-offset]);
                const auto type = scalar(fn.parameters[i].first->toString());
                const bool kept = !assigns(fn.body,name); // ensures видит параметр таким, каким он стал
                const bool same = stable(where) && (self ? calm || where.find('.')==std::string::npos : settled(i-offset));
                if (changed || !kept) post.forget(name);
                if (!kept) continue;
                if (changed && (isIntegerTypeName(type) || isFloat(type) || type=="string" || type=="char")) {
                    if (auto it = args.vars.find(name); it!=args.vars.end()) post.vars.emplace(*it);
                    if (auto it = args.floats.find(name); it!=args.floats.end()) post.floats.emplace(*it);
                    if (auto it = args.buffers.find(name); it!=args.buffers.end()) post.buffers.emplace(*it);
                    if (auto it = args.facts.find(name + "$text"); it!=args.facts.end()) post.facts.emplace(*it);
                } else if (changed && same) {
                    for (auto& [suffix,fact] : factsAt(where,env)) post.facts.emplace(name + suffix,fact);
                    for (auto& [key,field] : env.fields) if (under(key,where)) post.fields.emplace(name + key.substr(where.size()),field);
                    for (auto& [key,shape] : env.buffers) if (key==where || under(key,where)) post.buffers.emplace(name + key.substr(where.size()),shape);
                }
                if (same) back.push_back({name,where,!self && sameType(i)});
            }
            post.forget("result");
            if (text) post.buffers.emplace("result",*text);
            if (isIntegerTypeName(answer) || isFloat(answer)) {
                auto sort = isFloat(answer) ? real(ctx.fpa_val(0.0),answer).get_sort() : ctx.bv_sort(integerWidth(answer));
                if (!results.contains(call)) results.emplace(call,ctx.constant(((mutates(fn) ? "$about.return" : "$return")+std::to_string(++fresh)).c_str(),sort));
                (isFloat(answer) ? post.floats : post.vars).emplace("result",results.at(call));
            }
            snapshot(fn,args,post,path);
            for (auto& clause : fn.contracts.post) {
                prepare(clause,post,path);
                bool exact = true;
                path = path && guess(clause,post,path,exact);
            }
            for (auto& [name,where,length] : back) learned(post,where,name,length);
            answers.insert_or_assign(call,about("result",post));
        }
        if (receiver && !place.empty()) for (auto& [field,set] : fills(fn))
            env.facts.insert_or_assign(place + "." + field + "$set",bit(ctx.bool_val(set)));
    }

    static bool cleans(const Node& n) { // finally выполняется уже после проверки ensures и может всё поменять
        if (auto attempt = dynamic_cast<AttemptNode*>(n.get()); attempt && attempt->finallyBody) return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || cleans(child); });
        return found;
    }
    bool promises(const Node& n) const {
        if (!n || dynamic_cast<LambdaNode*>(n.get())) return false;
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            if (auto fn = functions.find(c->callee); fn!=functions.end() && (!fn->second->contracts.post.empty() || !leading(*fn->second).empty())) return true;
        }
        if (auto access = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if (callOf(next->expression)) return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || promises(child); });
        return found;
    }

    // Эффекты про запись через указатель молчат: store это только mem.unsafe, а recv это net.read. Память она всё равно меняет
    bool mutates(const FunctionNode& fn, bool fresh = false) const { return monosafe::mutates(fn,fresh) || pokes(fn); }
    bool pokes(const FunctionNode& fn) const {
        if (auto it = poking.find(&fn); it!=poking.end()) return it->second;
        std::set<const FunctionNode*> seen{&fn};
        const bool found = pokes(fn.body,seen);
        poking.emplace(&fn,found);
        return found;
    }
    bool pokes(const FunctionNode& fn, std::set<const FunctionNode*>& seen) const {
        if (auto it = poking.find(&fn); it!=poking.end()) return it->second;
        return seen.insert(&fn).second && pokes(fn.body,seen);
    }
    bool pokes(const std::string& type, const std::string& init, std::set<const FunctionNode*>& seen) const {
        for (auto field : defaults(*structs.at(type))) {
            auto t = field->type ? field->type->toString() : "";
            if (field->expression ? pokes(field->expression,seen) : structs.contains(t) && t!=type && pokes(t,"",seen)) return true;
        }
        auto fn = initOf(*structs.at(type),init);
        return fn && pokes(*fn,seen);
    }
    bool pokes(const Node& n, std::set<const FunctionNode*>& seen) const {
        if (!n || dynamic_cast<LambdaNode*>(n.get())) return false;
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload && pokes(*b->overload,seen)) return true;
        if (auto access = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if (auto method = callOf(next->expression)) {
                    auto found = methodIndex.find({link==access ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "",method->callee});
                    if (found!=methodIndex.end() && !method->functionValueType && pokes(*found->second,seen)) return true;
                }
        if (auto c = dynamic_cast<CallNode*>(n.get()); c && !c->functionValueType && !c->calleeValue) {
            auto fn = functions.find(c->callee);
            if (auto it = external.find(c->callee); it!=external.end()) { if (Memory::writes(it->second)) return true; }
            else if (c->ffiBuiltin=="store") return true;
            else if (fn!=functions.end()) { if (pokes(*fn->second,seen)) return true; }
            else if (auto type = constructed(*c,structs); !type.empty() && pokes(type,c->init,seen)) return true;
        }
        bool found = false;
        children(n,[&](const Node& child) { found = found || pokes(child,seen); });
        return found;
    }

    static void include(Footprint& to, const Footprint& more) {
        to.all = to.all || more.all;
        to.foreign = to.foreign || more.foreign;
        to.cells = to.cells || more.cells;
        to.capacities = to.capacities || more.capacities;
        to.fields.insert(more.fields.begin(),more.fields.end());
        to.arrays.insert(more.arrays.begin(),more.arrays.end());
    }
    Footprint footprintOf(const Node& n) {
        Footprint found;
        std::set<const FunctionNode*> seen;
        trace(n,found,seen);
        return found;
    }
    const Footprint& footprintOf(const FunctionNode& fn) {
        if (auto it = footprints.find(&fn); it!=footprints.end()) return it->second;
        Footprint found;
        std::set<const FunctionNode*> seen{&fn};
        trace(fn.body,found,seen);
        return footprints.emplace(&fn,std::move(found)).first->second;
    }
    void trace(const FunctionNode& fn, Footprint& out, std::set<const FunctionNode*>& seen, bool fresh = false) {
        if (mutates(fn,fresh) && seen.insert(&fn).second) trace(fn.body,out,seen);
    }
    void trace(const Node& n, Footprint& out, std::set<const FunctionNode*>& seen) {
        if (!n || out.all || dynamic_cast<LambdaNode*>(n.get())) return;
        if (auto m = dynamic_cast<ReassignMemberNode*>(n.get())) {
            std::string last;
            for (auto link = dynamic_cast<AccessExpression*>(m->accessExpression.get()); link && link->nextAccess; link = dynamic_cast<AccessExpression*>(link->nextAccess.get()))
                last = link->notation=="." ? link->memberName : "";
            if (last.empty()) out.cells = true;
            if (!last.empty()) out.fields.insert(last);
            else if (auto type = typeOf(m->accessExpression); type.empty()) out.all = true;
            else if (type.starts_with("array<")) out.arrays.insert(bare(type));
        }
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload) trace(*b->overload,out,seen);
        if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            trace(access->expression,out,seen);
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) {
                auto method = callOf(next->expression);
                if (!method) { trace(next->expression,out,seen); continue; }
                for (auto& arg : method->arguments) trace(arg,out,seen);
                auto found = methodIndex.find({link==access ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "",method->callee});
                if (method->functionValueType) traceValue(*method,out,seen);
                else if (found==methodIndex.end()) out.all = true;
                else trace(*found->second,out,seen);
            }
            return;
        }
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            auto fn = functions.find(c->callee);
            if (c->functionValueType || c->calleeValue) traceValue(*c,out,seen);
            else if (fn!=functions.end()) trace(*fn->second,out,seen);
            else if (auto it = external.find(c->callee); it!=external.end() || (!c->ffiBuiltin.empty() && c->ffiBuiltin!="sizeof")) {
                if (Memory::modeled(it!=external.end() ? it->second : c->ffiBuiltin)) out.foreign = out.cells = true;
                else out.all = true;
            }
            else {
                static const std::set<std::string> resizing{"push","pop","resize"};
                if (c->callee=="pop" || c->callee=="resize" || c->callee=="copyInto") out.cells = true;
                if (c->callee=="reserve") out.capacities = true;
                else if (resizing.contains(c->callee) && !c->arguments.empty()) {
                    auto type = typeOf(c->arguments[0]);
                    if (type.empty()) out.all = true;
                    out.arrays.insert(bare(type));
                }
                else if (c->changesArgument && c->callee!="copyInto" && c->callee!="del") for (auto& arg : c->arguments) {
                    // Функция среды меняет только то, что ей дали: у массива чисел или строк длину и элементы, про остальное не гадаем
                    const auto type = typeOf(arg);
                    if (plain(type) && !type.starts_with("ptr<")) continue;
                    if (type.starts_with("ptr<") || !plain(elementOf(type)) || elementOf(type).starts_with("ptr<")) { out.all = true; break; }
                    out.arrays.insert(bare(type));
                    out.cells = out.capacities = true;
                }
                if (auto type = constructed(*c,structs); !type.empty()) traceBuild(type,c->init,out,seen);
            }
        }
        children(n,[&](const Node& child) { trace(child,out,seen); });
    }
    void traceValue(const CallNode& call, Footprint& out, std::set<const FunctionNode*>& seen) {
        auto known = flow.callbacks.find(&call);
        auto targets = known!=flow.callbacks.end() ? std::optional(known->second) : candidates(call);
        if (!targets) out.all = true;
        else for (auto fn : *targets) trace(*fn,out,seen);
    }
    void traceBuild(const std::string& type, const std::string& init, Footprint& out, std::set<const FunctionNode*>& seen) {
        for (auto field : defaults(*structs.at(type))) {
            auto t = field->type ? field->type->toString() : "";
            if (field->expression) trace(field->expression,out,seen);
            else if (structs.contains(t) && t!=type) traceBuild(t,"",out,seen);
        }
        if (auto fn = initOf(*structs.at(type),init)) trace(*fn,out,seen,true);
    }

    // Какие функции могут лежать в значении func, которое зовут. Список полный: значение берётся только из имени функции
    // или из лямбды, а все такие места программы мы обошли. Пусто, если чьего-то кода не видно или он ждёт requires
    std::optional<std::vector<const FunctionNode*>> candidates(const CallNode& call) const {
        std::vector<const FunctionNode*> found;
        if (foreignValue) return {};
        for (auto fn : values) {
            if (flow.caughtLambdas.contains(fn) || fn->parameters.size()!=call.arguments.size()) continue; // Эту лямбду зовёт только assert_panics
            bool fits = true;
            for (size_t i=0; i<call.arguments.size(); ++i) {
                auto given = typeOf(call.arguments[i]), wanted = scalar(fn->parameters[i].first->toString());
                fits = fits && (given.empty() || (plain(given) && plain(wanted)) || bare(given)==bare(wanted)); // i32 может прийти и в i64
            }
            if (!fits) continue;
            if (!flow.active.contains(fn) || !fn->contracts.pre.empty()) return {};
            found.push_back(fn);
        }
        return found.empty() ? std::nullopt : std::optional(found);
    }
    // Вызов через значение. Каждая из этих функций проверена отдельно с любыми аргументами, поэтому сам вызов безопасен
    void dispatch(const Node& n, const CallNode& call, const std::string& what, Env& env, z3::expr& path) {
        auto targets = candidates(call);
        check(n,{},what,path,targets ? Value(ctx.bool_val(true)) : Value{});
        if (!targets) return changedOutside(env);
        Footprint changed;
        bool any = false, maps = false;
        const bool keeps = stores(*targets);
        for (auto fn : *targets) if (mutates(*fn)) {
            any = true;
            include(changed,footprintOf(*fn));
            std::set<const FunctionNode*> seen;
            maps = maps || touchesMaps(*fn,seen);
        }
        if (any) changedOutside(env,maps,changed,{[](auto&){ return true; },[&](auto&){ return keeps; }});
    }
    // qsort зовёт функцию сравнения с адресами двух элементов своего массива. Влезает ли массив, проверяем у самого qsort
    void findSorts(const ProgramNode& program) {
        std::map<const FunctionNode*,unsigned> uses, sorted;
        std::function<void(const Node&)> scan = [&](const Node& n) {
            if (!n) return;
            if (auto id = dynamic_cast<IdentifierNode*>(n.get()); id && id->referencedFunction) ++uses[id->referencedFunction.get()];
            if (auto c = dynamic_cast<CallNode*>(n.get())) {
                if (auto fn = functions.find(c->callee); fn!=functions.end()) ++uses[fn->second];
                scan(c->calleeValue);
                auto symbol = external.find(c->callee);
                auto compare = symbol!=external.end() && symbol->second=="qsort" && c->arguments.size()==4 ? callOf(c->arguments[3]) : nullptr;
                auto name = compare && compare->ffiBuiltin=="callback" ? dynamic_cast<IdentifierNode*>(compare->arguments[0].get()) : nullptr;
                auto fn = name ? name->referencedFunction.get() : nullptr;
                const auto size = elementSize(c->arguments.size()==4 ? c->arguments[2] : nullptr);
                if (fn && size && compares(*fn)) {
                    memory.sorts.emplace(c,size);
                    ++sorted[fn];
                    auto known = comparators.emplace(fn,size).first;
                    known->second = std::min(known->second,size);
                }
            }
            if (auto fn = dynamic_cast<FunctionNode*>(n.get())) { if (fn->typeParameters.empty()) scan(fn->body); }
            else if (auto record = dynamic_cast<StructNode*>(n.get())) { if (record->typeParameters.empty()) scan(record->body); }
            else if (auto ns = dynamic_cast<NamespaceNode*>(n.get())) scan(ns->body);
            else children(n,scan);
        };
        for (auto& node : program.body) scan(node);
        std::erase_if(comparators,[&](auto& e) { return uses[e.first]!=sorted[e.first]; }); // Её зовёт и кто-то ещё, с любыми адресами
    }
    unsigned elementSize(const Node& n) const {
        if (auto number = dynamic_cast<NumberNode*>(n.get())) return number->value > 0 && number->value <= 65536 ? number->value : 0;
        auto c = callOf(n);
        if (!c || c->ffiBuiltin!="sizeof" || !c->ffiType) return 0;
        auto record = memory.records.find(c->ffiType->toString());
        return record!=memory.records.end() ? record->second : scalarSize(c->ffiType->toString());
    }
    // Берёт два адреса, отвечает i32 и ничего вокруг не меняет: посреди сортировки это было бы опасно
    bool compares(const FunctionNode& fn) const {
        std::set<const FunctionNode*> seen;
        return fn.parameters.size()==2 && fn.returnType->toString()=="i32" && fn.contracts.pre.empty() && !pokes(fn,seen) &&
            std::all_of(fn.parameters.begin(),fn.parameters.end(),[](auto& p) { return p.first->toString().starts_with("ptr<"); }) &&
            std::all_of(fn.inferredEffects.begin(),fn.inferredEffects.end(),[](auto& effect) { return effect=="mem.unsafe"; });
    }
    void findValues(const Node& n) {
        if (!n) return;
        auto note = [&](const FunctionNode* fn) {
            auto it = fn ? functions.find(fn->name) : functions.end();
            if (it==functions.end() || it->second!=fn) foreignValue = true;
            else values.insert(fn);
        };
        if (auto id = dynamic_cast<IdentifierNode*>(n.get()); id && id->referencedFunction) note(id->referencedFunction.get());
        if (auto lambda = dynamic_cast<LambdaNode*>(n.get())) note(lambda->lifted.get());
        if (auto fn = dynamic_cast<FunctionNode*>(n.get())) { if (fn->typeParameters.empty()) findValues(fn->body); }
        else if (auto record = dynamic_cast<StructNode*>(n.get())) { if (record->typeParameters.empty()) findValues(record->body); }
        else if (auto ns = dynamic_cast<NamespaceNode*>(n.get())) findValues(ns->body);
        else children(n,[&](const Node& child) { findValues(child); });
    }

    // Меняет ли выражение хоть что-то. Вызов через переменную считаем, что меняет
    bool changes(const Node& n) const {
        if (!n || dynamic_cast<LambdaNode*>(n.get())) return false; // Создать лямбду ещё не значит выполнить её тело
        if (auto a = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = a; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next)
                if (auto method = callOf(next->expression)) {
                    auto found = methodIndex.find({link==a ? typeOf(link->expression) : link->inferredType ? link->inferredType->toString() : "",method->callee});
                    if (found==methodIndex.end() || method->functionValueType || mutates(*found->second)) return true;
                }
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            auto fn = functions.find(c->callee);
            if (c->functionValueType || c->calleeValue || !c->ffiBuiltin.empty() || external.contains(c->callee) ||
                (fn==functions.end() ? c->changesArgument : mutates(*fn->second))) return true;
            if (auto type = fn==functions.end() ? constructed(*c,structs) : ""; !type.empty()) return changesWhenBuilt(type,*c);
        }
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload && mutates(*b->overload)) return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || changes(child); });
        return found;
    }

    bool changesWhenBuilt(const std::string& type, const CallNode& call) const {
        for (auto& arg : call.arguments) if (changes(arg)) return true;
        for (auto field : defaults(*structs.at(type))) {
            auto t = field->type ? field->type->toString() : "";
            if (field->expression ? changes(field->expression) : structs.contains(t) && changesWhenBuilt(t,CallNode(t,{}))) return true;
        }
        auto init = initOf(*structs.at(type),call.init);
        return init && mutates(*init,true);
    }

    // Функция начинается с `if плохо: panic(...)`, как assert. Раз она вернулась, плохо не было. А чтобы вернулась,
    // отвечает тот, кто её вызвал: это такое же условие, как requires.
    // Смотрим только на проверки в самом начале: до них параметры никто не успел поменять
    struct Lead {
        const IfNode* guard;        // Пусто, если паникуем или зовём проверку без условия
        const CallNode* call;       // Сама panic или функция, которая паникует: fail(...), assert(...)
        const FunctionNode* helper; // Пусто у panic
        bool limit = false;         // push или reserve: массив не длиннее 2^31 - 1, место не отрицательное
    };
    static bool leaves(const Node& n) { // Из функции могли выйти и раньше, чем дошли до panic: через return или через ?
        if (dynamic_cast<ReturnNode*>(n.get())) return true;
        if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="try") return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || leaves(child); });
        return found;
    }
    const FunctionNode* helperOf(const CallNode* call) const {
        if (!call || call->functionValueType || call->calleeValue) return nullptr;
        auto it = functions.find(call->callee);
        return it==functions.end() || it->second->parameters.size()!=call->arguments.size() ? nullptr : it->second;
    }
    bool alwaysPanics(const CallNode* call, unsigned depth = 4) const {
        if (!call || !depth) return false;
        if (call->callee=="panic" && !functions.contains("panic")) return true;
        auto helper = helperOf(call);
        auto body = helper ? dynamic_cast<BlockNode*>(helper->body.get()) : nullptr;
        return body && !body->statements.empty() && !leaves(body->statements.front()) && alwaysPanics(callOf(body->statements.front()),depth-1);
    }
    std::vector<Lead> leading(const FunctionNode& fn) const {
        std::vector<Lead> found;
        auto body = dynamic_cast<BlockNode*>(fn.body.get());
        if (!body) return found;
        for (auto& stmt : body->statements) {
            if (auto call = callOf(stmt)) {
                auto helper = helperOf(call);
                if ((call->callee=="push" || call->callee=="reserve") && call->arguments.size()==2 && !helper && !call->functionValueType &&
                    !call->calleeValue && !changes(call->arguments[1]) && !leaves(stmt)) {
                    auto root = rootOf(placeOf(call->arguments[0]));
                    if (std::any_of(fn.parameters.begin(),fn.parameters.end(),[&](auto& p){ return p.second==root; }))
                        found.push_back({nullptr,call,nullptr,true});
                    return found; // Массив уже другой, дальше условия вызывающий не посчитает
                }
                if (leaves(stmt) || (!helper && !alwaysPanics(call)) || (helper && changes(stmt))) return found;
                found.push_back({nullptr,call,helper});
                if (alwaysPanics(call)) return found;
                continue;
            }
            auto guard = dynamic_cast<IfNode*>(stmt.get());
            if (!guard || guard->elseBlock || changes(guard->condition) || leaves(guard->condition) || leaves(guard->thenBlock)) return found;
            auto block = dynamic_cast<BlockNode*>(guard->thenBlock.get());
            auto call = callOf(block && !block->statements.empty() ? block->statements.back() : guard->thenBlock);
            if (!alwaysPanics(call)) return found;
            found.push_back({guard,call,helperOf(call)});
        }
        return found;
    }
    // Можно ли спрашивать за эти проверки с вызывающего. Не у всякой функции его видно
    bool delegates(const FunctionNode& fn) const {
        auto label = [&](const char* name) { return std::find(fn.labels.begin(),fn.labels.end(),name)!=fn.labels.end(); };
        return !fn.isLambda && !flow.open.contains(&fn) && !flow.caughtLambdas.contains(&fn) && !label("@test") && !label("@entry") &&
               !(fn.associated.empty() && (fn.name=="main" || fn.name.empty()));
    }
    void guards(const FunctionNode& fn, Env& args, z3::expr& path, const Node& site, bool ask, unsigned depth = 4) {
        ask = ask && delegates(fn);
        for (auto& lead : leading(fn)) {
            if (path.is_false()) return;
            if (lead.limit) {
                prepare(lead.call->arguments[0],args,path);
                auto evaluate = [&](const Node& arg){ return eval(arg,args,path); };
                memory.ensureShape(lead.call->arguments[0],args,path,evaluate);
                Value fine;
                if (lead.call->callee=="reserve") {
                    prepare(lead.call->arguments[1],args,path);
                    if (auto size = evaluate(lead.call->arguments[1])) fine = *size >= 0;
                } else if (auto shape = memory.shape(lead.call->arguments[0],args,evaluate)) fine = shape->length < 2147483647;
                const bool caught = std::exchange(asserting,false);
                if (ask) check(site,lead.call->arguments[0],lead.call->callee + " bounds in " + fn.name,path,fine);
                asserting = caught;
                if (fine) path = path && *fine;
                return;
            }
            if (!lead.guard && lead.helper) {
                if (!depth) { // Проверки зовут друг друга по кругу: до конца не дойдём, а молчать нельзя
                    if (ask) check(site,{},"panic guard in " + lead.helper->name,path,{});
                    return;
                }
                ++silent; // Что не так с самими аргументами, скажет проверка fn
                Env inner = bindArguments(*lead.helper,lead.call,args,path,{}, {});
                --silent;
                guards(*lead.helper,inner,path,site,ask,depth-1);
                continue;
            }
            bool exact = true;
            auto fine = ctx.bool_val(false);
            if (lead.guard) {
                prepare(lead.guard->condition,args,path);
                fine = !guess(lead.guard->condition,args,path,exact);
            }
            if (ask) {
                if (!lead.guard) reachPanic(site,path,"panic in " + fn.name); // die("...") это та же panic: до неё не должны дойти
                else check(site,lead.guard->condition,"panic guard in " + fn.name,path,exact || holds(path,fine) ? Value(fine) : Value{});
            }
            path = lead.guard ? path && fine : ctx.bool_val(false);
        }
    }

    // До panic дойти нельзя. Дойти можно почти всегда только при каких-то входных данных, поэтому это никогда не Violated
    void reachPanic(const Node& site, z3::expr& path, const std::string& what = "unreachable panic") {
        auto here = std::exchange(path,ctx.bool_val(false));
        if (silent || here.is_false() || hopeless() || delegated.contains(callOf(site))) return;
        solver.reset();
        solver.add(here);
        auto reached = solve();
        if (reached==z3::unsat || (reached==z3::unknown && provenLight(here,path))) {
            findings.push_back({Verdict::Proven, site->line, site->column, -1, what, {}, false});
            return;
        }
        Finding f{testing || (reached==z3::sat && panicDepth) ? Verdict::Caught : reached==z3::sat ? Verdict::Possible : Verdict::Unknown, site->line, site->column, -1, what, {}, false};
        if (f.verdict==Verdict::Possible) f.witness = example(solver.get_model());
        findings.push_back(std::move(f));
    }

    // Какие late-поля self после этого метода точно заполнены (true) или точно пусты (false)
    std::map<std::string,bool> fills(const FunctionNode& fn) const {
        std::map<std::string,bool> known;
        auto body = dynamic_cast<BlockNode*>(fn.body.get());
        if (!body || fn.associated.empty()) return known;
        std::function<bool(const Node&)> writes = [&](const Node& n) {
            if (dynamic_cast<ReassignMemberNode*>(n.get())) return true;
            bool found = false;
            children(n,[&](const Node& child) { found = found || writes(child); });
            return found;
        };
        if (assigns(fn.body,"self")) return known;
        for (auto& stmt : body->statements) {
            if (auto m = dynamic_cast<ReassignMemberNode*>(stmt.get())) {
                if (leaves(stmt)) return {};
                if (changes(m->expression) || changes(m->accessExpression)) known.clear();
                auto place = placeOf(m->accessExpression);
                auto field = place.starts_with("self.") ? place.substr(5) : "";
                std::string last;
                for (auto link = dynamic_cast<AccessExpression*>(m->accessExpression.get()); link && link->nextAccess; link = dynamic_cast<AccessExpression*>(link->nextAccess.get()))
                    last = link->notation=="." ? link->memberName : "";
                if (!last.empty()) known.erase(last); // Это мог быть тот же объект под другим именем
                if (isLate(fn.associated,field)) known.insert_or_assign(field,m->expression!=nullptr);
            } else if (dynamic_cast<ReturnNode*>(stmt.get())) {
                if (changes(stmt)) known.clear();
                return known;
            } else {
                if (leaves(stmt)) return {};
                if (writes(stmt) || changes(stmt)) known.clear();
            }
        }
        return known;
    }

    void assign(const std::string& name, const Node& expr, const std::string& declared, Env& env, z3::expr& path) {
        const auto type = scalar(declared);
        calls(expr,env,path);
        auto evaluate = [&](const Node& arg){ return eval(arg,env,path); };
        auto value = evaluate(expr);
        auto number = isFloat(type) && isFloat(typeOf(expr)) ? evalReal(expr,env,path) : Value{};
        auto shape = shapeOf(expr,env,path,type);
        auto ptr = memory.pointer(expr,env,evaluate);
        if (auto c = callOf(expr); c && external.count(c->callee) && external.at(c->callee)=="malloc")
            ptr = memory.allocation(*c,evaluate);
        auto known = factsFrom(expr,env,path);
        Answer about;
        if (auto place = placeOf(expr); !place.empty() && !nameless(place)) { // Второе имя того же объекта
            for (auto& [key,field] : env.fields) if (under(key,place)) about.fields.emplace(key.substr(place.size()),field);
            for (auto& [key,buffer] : env.buffers) if (under(key,place)) about.buffers.emplace(key.substr(place.size()),buffer);
        } else if (auto it = answers.find(lastCall(expr)); it!=answers.end()) {
            about = it->second;
            known.insert(about.facts.begin(),about.facts.end());
        } else if (type.starts_with("array<")) about = valueOf(expr,type,env,path); // [1, 2]: помним и элементы
        about.fields.erase("");
        about.buffers.erase("");
        env.forget(name);
        const bool visible = shared.contains(name) || globals.contains(name);
        if (shape && visible) shape->parameter = true;
        assignNode(name,expr,env);
        if (leaked.contains(name)) return;
        for (auto& [suffix,fact] : known) env.facts.emplace(name + suffix,fact);
        for (auto& [suffix,field] : about.fields) env.fields.emplace(name + suffix,field);
        for (auto& [suffix,buffer] : about.buffers) {
            if (visible && !buffer.string) buffer.parameter = true;
            env.buffers.emplace(name + suffix,buffer);
        }
        if (shape) env.buffers.emplace(name,*shape);
        if (ptr) env.pointers.emplace(name,*ptr);
        if (number) env.floats.emplace(name,real(*number,type));
        if (value && isIntegerTypeName(type)) {
            if (auto w = widen(*value,typeOf(expr),integerWidth(type))) env.vars.emplace(name,*w);
        } else if (isIntegerTypeName(type)) {
            env.vars.emplace(name,ctx.bv_const(("$val"+std::to_string(++fresh)).c_str(),integerWidth(type)));
        }
    }

    void findLeaked(const Node& n) {
        if (!n) return;
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            if (c->ffiBuiltin=="addr" && c->arguments.size()==1 && !identifier(c->arguments[0]).empty())
                leaked.insert(identifier(c->arguments[0]));
            findLeaked(c->calleeValue);
            for (size_t i=0; i<c->arguments.size(); ++i) {
                auto address = callOf(c->arguments[i]);
                if (!address || address->ffiBuiltin!="addr" || !memory.borrows(*c,i)) findLeaked(c->arguments[i]);
            }
        } else if (!dynamic_cast<LambdaNode*>(n.get())) children(n,[&](const Node& child) { findLeaked(child); });
        // Лямбда захватывает переменные по значению: адрес внутри неё это адрес её собственной копии
    }

    static bool plain(const std::string& type) { // Копируется целиком или не меняется: второе имя такому не страшно
        return isIntegerTypeName(type) || type=="char" || type=="string" || type=="float" || type=="f64" ||
               type=="void" || type.starts_with("ptr<");
    }

    // Ищет shared. Свежий массив чужим не бывает, пока его не положили в поле, в другой массив, в другую переменную
    // или не отдали функции, которая может его вернуть. kept: значение n кто-то оставит себе
    void findShared(const Node& n, bool kept) {
        if (!n) return;
        auto body = [&](const Node& code) {
            if (auto block = dynamic_cast<BlockNode*>(code.get())) for (auto& stmt : block->statements) findShared(stmt,false);
            else findShared(code,false);
        };
        auto all = [&](auto& nodes, bool keep) { for (auto& item : nodes) findShared(item,keep); };
        const bool object = !plain(typeOf(n));
        if (auto id = dynamic_cast<IdentifierNode*>(n.get())) { if (kept && object) shared.insert(id->name); }
        else if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            bool method = false;
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) {
                if (link->notation=="[]") findShared(next->expression,false);
                else if (auto call = callOf(next->expression)) {
                    method = true;
                    all(call->arguments,!plain(typeOf(next->expression)));
                }
            }
            auto root = identifier(access->expression);
            if (!access->nextAccess || root.empty()) findShared(access->expression,kept || method);
            else if (object && (method || (kept && access->notation=="."))) shared.insert(root);
        } else if (auto c = dynamic_cast<CallNode*>(n.get())) {
            static const std::set<std::string> inPlace{"len","capacity","has","del","push","pop","reserve","resize","copyInto"};
            findShared(c->calleeValue,false);
            const bool user = functions.contains(c->callee) || c->functionValueType || c->calleeValue;
            for (size_t i=0; i<c->arguments.size(); ++i) {
                bool keep = true;
                if (user) keep = object; // Положить аргумент в другое место может и функция без ответа, но это видно по эффектам
                else if (!c->ffiBuiltin.empty() || external.contains(c->callee)) keep = false; // За указателями следит Memory
                else if (inPlace.contains(c->callee)) keep = c->callee=="push" && i==1;
                else if (c->callee=="copy") keep = !typeOf(c->arguments[i]).starts_with("array<");
                findShared(c->arguments[i],keep);
            }
        } else if (auto b = dynamic_cast<BinaryOpNode*>(n.get())) {
            const bool left = b->pipe || (b->overload && object);
            findShared(b->left,left);
            findShared(b->pipe ? b->pipe : b->right,b->pipe ? kept : left);
        } else if (auto u = dynamic_cast<UnaryOpNode*>(n.get())) {
            findShared(u->operand,kept);
            findShared(u->fallback,kept);
            body(u->errorBody);
        } else if (auto pair = dynamic_cast<KeyValueNode*>(n.get())) {
            findShared(pair->key,false);
            findShared(pair->value,true);
        } else if (auto list = dynamic_cast<BlockNode*>(n.get())) all(list->statements,true); // Литерал [a, b]
        else if (auto v = dynamic_cast<VariableAssignNode*>(n.get())) findShared(v->expression,true);
        else if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) findShared(v->expression,true);
        else if (auto m = dynamic_cast<ReassignMemberNode*>(n.get())) {
            findShared(m->accessExpression,false);
            findShared(m->expression,true);
        } else if (auto r = dynamic_cast<ReturnNode*>(n.get())) findShared(r->expression,false);
        else if (auto i = dynamic_cast<IfNode*>(n.get())) { findShared(i->condition,false); body(i->thenBlock); body(i->elseBlock); }
        else if (auto f = dynamic_cast<ForNode*>(n.get())) { findShared(f->iterable,false); body(f->body); }
        else if (auto w = dynamic_cast<WhileNode*>(n.get())) { findShared(w->condition,false); body(w->body); }
        else if (auto t = dynamic_cast<AttemptNode*>(n.get()))
            for (auto& part : {t->body,t->panicBody,t->errorBody,t->finallyBody}) body(part);
        else if (dynamic_cast<LambdaNode*>(n.get())) mentioned(n); // Захватила ссылку, а не копию
    }
    void mentioned(const Node& n) {
        if (auto name = identifier(n); !name.empty()) shared.insert(name);
        children(n,[&](const Node& child) { mentioned(child); });
    }

    // Условие, в котором понятно не всё. В `len(a) != 2 or f(x)` вызов может вернуть что угодно, но если
    // условие ложно, то len(a) точно 2. exact = false: какая ветка выполнится, наверняка не известно
    z3::expr guess(const Node& n, const Env& env, const z3::expr& path, bool& exact) {
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && !b->overload && !b->pipe && (b->op=="and" || b->op=="or")) {
            auto left = guess(b->left,env,path,exact), right = guess(b->right,env,path,exact);
            return b->op=="and" ? left && right : left || right;
        }
        if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="not") return !guess(u->operand,env,path,exact);
        if (auto value = eval(n,env,path)) return truth(*value);
        exact = false;
        return ctx.bool_const(("$branch"+std::to_string(++fresh)).c_str());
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
        if (auto kv = dynamic_cast<KeyValueNode*>(n.get())) return mentions(kv->key,name) || mentions(kv->value,name);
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

    // Может ли код поменять коллекцию. Прочитать элемент, взять len или отдать её функции без эффектов можно
    bool touches(const Node& n, const std::string& name) const {
        if (identifier(n)==name) return true;
        if (auto m = dynamic_cast<ReassignMemberNode*>(n.get()))
            if (auto a = dynamic_cast<AccessExpression*>(m->accessExpression.get()); a && identifier(a->expression)==name) return true;
        if (auto v = dynamic_cast<VariableAssignNode*>(n.get()); v && v->name==name) return true;
        if (auto v = dynamic_cast<VariableReassignNode*>(n.get()); v && v->name==name) return true;
        if (auto c = dynamic_cast<CallNode*>(n.get())) {
            auto fn = functions.find(c->callee);
            const bool reads = !c->functionValueType && !c->calleeValue && (fn==functions.end() ? c->callee=="len" || c->callee=="has" :
                fn->second->inferredEffects.empty());
            for (auto& arg : c->arguments) if (!(reads && identifier(arg)==name) && touches(arg,name)) return true;
            return c->calleeValue && touches(c->calleeValue,name);
        }
        if (auto a = dynamic_cast<AccessExpression*>(n.get()); a && a->notation=="[]" && identifier(a->expression)==name)
            return touches(a->nextAccess,name);
        bool found = false;
        children(n,[&](const Node& child) { found = found || touches(child,name); });
        return found;
    }

    // break именно этого цикла, а не вложенного
    static bool breaks(const Node& n) {
        if (dynamic_cast<BreakNode*>(n.get())) return true;
        if (dynamic_cast<ForNode*>(n.get()) || dynamic_cast<WhileNode*>(n.get())) return false;
        bool found = false;
        children(n,[&](const Node& child) { found = found || breaks(child); });
        return found;
    }

    // Предположение, которое, возможно, верно перед каждым витком: name >= limit или name <= limit. name это переменная
    // или массив, тогда сравниваем его длину. limit это значение до цикла плюс slope за каждый виток, граница из условия
    // while или длина массива measure. Всё сдвинуто на shift
    struct Claim {
        std::string name;
        bool lower;
        Value fixed;
        Node bound;
        int shift = 0;
        bool length = false;
        int64_t slope = 0;
        std::string measure = {};
    };
    z3::expr wide(const z3::expr& v) { return z3::sext(v,64-v.get_sort().bv_size()); }
    Value tracked(const std::string& name, bool length, const Env& env) {
        if (length) {
            auto it = env.buffers.find(name);
            return it==env.buffers.end() ? Value{} : it->second.length;
        }
        auto it = env.vars.find(name);
        return it==env.vars.end() ? Value{} : it->second;
    }
    // turn: сколько витков уже позади
    Value claimed(const Claim& c, const Env& env, const z3::expr& path, const z3::expr& turn) {
        auto v = tracked(c.name,c.length,env);
        if (!v || v->get_sort().bv_size() > 64) return {};
        if (c.slope || !c.measure.empty()) {
            auto limit = c.fixed ? c.fixed : tracked(c.measure,true,env);
            if (!limit) return {};
            auto edge = wide(*limit) + ctx.bv_val(c.slope,64)*turn + c.shift;
            return c.lower ? wide(*v)>=edge : wide(*v)<=edge;
        }
        auto limit = c.fixed ? c.fixed : eval(c.bound,env,path);
        if (!limit || limit->get_sort().bv_size()!=v->get_sort().bv_size()) return {};
        auto edge = *limit + c.shift;
        return c.lower ? *v>=edge : *v<=edge;
    }
    // На сколько меняется величина за виток: самое большое изменение (или самое маленькое), если оно всегда ограничено.
    // Это только догадка, проверит её уже сам цикл
    std::optional<int64_t> slope(const States& ends, const std::string& name, bool length, const z3::expr& start, bool most) {
        int64_t best = 0;
        bool any = false;
        unsigned found = 0;
        for (int attempt = 0; attempt<8; ++attempt) {
            bool grew = false;
            for (auto& [env,path] : ends) {
                if (path.is_false()) continue;
                auto now = tracked(name,length,env);
                if (!now || now->get_sort().bv_size()!=start.get_sort().bv_size() || !effort) return {};
                auto change = (wide(*now) - wide(start)).simplify();
                auto more = most ? change > ctx.bv_val(best,64) : change < ctx.bv_val(best,64);
                --effort;
                solver.reset();
                solver.add(any ? path && more : path);
                auto answer = solve();
                if (answer==z3::unknown) return {};
                if (answer==z3::unsat) continue;
                uint64_t raw = 0;
                if (!solver.get_model().eval(change,true).is_numeral_u64(raw)) return {};
                auto value = static_cast<int64_t>(raw);
                if (std::abs(value) > 1 << 20) return {};
                best = value;
                // Точный предел у cstr(i) пришлось бы искать по единице: после трёх попыток пробуем сразу 64, 4096 и миллион
                if (++found > 3) for (int64_t round : {1 << 20,4096,64}) if (std::abs(value) <= round) best = value < 0 ? -round : round;
                grew = any = true;
            }
            if (!grew) return any ? std::optional(best) : std::nullopt;
        }
        return {};
    }
    // Переменные, которыми в цикле индексируют массивы: вдруг они всегда меньше длины
    static void indexing(const Node& n, std::set<std::pair<std::string,std::string>>& out) {
        if (auto access = dynamic_cast<AccessExpression*>(n.get())) {
            auto place = identifier(access->expression);
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) {
                auto name = identifier(next->expression);
                if (link->notation=="[]" && !place.empty() && !name.empty()) out.emplace(name,place);
                place = link->notation=="." && !place.empty() && !name.empty() ? place + "." + name : "";
            }
        }
        children(n,[&](const Node& child) { indexing(child,out); });
    }
    void boundsOf(const Node& n, const std::map<std::string,unsigned>& modified, std::vector<Claim>& out) {
        auto b = dynamic_cast<BinaryOpNode*>(n.get());
        if (!b || b->overload) return;
        if (b->op=="and") { boundsOf(b->left,modified,out); boundsOf(b->right,modified,out); return; }
        const bool less = b->op=="icmp_slt" || b->op=="icmp_sle", more = b->op=="icmp_sgt" || b->op=="icmp_sge";
        const int loose = b->op=="icmp_sle" || b->op=="icmp_sge";
        if (!less && !more) return;
        if (modified.contains(identifier(b->left))) out.push_back({identifier(b->left),more,{},b->right,more ? -loose : loose});
        if (modified.contains(identifier(b->right))) out.push_back({identifier(b->right),less,{},b->left,less ? -loose : loose});
        // while d * d <= n: само d тоже не больше n, если n не меньше нуля
        if (dynamic_cast<BinaryOpNode*>(b->left.get()))
            for (auto& [name,_] : modified) if (less && mentions(b->left,name)) out.push_back({name,false,{},b->right});
    }
    bool holds(const z3::expr& path, const Value& claim) {
        if (!claim || !effort) return false;
        --effort;
        solver.reset();
        solver.add(path);
        solver.add(!*claim);
        auto answer = solve();
        if (answer!=z3::unknown) return answer==z3::unsat;
        effort -= std::min(effort,20u);
        return provenLight(path,*claim);
    }

    static bool jumps(const Node& n) {
        if (dynamic_cast<BreakNode*>(n.get()) || dynamic_cast<ContinueNode*>(n.get())) return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || jumps(child); });
        return found;
    }
    static bool assigns(const Node& n, const std::string& name) {
        if (auto v = dynamic_cast<VariableAssignNode*>(n.get()); v && v->name==name) return true;
        if (auto v = dynamic_cast<VariableReassignNode*>(n.get()); v && v->name==name) return true;
        if (auto f = dynamic_cast<ForNode*>(n.get()); f && f->varName==name) return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || assigns(child,name); });
        return found;
    }

    // Havoc loop-carried writes before modeling an arbitrary iteration. The
    // range bounds are evaluated only once, before any body effects.
    void loop(const Node& node, const FunctionNode& fn, Env& env, z3::expr& path) {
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
        bool exact = true;
        auto entry = test ? guess(test->condition,env,path,exact) : ctx.bool_val(true);
        const auto& loopBody = test ? test->body : counter->body;
        const Env before = env;
        const auto& names = flow.changed[node.get()];
        const bool ranged = first && end && first->get_sort().bv_size()==end->get_sort().bv_size();
        // Счётчик, который меняют в теле, больше не равен числу витков
        const bool steady = counter && !leaked.contains(counter->varName) && !assigns(counter->body,counter->varName);
        // Сколько витков будет, если не выйти раньше. Массив и map во время обхода менять нельзя, это паника
        Value count;
        const bool natural = counter && counter->varType && isUnsignedTypeName(counter->varType->toString());
        auto full = [&](const z3::expr& v) { return natural ? z3::zext(v,64-v.get_sort().bv_size()) : wide(v); };
        auto less = [&](const z3::expr& a, const z3::expr& b) { return natural ? z3::ult(a,b) : a < b; };
        const auto forever = ctx.bv_val(uint64_t{1} << 62,64); // Столько витков не успеет ни одна программа
        const auto source = counter && !range ? typeOf(counter->iterable) : "";
        if (ranged && steady) {
            auto total = full(*end) - full(*first);
            count = z3::ite(less(*first,*end),z3::ite(total >= 0 && total < forever,total,forever),ctx.bv_val(0,64));
        } else if (source=="string" || source.starts_with("array<") || source.starts_with("map<")) {
            auto shape = shapeOf(counter->iterable,env,path);
            count = z3::zext(shape ? shape->length : memory.anyLength(),32);
        }

        std::map<std::string,unsigned> modified;
        std::vector<Claim> claims;
        for (auto& name : names) {
            if (auto it = env.vars.find(name); it!=env.vars.end() && !leaked.contains(name) &&
                !(counter && counter->varName==name)) {
                modified.emplace(name,it->second.get_sort().bv_size());
                claims.push_back({name,true,it->second,{}});
                claims.push_back({name,false,it->second,{}});
            }
            env.forget(name);
        }
        std::vector<std::string> pointers;
        if (list) {
            for (auto& name : names) {
                if (list->nodes.contains(name)) {
                    env.vars.erase(name + "$null");
                    pointers.push_back(name + "$null");
                }
                if (list->entries.contains(name))
                    for (auto& key : {list->length,list->address + "$null",list->next + "$null"}) env.vars.erase(name + "." + key);
            }
            if (callsC(node,external,"freeaddrinfo")) env.vars.erase("$live");
        }
        const bool remapped = touchesMaps(loopBody) || (test && touchesMaps(test->condition));
        auto changed = footprintOf(loopBody);
        if (test) include(changed,footprintOf(test->condition));
        if (flow.effects.count(node.get()) || changed.all || changed.foreign) {
            const Env::Reach reach{[&](auto& root){ return touches(loopBody,root) || (test && touches(test->condition,root)); },
                                   [&](auto& root){ return hands(loopBody,root) || (test && hands(test->condition,root)); }};
            changedOutside(env,remapped,changed,reach);
        }
        if (changed.cells || changed.all) env.dropCells();
        if (remapped) {
            forgetMaps(env);
            forgetMapsIn(loopBody,env);
        }
        // Массив во время обхода удлинять и укорачивать нельзя. Спрашиваем, только если цикл трогает массивы такого типа
        const auto walked = source.starts_with("array<") ? placeOf(counter->iterable) : "";
        const bool resized = source.starts_with("array<") && (changed.all || changed.arrays.contains(bare(source))) &&
            (walked.empty() || !env.buffers.contains(walked) || !before.buffers.contains(walked) ||
             !z3::eq(env.buffers.at(walked).length,before.buffers.at(walked).length));
        // Массивы и строки, которые цикл меняет, но под тем же именем: про их длину тоже можно что-то сказать
        std::vector<std::string> lengths;
        for (auto& [key,shape] : before.buffers) {
            const auto root = rootOf(key);
            const bool here = key==root;
            if (key.find('[')!=std::string::npos || key.starts_with("$") || globals.contains(root) || leaked.contains(root) || (counter && counter->varName==root)) continue;
            if (auto it = env.buffers.find(key); it!=env.buffers.end() && z3::eq(it->second.length,shape.length)) continue;
            if (!here && (names.contains(root) || changed.all || changed.foreign)) continue;
            bool replaced = false;
            for (size_t from = key.find('.'); from!=std::string::npos;) {
                auto next = key.find('.',from+1);
                replaced = replaced || changed.fields.contains(key.substr(from+1,next==std::string::npos ? next : next-from-1));
                from = next;
            }
            if (replaced) continue;
            lengths.push_back(key);
            claims.push_back({key,true,shape.length,{},0,true});
            claims.push_back({key,false,shape.length,{},0,true});
        }
        // Любая длина. У двух имён одного массива она одна
        auto measure = [&](Env& env) {
            std::map<unsigned,z3::expr> same;
            for (auto& key : lengths) {
                auto shape = before.buffers.at(key);
                shape.length = same.emplace(shape.id,memory.anyLength()).first->second;
                shape.capacity.reset();
                if (names.contains(key)) shape.id = 1000000000u + fresh++; // Под этим именем теперь может быть и другой массив
                auto left = env.buffers.find(key);
                if (!shape.string) shape.parameter = left==env.buffers.end() || left->second.parameter;
                env.buffers.insert_or_assign(key,shape);
            }
        };
        const bool overMap = counter && typeOf(counter->iterable).starts_with("map<");
        const auto mapPlace = overMap ? placeOf(counter->iterable) : "";
        Env iteration = env;
        for (auto& [name,bits] : modified)
            iteration.vars.emplace(name,ctx.bv_const(("$loop"+std::to_string(++fresh)).c_str(),bits));
        for (auto& key : pointers) iteration.vars.emplace(key,unknownBits(1));
        measure(iteration);
        bool uncertain = false;
        const auto zero = ctx.bv_val(0,64);
        auto turn = ctx.bv_const(("$turn"+std::to_string(++fresh)).c_str(),64);
        std::optional<z3::expr> current; // Счётчик range на этом витке: из него сразу видно, сколько витков позади
        if (ranged && steady) {
            current = ctx.bv_const(("$iteration"+std::to_string(++fresh)).c_str(),first->get_sort().bv_size());
            turn = full(*current) - full(*first);
        }
        // Состояние в начале произвольного витка
        auto begin = [&](Env& iteration) {
            auto active = path;
            const bool counting = std::any_of(claims.begin(),claims.end(),[](auto& c) { return c.slope!=0; });
            if (current) active = active && !less(*current,*first) && less(*current,*end);
            else if (counting || count) active = active && turn >= 0 && turn < (count ? *count : forever);
            uncertain = false;
            for (auto& claim : claims) if (auto c = claimed(claim,iteration,active,turn)) active = active && *c;
            if (test) {
                calls(test->condition,iteration,active);
                exact = true;
                active = active && entry;
                active = active && guess(test->condition,iteration,active,exact);
                uncertain = !exact;
            } else if (ranged) {
                auto i = current ? *current : ctx.bv_const(("$iteration"+std::to_string(++fresh)).c_str(),first->get_sort().bv_size());
                if (leaked.contains(counter->varName)) iteration.forget(counter->varName);
                else iteration.vars.insert_or_assign(counter->varName,i);
                active = active && less(i,*end);
            } else uncertain = !count;
            if (!mapPlace.empty()) { // Ключ, до которого дошли, в map есть
                learnMap(mapPlace,iteration);
                const auto type = typeOf(counter->iterable);
                auto key = std::make_shared<IdentifierNode>(counter->varName);
                key->inferredType = std::make_shared<SimpleTypeNode>(scalar(type.substr(4,type.find(',')-4)));
                if (isIntegerTypeName(key->inferredType->toString())) learn(key->name,key->inferredType->toString(),iteration);
                else learnFact(key,iteration);
                auto keys = iteration.facts.find(mapPlace + "$keys");
                if (auto k = keyOf(key,iteration,active); k && keys!=iteration.facts.end()) active = active && z3::select(keys->second,*k);
            }
            return active;
        };
        // Проходим один виток вхолостую. done: с чем уходят на следующий, left: с чем выходят по break
        States done, left;
        auto rehearse = [&] {
            done.clear();
            left.clear();
            ++silent;
            Env trial = iteration;
            auto active = begin(trial);
            auto outer = std::exchange(backEdges,&done);
            auto away = std::exchange(exits,&left);
            active = walk(loopBody,fn,trial,active);
            backEdges = outer;
            exits = away;
            --silent;
            done.emplace_back(trial,active);
        };
        // Оставляет предположения, которые верны во всех этих состояниях. Спрашиваем сразу про все: ответ-пример
        // показывает, какие из них ложны. Возвращает, выбросили ли хоть одно
        auto keep = [&](const States& states) {
            const auto was = claims.size();
            for (auto& [last,end] : states) {
                if (end.is_false()) continue;
                std::erase_if(claims,[&](auto& c) { return !claimed(c,last,end,turn + 1); });
                while (!claims.empty()) {
                    if (!effort) { claims.clear(); break; }
                    --effort;
                    auto all = ctx.bool_val(true);
                    for (auto& c : claims) all = all && *claimed(c,last,end,turn + 1);
                    solver.reset();
                    solver.add(end && !all);
                    const auto answer = solve();
                    if (answer==z3::unsat) break;
                    size_t dropped = 0;
                    if (answer==z3::sat) {
                        auto model = solver.get_model();
                        dropped = std::erase_if(claims,[&](auto& c) { return model.eval(*claimed(c,last,end,turn + 1),true).is_false(); });
                    }
                    if (dropped) continue;
                    std::erase_if(claims,[&](auto& c) { return !holds(end,claimed(c,last,end,turn + 1)); }); // Вместе решатель не осилил
                    break;
                }
            }
            return claims.size()!=was;
        };

        // Верно до цикла и сохраняется каждым витком, значит, верно всегда. Не сохранилось: выбрасываем и проверяем
        // остальные заново, уже без него
        if (test) boundsOf(test->condition,modified,claims);
        if (!modified.empty()) {
            std::set<std::pair<std::string,std::string>> indexes;
            indexing(node,indexes);
            for (auto& [name,array] : indexes) if (modified.contains(name)) claims.push_back({name,false,{},{},-1,false,0,array});
            if (ranged) for (auto& [name,bits] : modified) if (bits==end->get_sort().bv_size()) claims.push_back({name,false,end,{},-1});
        }
        auto filter = [&] {
            std::erase_if(claims,[&](auto& c) { return !claimed(c,iteration,path,turn) || !holds(path,claimed(c,before,path,zero)); });
        };
        if (!inferring) claims.clear();
        filter();
        if (inferring && (!modified.empty() || !lengths.empty())) {
            rehearse();
            const auto known = claims.size();
            auto guessSlopes = [&](const std::string& name, bool length) {
                auto start = tracked(name,length,iteration), origin = tracked(name,length,before);
                if (!start || !origin) return;
                for (bool most : {true,false})
                    if (auto by = slope(done,name,length,*start,most); by && *by) claims.push_back({name,!most,origin,{},0,length,*by});
            };
            for (auto& [name,_] : modified) guessSlopes(name,false);
            for (auto& name : lengths) guessSlopes(name,true);
            bool again = claims.size()!=known;
            while (!claims.empty()) {
                if (std::exchange(again,false)) rehearse();
                if (!keep(done)) break;
                again = true;
            }
        }

        auto active = begin(iteration);
        if (uncertain) ++uncertainControl;
        auto version = [&](const Env& env) -> Value {
            auto it = env.facts.find(mapPlace + "$ver");
            return mapPlace.empty() || it==env.facts.end() ? Value{} : it->second;
        };
        const auto started = version(iteration);
        States turns;
        auto outer = std::exchange(backEdges,overMap || resized ? &turns : nullptr);
        auto away = std::exchange(exits,nullptr);
        active = walk(loopBody,fn,iteration,active);
        backEdges = outer;
        exits = away;
        if (overMap && remapped) { // Следующий виток упадёт, если за этот map поменяли
            turns.emplace_back(iteration,active);
            auto over = ctx.bool_val(false);
            Value same = ctx.bool_val(true);
            for (auto& [last,end] : turns) {
                if (end.is_false()) continue;
                auto now = version(last);
                over = over || end;
                same = same && now && started ? Value(*same && z3::implies(end,*now == *started)) : Value{};
            }
            check(node,{},"map " + mapPlace + (mapPlace.empty() ? "" : " ") + "unchanged during iteration",over.simplify(),same);
        }
        if (resized) {
            turns.emplace_back(iteration,active);
            auto over = ctx.bool_val(false);
            Value same = ctx.bool_val(true);
            for (auto& [last,end] : turns) {
                if (end.is_false()) continue;
                auto now = walked.empty() ? Value{} : tracked(walked,true,last);
                over = over || end;
                same = same && now ? Value(*same && z3::implies(end,z3::zext(*now,32) == *count)) : Value{};
            }
            check(node,{},"array " + walked + (walked.empty() ? "" : " ") + "unchanged during iteration",over.simplify(),same);
        }
        if (uncertain) --uncertainControl;

        // После цикла верно то, что верно и при обычном конце, и при каждом break
        const bool stopped = breaks(loopBody);
        const bool disturbed = test && changes(test->condition); // Условие посчитали ещё раз, уже после последнего витка
        if (stopped) keep(left);
        if (disturbed) std::erase_if(claims,[](auto& c) { return c.length || !c.measure.empty() || c.bound; });
        for (auto& [name,bits] : modified)
            env.vars.emplace(name,ctx.bv_const(("$about"+std::to_string(++fresh)).c_str(),bits));
        measure(env);
        auto total = ctx.bv_const(("$about.turns"+std::to_string(++fresh)).c_str(),64);
        if (std::any_of(claims.begin(),claims.end(),[](auto& c) { return c.slope!=0; })) path = path && total >= 0 && (!count ? total <= forever : stopped ? total <= *count : total == *count);
        for (auto& claim : claims) if (auto c = claimed(claim,env,path,total)) path = path && *c;
        if (test && !stopped) {
            bool known = true;
            auto stay = guess(test->condition,env,path,known);
            path = stay.simplify().is_true() ? ctx.bool_val(false) : path && !stay;
        }
    }

    z3::expr walk(const Node& node, const FunctionNode& fn, Env& env, z3::expr path)
    {
        // Если нету node'ы, возвращаем текущий путь без изменений
        if (!node) return path;

        // Обрабатываем блоки кода и другие узлы AST в зависимости от их типа
        if (auto block = dynamic_cast<BlockNode*>(node.get())) 
        {
            // Полный match: ветки разобрали все члены enum, а другое число даёт только каст n->Color: make и resize для enum запрещены
            if (auto& match = block->unreachable; match && !enumCasts().contains(match->type.substr(match->type.rfind('.') + 1))) return ctx.bool_val(false);

            // Обрабатываем каждое выражение в блоке по очереди
            for (auto& stmt : block->statements) 
            {
                if (path.is_false()) break; // Прерываем обработку блока, если путь недостижим
                path = walk(stmt,fn,env,path); // Обрабатываем текущее выражение в блоке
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

            // Чего eval не поняла, то guess заменяет новым булевским символом
            bool pred = true;
            auto condition = guess(branch->condition,env,path,pred);
            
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
            loop(node,fn,env,path);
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
            // Паника могла прервать тело где угодно, поэтому забываем всё, что внутри вообще могли поменять. Остальное прежнее
            forgetChanged(node,env);
            for (auto& handler : {attempt->panicBody,attempt->errorBody,attempt->finallyBody}) {
                Env local = env;
                walk(handler,fn,local,path);
            }
            --uncertainControl;
        } 
        else if (auto ret = dynamic_cast<ReturnNode*>(node.get())) 
        {
            assign("result",ret->expression,fn.returnType->toString(),env,path);
            for (auto& post : fn.contracts.post) {
                prepare(post,env,path);
                check(node,post,"ensures in "+fn.name,path,cleanupDepth ? Value{} : eval(post,env,path));
            }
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
            auto outer = std::exchange(written,m->accessExpression);
            calls(m->accessExpression,env,path);
            written = outer;
            if (m->expression) calls(m->expression,env,path); // У unset значения нет
            auto known = factsFrom(m->expression,env,path);
            auto value = m->expression ? eval(m->expression,env,path) : Value{};
            if (auto [map,key] = mapWrite(*m); key) changeMap(map,keyOf(key,env,path),true,env);
            auto cell = !m->expression ? "" : placeAt(m->accessExpression,env,path);
            if (!cell.ends_with(']')) cell.clear();
            if (typeOf(m->accessExpression).starts_with("array<")) env.pointers.clear();
            std::string last;
            for (auto link = dynamic_cast<AccessExpression*>(m->accessExpression.get()); link; link = dynamic_cast<AccessExpression*>(link->nextAccess.get()))
                last = link->nextAccess ? link->notation=="." ? link->memberName : "" : last;
            if (last.empty()) {
                Answer now;
                if (!nameless(cell)) now = valueOf(m->expression,rawType(m->accessExpression),env,path);
                env.dropCells();
                if (auto number = now.fields.find(""); number!=now.fields.end()) env.fields.emplace(cell,number->second);
            } else {
                auto key = placeOf(m->accessExpression);
                auto type = rawType(m->accessExpression);
                const bool tracked = env.fields.contains(key); // ensureField уже проверил, что за полем можно следить
                auto text = m->expression ? shapeOf(m->expression,env,path,type) : std::nullopt;
                env.writeField(last);
                if (auto place = placeOf(m->accessExpression); !place.empty() && !nameless(place)) {
                    for (auto& [suffix,fact] : known) env.facts.emplace(place + suffix,fact);
                    env.facts.insert_or_assign(place + "$set",bit(ctx.bool_val(m->expression!=nullptr)));
                }
                auto number = m->expression && isFloat(type) && isFloat(typeOf(m->expression)) ? evalReal(m->expression,env,path) : Value{};
                if (tracked && number) env.fields.emplace(key,real(*number,type));
                if (tracked && value && isIntegerTypeName(type))
                    if (auto w = widen(*value,typeOf(m->expression),integerWidth(type))) env.fields.emplace(key,*w);
                if (text && !text->string) text->parameter = true;
                if (text && (type=="string" || type.starts_with("array<")) && !nameless(key)) env.buffers.emplace(key,*text);
            }
        } 
        else if (dynamic_cast<BreakNode*>(node.get()) || dynamic_cast<ContinueNode*>(node.get())) 
        {
            if (auto states = dynamic_cast<ContinueNode*>(node.get()) ? backEdges : exits) states->emplace_back(env,path);
            return ctx.bool_val(false);
        } 
        else 
        {
            calls(node,env,path);
            if (auto c = callOf(node); c && c->callee=="panic") return ctx.bool_val(false);
        }
        return path;
    }

    void snapshot(const FunctionNode& fn, const Env& from, Env& to, const z3::expr& path) { // old(...)
        for (auto& [name,expr] : fn.contracts.snapshots) {
            if (auto v = eval(expr,from,path)) to.vars.emplace(name,*v);
            else if (auto v = isFloat(typeOf(expr)) ? evalReal(expr,from,path) : Value{}) to.floats.emplace(name,*v);
        }
    }

    void begin(const FunctionNode& fn) {
        currentFn = &fn;
        testing = std::find(fn.labels.begin(),fn.labels.end(),"@test")!=fn.labels.end();
        patience = maxTimeouts;
        effort = 400;
        solver.set("timeout",timeoutMs);
        panicDepth = flow.caughtLambdas.contains(&fn) ? 1 : 0;
        inputs.clear();
        results.clear();
        answers.clear();
        signedInputs.clear();
        leaked.clear();
        shared.clear();
        own.clear();
        delegated.clear();
        written = nullptr;
        if (delegates(fn)) for (auto& lead : leading(fn)) delegated.insert(lead.call);
        if (flow.guarded.contains(&fn)) // Ответит вызывающий: только он знает, что за лямбду передал
            if (auto last = callOf(dynamic_cast<BlockNode*>(fn.body.get())->statements.back())) delegated.insert(last);
        list = {};
        lasting.clear();
        for (auto& [name,known] : steady)
            if (fn.body && !assigns(fn.body,name) && std::none_of(fn.parameters.begin(),fn.parameters.end(),[&](auto& p){ return p.second==name; }) &&
                std::none_of(fn.captures.begin(),fn.captures.end(),[&](auto& p){ return p.second==name; })) lasting.emplace(name,known);
    }

    // Глобальные массивы, которые никто не укорачивает и не подменяет: их длина известна в любой функции
    std::map<std::string,std::pair<Shape,bool>> steady;
    bool runsCode(const Node& n) const { // Зовёт ли выражение чей-то код: он мог бы прочитать массив, который ещё не создан
        if (!n) return false;
        if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && b->overload) return true;
        if (auto c = dynamic_cast<CallNode*>(n.get()))
            if (functions.contains(c->callee) || c->functionValueType || c->calleeValue || external.contains(c->callee) || !constructed(*c,structs).empty()) return true;
        if (auto access = dynamic_cast<AccessExpression*>(n.get()))
            for (auto link = access; auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get()); link = next) if (callOf(next->expression)) return true;
        bool found = false;
        children(n,[&](const Node& child) { found = found || runsCode(child); });
        return found;
    }
    void findSteady(const ProgramNode& program) {
        std::vector<const VariableAssignNode*> arrays;
        bool early = false; // Какая-то функция работает ещё до main
        std::set<std::string> replaced, grown, shrunk;
        bool unknown = false;
        std::function<void(const Node&)> scan = [&](const Node& n) {
            if (!n) return;
            if (auto v = dynamic_cast<VariableReassignNode*>(n.get())) replaced.insert(v->name);
            if (auto fn = dynamic_cast<FunctionNode*>(n.get())) { if (fn->typeParameters.empty()) scan(fn->body); return; }
            if (auto record = dynamic_cast<StructNode*>(n.get())) { if (record->typeParameters.empty()) scan(record->body); return; }
            if (auto ns = dynamic_cast<NamespaceNode*>(n.get())) {
                if (auto body = dynamic_cast<BlockNode*>(ns->body.get())) for (auto& stmt : body->statements)
                    if (auto global = dynamic_cast<VariableAssignNode*>(stmt.get())) early = early || runsCode(global->expression);
                return scan(ns->body);
            }
            if (auto c = dynamic_cast<CallNode*>(n.get()); c && c->changesArgument && !functions.contains(c->callee) && !c->arguments.empty()) {
                static const std::set<std::string> harmless{"reserve","copyInto","del","send","close"};
                const auto type = bare(typeOf(c->arguments[0]));
                if (c->callee=="push") grown.insert(type);
                else if (c->callee=="pop" || c->callee=="resize") shrunk.insert(type);
                else if (!harmless.contains(c->callee)) unknown = true;
                if (type.empty()) unknown = true;
            }
            children(n,scan);
        };
        for (auto& node : program.body) {
            scan(node);
            auto global = dynamic_cast<VariableAssignNode*>(node.get());
            if (!global) continue;
            early = early || runsCode(global->expression);
            if (global->type && global->type->toString().starts_with("array<") &&
                (dynamic_cast<BlockNode*>(global->expression.get()) || dynamic_cast<NoneNode*>(global->expression.get()))) arrays.push_back(global);
        }
        if (early || unknown) return;
        for (auto global : arrays) {
            const auto type = bare(global->type->toString());
            if (replaced.contains(global->name) || shrunk.contains(type)) continue;
            auto shape = memory.shape(global->expression,Env{},[](const Node&){ return Value{}; },global->type->toString());
            if (!shape) continue;
            shape->capacity.reset();
            shape->parameter = true;
            steady.emplace(global->name,std::pair{*shape,!grown.contains(type)});
        }
    }

    // i32 z = 10 / k снаружи функций: считается до main, и паника там такая же
    void analyzeGlobals(const Node& n) {
        if (auto ns = dynamic_cast<NamespaceNode*>(n.get())) return analyzeGlobals(ns->body);
        if (auto block = dynamic_cast<BlockNode*>(n.get())) {
            for (auto& stmt : block->statements) analyzeGlobals(stmt);
            return;
        }
        auto global = dynamic_cast<VariableAssignNode*>(n.get());
        if (!global || !global->expression) return;
        static const FunctionNode outside;
        begin(outside);
        inferring = true;
        auto env = entryEnv(outside);
        auto path = ctx.bool_val(true);
        calls(global->expression,env,path);
    }

    void analyzeFunction(const FunctionNode& fn) {
        std::function<bool(const Node&)> loops = [&](const Node& n) {
            if (dynamic_cast<ForNode*>(n.get()) || dynamic_cast<WhileNode*>(n.get())) return true;
            bool found = false;
            if (!dynamic_cast<LambdaNode*>(n.get())) children(n,[&](const Node& child) { found = found || loops(child); });
            return found;
        };
        started = findings.size();
        const auto expectedBefore = expected.size();
        inferring = !loops(fn.body);
        analyze(fn);
        if (!hopeless()) return;
        findings.erase(findings.begin() + started,findings.end());
        expected.resize(expectedBefore);
        inferring = true;
        analyze(fn);
    }
    void analyze(const FunctionNode& fn) {
        begin(fn);
        auto env = entryEnv(fn);
        auto path = ctx.bool_val(true);
        for (auto& [type,name] : fn.parameters) 
        {
            auto t = scalar(type->toString());

            if (isIntegerTypeName(t)) 
            {
                auto v = ctx.bv_const(name.c_str(),integerWidth(t));
                inputs.emplace(name,v);
                env.vars.emplace(name,v);
                if (!isUnsignedTypeName(t) && t!="i1") signedInputs.insert(name);
            } 
            else if (isFloat(t)) env.floats.emplace(name,ctx.constant(name.c_str(),real(ctx.fpa_val(0.0),t).get_sort()));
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
            else if (auto it = comparators.find(&fn); it!=comparators.end())
                env.pointers.emplace(name,memory.lent(std::max(1u,scalarSize(t.substr(4,t.size()-5))),it->second));
        }

        // Проверяем requires (предусловия)  функции перед анализом тела функции
        for (auto& pre : fn.contracts.pre) {
            prepare(pre,env,path);
            if (auto v = eval(pre,env,path)) path = path && truth(*v);
        }

        // Фотографирум значения переменных для снапшотов (snapshots) перед выполнением тела функции
        // Чтобы потом можно было проверять ensures (постусловия) функции
        for (auto& [_,expr] : fn.contracts.snapshots) prepare(expr,env,path);
        snapshot(fn,env,env,path);

        effort = 400;
        findLeaked(fn.body);
        if (auto body = dynamic_cast<BlockNode*>(fn.body.get())) for (auto& stmt : body->statements) findShared(stmt,false);
        else findShared(fn.body,false);
        for (auto& name : leaked) env.forget(name);
        findOwn(fn);
        list = findAddressList(fn,external,layouts,windows);

        auto end = walk(fn.body,fn,env,path);
        if (flow.caughtLambdas.contains(&fn) && !leaves(fn.body)) {
            solver.reset();
            solver.add(end);
            if (solve()==z3::unsat) panicking.insert(&fn);
        }
        if (!end.is_false() && fn.returnType->toString()=="void")
            for (auto& post : fn.contracts.post) {
                prepare(post,env,end);
                check(post,post,"ensures in "+fn.name,end,eval(post,env,end));
            }
    }

    // Размер @repr(C) структуры: поля в ней только скаляры, указатели и массивы фиксированной длины.
    // 0, если это обычная структура или тип поля мы не знаем
    static unsigned recordSize(const StructNode& record, std::vector<Field>& fields) {
        auto body = dynamic_cast<BlockNode*>(record.body.get());
        if (!record.reprC || !body) return 0;
        unsigned size = 0, align = 1;
        for (auto& member : body->statements) {
            auto field = dynamic_cast<VariableAssignNode*>(member.get());
            auto width = field && field->type ? scalarSize(field->type->toString()) : 0;
            if (!width) return 0;
            size = (size + width - 1) / width * width;
            fields.push_back({field->name,field->type->toString(),size,width,field->fixedCount});
            size += width * std::max(1u,field->fixedCount);
            align = std::max(align,width);
        }
        return (size + align - 1) / align * align;
    }

    void collect(const Node& n, const std::string& prefix = {}) {
        if (auto f = dynamic_cast<FunctionNode*>(n.get())) {
            if (!f->pluginPath.empty()) return; // чужую память портить не может, а ответ его мы не знаем
            if (!f->foreignLibrary.empty()) {
                const auto& lib = f->foreignLibrary;
                windows = windows || lib=="ws2_32";
                external.emplace(f->name, lib=="c" || lib=="ucrtbase" || lib=="ws2_32" ? f->foreignSymbol : "");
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
            structs.emplace(record->name,record);
            if (!prefix.empty() && !record->name.starts_with(prefix + ".")) structs.emplace(prefix + "." + record->name,record);
            std::vector<Field> fields;
            if (auto size = recordSize(*record,fields)) {
                memory.records.emplace(record->name,size);
                layouts.emplace(record->name,fields);
                if (!prefix.empty() && !record->name.starts_with(prefix + ".")) {
                    memory.records.emplace(prefix + "." + record->name,size);
                    layouts.emplace(prefix + "." + record->name,fields);
                }
            }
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
            if (auto body = dynamic_cast<BlockNode*>(ns->body.get())) for (auto& stmt : body->statements)
                if (auto constant = dynamic_cast<VariableAssignNode*>(stmt.get()); constant && constant->isConst && constant->type) {
                    auto number = dynamic_cast<NumberNode*>(constant->expression.get());
                    const auto type = scalar(constant->type->toString());
                    if (number && isIntegerTypeName(type) && constant->name.find('.')!=std::string::npos)
                        members.emplace(constant->name,ctx.bv_val(number->value,integerWidth(type)));
                }
            collect(ns->body, prefix.empty() ? ns->name : prefix + "." + ns->name);
        } else if (auto block = dynamic_cast<BlockNode*>(n.get()))
            for (auto& stmt : block->statements) collect(stmt,prefix);
    }
public:
    explicit Analysis(unsigned timeout) : timeoutMs(timeout) {}
    Report run(const ProgramNode& program, const Progress& progress) {
        Report report;
        if (progress) progress("MONOSAFE: building control-flow graphs");
        for (auto& node : program.body) {
            collect(node); 
            // Собираем информацию о функциях, методах, полях массивов и namespaces
            auto global = dynamic_cast<VariableAssignNode*>(node.get()); 
            // Проверяем, является ли узел глобальной переменной
            if (global && !global->isConst) globals.insert(global->name);
            if (!global || !global->isConst || !global->type || !isIntegerTypeName(global->type->toString())) continue;
            // Если глобалки нету нихуя, пропускаем этот узел
            if (auto literal = dynamic_cast<NumberNode*>(global->expression.get()))
                constants.emplace(global->name,ctx.bv_val(literal->value,integerWidth(global->type->toString())));
            // Если глобальная переменная является числовым литералом, добавляем её в константы
        }
        memory.custom = [&](const std::string& name){ return functions.contains(name); };
        for (auto& node : program.body) findValues(node);
        findSorts(program);
        findSteady(program);
        std::vector<const FunctionNode*> all; // Собираем все функции и методы для анализа
        for (auto& [name,fn] : functions) all.push_back(fn); // Добавляем все функции в список для анализа
        all.insert(all.end(),methods.begin(),methods.end()); // Добавляем все методы в список для анализа
        flow = buildFlow(all,structs,report,progress); // Строим графы потока управления для всех функций и методов
        if (progress) progress("MONOSAFE: Z3 contracts and memory bounds");
        for (auto fn : all) if (flow.active.count(fn)) {
            if (!fn->inferredEffects.empty())
                report.activeEffects.push_back({fn->name, fn->line, {fn->inferredEffects.begin(), fn->inferredEffects.end()}});
            analyzeFunction(*fn);
        }
        for (auto& node : program.body) analyzeGlobals(node);
        for (auto& [site,lambda] : expected)
            findings.push_back({panicking.contains(lambda) ? Verdict::Proven : Verdict::Unknown, site->line, site->column, -1, "expected panic", {}, false});
        report.findings = std::move(findings);
        return report;
    }
};
}

// Z3 4.16.0-1 из MSYS2 считает, что -0x80000000 != 0x80000000. С таким Z3 доказанное может оказаться ложью
void checkZ3() {
    z3::context ctx;
    const auto least = ctx.bv_val(uint64_t{1} << 31,32);
    if (!(-least == least).simplify().is_true())
        throw std::runtime_error("this build of Z3 calculates wrong, use the one from github.com/Z3Prover/z3/releases");
}

Report analyze(const ProgramNode& program, Progress progress, unsigned timeoutMs) {
    checkZ3();
    return Analysis(timeoutMs).run(program,progress);
}

std::vector<Finding> verify(const ProgramNode& program, unsigned timeoutMs) {
    return analyze(program,{},timeoutMs).findings;
}
}
