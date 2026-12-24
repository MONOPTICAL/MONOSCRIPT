#pragma once
#include "AST.h"
#include <monosafe/verify.h>
#include <algorithm>

namespace monosafe {
struct Flow {
    std::set<const FunctionNode*> active;
    std::set<const FunctionNode*> caughtLambdas;
    std::map<const CallNode*, std::vector<const FunctionNode*>> callbacks;
    std::set<const ASTNode*> reachable;
    std::map<const ASTNode*, std::set<std::string>> changed;
    std::set<const ASTNode*> effects;
    std::set<const FunctionNode*> guarded; // Вроде assert_panics: ловят панику лямбды и паникуют сами, если её не было
    std::set<const FunctionNode*> open; // Переданы как значения: кто и с чем их позовёт, не видно
};
// Может ли вызов поменять то, что видно снаружи: объект из аргумента, глобальную переменную
// fresh: init вызвали у только что созданного объекта, его полей снаружи ещё никто не видел
inline bool mutates(const FunctionNode& fn, bool fresh = false) {
    if (fn.inferredEffects.contains("state.mutate") || fn.inferredEffects.contains("unknown")) return true;
    if (!fresh && (fn.name=="init" || fn.name.starts_with("init("))) return true; // init пишет в self, но эффектом это не считается
    // "$f" значит, что эффекты зависят от функции, которую передали в параметр f
    return std::any_of(fn.inferredEffects.begin(),fn.inferredEffects.end(),[](auto& e){ return e.starts_with('$'); });
}
using Structs = std::map<std::string,const StructNode*>;
// Поля, которым P() задаёт значение. Их выражения выполняются при каждом создании объекта
std::vector<const VariableAssignNode*> defaults(const StructNode& record);
// Объекты какой структуры создаёт встроенный вызов: P(...), make<P>(n), resize(a, n). Пусто, если никакой
std::string constructed(const CallNode& call, const Structs& structs);
// init, который при этом выполнится: выбранный семантикой, а без её подсказки тот, что без параметров
const FunctionNode* initOf(const StructNode& record, const std::string& chosen);
Flow buildFlow(const std::vector<const FunctionNode*>& functions, const Structs& structs, Report& report, const Progress& progress);
}
