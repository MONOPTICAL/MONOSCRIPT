#pragma once
#include "AST.h"
#include <z3++.h>
#include <functional>
#include <optional>
#include <algorithm>

namespace monosafe {
using Node = std::shared_ptr<ASTNode>;
using Value = std::optional<z3::expr>;
using Scalars = std::map<std::string,z3::expr>;

// Значение enum хранится как i32
inline std::string scalar(const std::string& type) { return enumTypeNames().contains(type) ? "i32" : type; }
// "array<json.Value>" -> "array<Value>": внутри namespace тот же тип бывает записан коротко
inline std::string bare(const std::string& type) {
    std::string out;
    size_t word = 0;
    for (char c : type) {
        if (c=='.') { out.resize(word); continue; }
        out += c;
        if (!std::isalnum(static_cast<unsigned char>(c)) && c!='_') word = out.size();
    }
    return out;
}

// Тип значения до каста. У сравнений, and и or семантика порой оставляет тип операндов, а получается всегда i1
inline std::string rawType(const Node& n) {
    if (auto b = dynamic_cast<BinaryOpNode*>(n.get()); b && !b->overload && !b->pipe)
        if (b->op=="and" || b->op=="or" || b->op.find("cmp_")!=std::string::npos) return "i1";
    if (auto u = dynamic_cast<UnaryOpNode*>(n.get()); u && u->op=="nullcheck") return "i1"; // ?r
    return n && n->inferredType ? scalar(n->inferredType->toString()) : "";
}

inline std::string typeOf(const Node& n) {
    if (!n) return "";
    return n->implicitCastTo ? scalar(n->implicitCastTo->toString()) : rawType(n);
}
inline std::string identifier(const Node& n) {
    auto id = dynamic_cast<IdentifierNode*>(n.get());
    return id ? id->name : "";
}
// "a.b.c" для цепочки из одних полей, иначе пусто
inline std::string placeOf(const Node& n) {
    if (auto name = identifier(n); !name.empty()) return name;
    auto access = dynamic_cast<AccessExpression*>(n.get());
    auto place = access ? identifier(access->expression) : "";
    for (auto link = access; link && !place.empty() && link->nextAccess;) {
        auto next = dynamic_cast<AccessExpression*>(link->nextAccess.get());
        auto name = next ? identifier(next->expression) : "";
        place = link->notation=="." && !name.empty() ? place + "." + name : "";
        link = next;
    }
    return place;
}
// Место бывает и таким: "a.items[#12].n". В скобках номер выражения индекса, см. Memory::place
inline std::string rootOf(const std::string& place) { return place.substr(0,place.find_first_of(".[$")); }
inline bool under(const std::string& key, const std::string& place) { // Лежит ли key внутри place
    return key.size()>place.size() && key.starts_with(place) && (key[place.size()]=='.' || key[place.size()]=='[' || key[place.size()]=='$');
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
    std::string type; // "array<i32>"
};
struct Pointer {
    unsigned id, width;
    z3::expr offset, bytes, present;
    bool heap, readOnly, freed, parameter;
};
// Что мог поменять кусок кода: поля с такими именами и длины массивов таких типов, в каком бы объекте они ни лежали
struct Footprint {
    bool all = false; // Неизвестно что
    bool foreign = false; // Известная функция C: всё, кроме длин массивов в переменных
    bool cells = false; // Элементы каких-то массивов
    bool capacities = false; // Запас места: reserve длину не меняет
    std::set<std::string> fields, arrays;
};
struct Env {
    Scalars vars;
    Scalars floats; // Переменные float и f64
    std::map<std::string,Shape> buffers;
    std::map<std::string,Pointer> pointers;
    Scalars fields; // Числа в полях объектов: "r.pos". На тот же объект может смотреть и другая переменная
    // Что известно об остальном. Ключ это место и что про него знаем: "r$ok" у result, "e.name$set" заполнено ли late-поле,
    // "s$text" номер строки, "m$keys" множество ключей map, "m$ver" сколько раз его меняли. Место с точкой лежит в куче
    Scalars facts;
    void forgetFacts(const std::string& place) {
        std::erase_if(facts,[&](const auto& item){ return under(item.first,place); });
    }
    void forget(const std::string& name) {
        forgetFacts(name);
        vars.erase(name);
        floats.erase(name);
        std::erase_if(fields,[&](const auto& item){ return under(item.first,name); });
        buffers.erase(name);
        std::erase_if(buffers,[&](const auto& item){ return under(item.first,name); });
        pointers.erase(name);
    }
    void invalidate() {
        // Сама строка не меняется, но в поле могли положить другую
        std::erase_if(buffers, [](const auto& e){ return !e.second.string || e.first.find_first_of(".[")!=std::string::npos; });
        pointers.clear();
        fields.clear();
        std::erase_if(facts,[](const auto& e){ return e.first.find_first_of(".[")!=std::string::npos; });
    }
    // Записали в элемент какого-то массива или убрали его: прочитанным раньше элементам больше не верим
    void dropCells() {
        auto cell = [](const auto& e){ return e.first.find('[')!=std::string::npos; };
        std::erase_if(fields,cell);
        std::erase_if(buffers,cell);
        std::erase_if(facts,cell);
    }
    // Записали в поле какого-то объекта: под любым именем это мог быть он же
    void writeField(const std::string& field) {
        auto inside = [&](const auto& e){
            for (size_t at = e.first.find("." + field); at!=std::string::npos; at = e.first.find("." + field,at+1)) {
                auto end = at + 1 + field.size();
                if (end==e.first.size() || e.first[end]=='.' || e.first[end]=='[' || e.first[end]=='$') return true;
            }
            return false;
        };
        std::erase_if(fields,inside);
        std::erase_if(buffers,inside);
        std::erase_if(facts,inside);
    }
    // Дотянется ли код до переменной с таким именем и может ли он оставить себе то, что в ней лежит
    struct Reach {
        std::function<bool(const std::string&)> touches = [](auto&){ return true; };
        std::function<bool(const std::string&)> keeps = [](auto&){ return true; };
    };
    // length: новая неизвестная длина. Массив, про который знаем только мы (parameter = false), никто другой не поменяет
    void change(const Footprint& changed, const Reach& reach, const std::function<z3::expr()>& length) {
        if (changed.all) return invalidate();
        if (changed.foreign) {
            auto arrays = buffers;
            std::erase_if(arrays,[](const auto& e){ return e.second.string || e.first.find_first_of(".[")!=std::string::npos; });
            invalidate();
            buffers.merge(arrays);
        }
        pointers.clear();
        if (changed.cells) dropCells();
        if (changed.capacities) for (auto& [_,b] : buffers) b.capacity.reset();
        for (auto& field : changed.fields) writeField(field);
        std::erase_if(buffers,[&](auto& e) {
            auto& b = e.second;
            if (b.string) return false;
            const bool touched = b.parameter || reach.touches(rootOf(e.first)), kept = touched && !b.parameter && reach.keeps(rootOf(e.first));
            if (touched && (b.type.empty() || changed.arrays.contains(bare(b.type)))) {
                if (b.parameter || kept) return true;
                b.length = length();
                b.capacity.reset();
            }
            if (kept) b.parameter = true; // Теперь у него могут быть два имени
            return false;
        });
    }
    void mutate(const Shape& shape) {
        // Two distinct parameters can still be references to the same array, but only if their types match:
        // the language has no conversion between array types.
        std::erase_if(buffers, [&](auto& e) {
            return shape.parameter && e.second.parameter && bare(e.second.type) == bare(shape.type) && e.second.id != shape.id;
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
    std::vector<z3::expr> pins; // Выражения индексов из мест: пока они живы, их номера никто не займёт
    z3::expr zero() const { return ctx.bv_val(0,64); }
    bool socketOp(const CallNode& call, const std::string& name, Env& env, const Eval& eval, const Check& check);
public:
    explicit Memory(z3::context& ctx): ctx(ctx) {}
    std::map<std::string,std::string> external; // extern-функция -> её имя в C; пусто, если библиотеку мы не знаем
    std::function<bool(const std::string&)> custom = [](auto&){ return false; }; // Своя ли это функция, а не встроенная
    std::map<std::string,unsigned> records;     // размеры @repr(C) структур в байтах
    std::map<const CallNode*,unsigned> sorts;   // qsort с безобидной функцией сравнения -> размер элемента
    std::map<const CallNode*,z3::expr> stored;  // что лежало в переменной, когда взяли её addr()
    Shape parameter(const std::string& name, const std::string& type, z3::expr& path);
    void ensureShape(const Node& n, Env& env, z3::expr& path, const Eval& eval);
    std::string cell(const z3::expr& index);
    // Как placeOf, но понимает и индексы: у a[i] и a[j] место одно, если i и j это одно и то же выражение Z3
    std::string place(const Node& n, const Eval& eval);
    z3::expr anyLength(unsigned atMost = 2147483647);
    std::optional<Shape> shape(const Node& n, const Env& env, const Eval& eval, const std::string& declared = {});
    std::optional<Pointer> pointer(const Node& n, const Env& env, const Eval& eval);
    Pointer lent(unsigned width, unsigned bytes); // Адрес, который C даёт на время вызова
    std::optional<Pointer> borrowed(const Node& n, const Env& env, const Eval& eval);
    std::optional<Pointer> allocation(const CallNode& call, const Eval& eval);
    bool arrayOp(const CallNode& call, Env& env, const Eval& eval, const Check& check);
    bool borrows(const CallNode& call, size_t argument) const;
    static bool modeled(const std::string& name);
    static bool writes(const std::string& name); // Может ли она писать по указателю
    bool nativeOp(const CallNode& call, const std::string& name, Env& env, const Eval& eval, const Check& check);
};
}
