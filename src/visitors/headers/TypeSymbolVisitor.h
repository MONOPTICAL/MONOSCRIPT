#ifndef SYMANTICVISITOR_H
#define SYMANTICVISITOR_H

#include <set>
#include <map>
#include "../../parser/headers/AST.h"
#include "../../errors/headers/ErrorEngine.h"
#include "../../loader/headers/loader.h"
#include "../../includes/ic.hpp"
#include "Register.h"
#include "Effects.h"
#include "BuiltIn.h"
#include <fstream>
#include <string>

struct Context {
    std::vector<std::string> labels;
    std::unordered_map<std::string, std::shared_ptr<ASTNode>> variables;
    std::unordered_map<std::string, std::shared_ptr<ASTNode>> functions;
    std::unordered_map<std::string, std::shared_ptr<ASTNode>> namespaces; // Пространства имён в текущем контексте
    std::unordered_map<std::string, std::string> structsFullName; // Полное имя структуры по её локальному имени
    std::string scopePath; // Путь области видимости, например "h" для h::local 1
    std::string currentFunctionName;
    std::string currentNamespace;
    std::shared_ptr<TypeNode> returnType;
    int unsafeDepth = 0;
    int resultHandlerDepth = 0;
    bool returnedValue = false;
    bool isStruct = false; // Контекст полей структуры
};

// Локальная функция видна под своим именем, а её настоящее имя другое (h::local 1)
inline std::shared_ptr<FunctionNode> findLocalFunction(const Context& context, const std::string& name) {
    auto found = context.functions.find(name);
    if (found == context.functions.end()) return nullptr;
    auto function = std::dynamic_pointer_cast<FunctionNode>(found->second);
    return function && function->name != name ? function : nullptr;
}

inline bool isFloatType(const std::string& type) {
    return type == "float" || type == "f64";
}

bool hasLabel(const std::shared_ptr<FunctionNode>& function, const std::string& label);
std::string moduleNameOf(const std::string& path); // имя модуля по пути файла
bool checkIntLimits(const std::string& type, int64_t value); // влезает ли литерал в целый тип

class TypeSymbolVisitor : public ASTNodeVisitor {

private:
    EffectAnalysis analysis;
    bool borrowedReference(const std::shared_ptr<ASTNode>& expr, bool shallowCopy, bool globals);
    void trackMutation(ASTNode&, const std::shared_ptr<ASTNode>&);
    std::unique_ptr<ErrorEngine>                                    errorEngine;

    std::vector<Context>                                            contexts;
    std::vector<std::shared_ptr<ASTNode>>                           hoistedStructs;
    // Полное имя структуры (Xyi.x) по короткому: лежит в контексте, где её объявили, а не в текущем
    // P -> main.P, a.P или P: локальная, из своего namespace, верхнего уровня, единственная в чужих namespace
    std::string                                                     structFullName(const std::string& name, const std::shared_ptr<ASTNode>& node = nullptr);
    std::map<std::string, std::vector<std::string>>                 namespaceStructs; // P -> a.P, b.P
    // Внутри namespace Xyi короткое x это переменная Xyi.x: переписывает имя на полное
    void                                                            resolveNamespaceVariable(std::string& name) const;
    void                                                            qualifyStructNames(const std::shared_ptr<TypeNode>& type);

    bool                                                            lastAccessResultField = false; // r.value и прочие поля result только для чтения
    bool                                                            checkResultLiteral(const std::shared_ptr<ASTNode>& node, const std::string& targetType);
    // Копии шаблонов: добавляются в программу после обхода, из какого модуля шаблон
    std::vector<std::shared_ptr<ASTNode>>                           genericInstances;
    std::map<std::string, std::string>                              genericModules;
    std::map<std::string, std::string>                              genericNamespaces; // m.sort -> m: копия шаблона проверяется внутри своего namespace
    std::map<std::string, std::shared_ptr<StructNode>>              genericStructs; // Stack -> шаблон [struct]Stack<T>
    std::map<std::string, std::vector<std::shared_ptr<FunctionNode>>> overloads; // f -> f(i32), f(string)
    std::string                                                     resolveOverload(const std::string& name, const std::vector<std::shared_ptr<FunctionNode>>& candidates,
                                                                        CallNode& call, const std::vector<std::shared_ptr<TypeNode>>& argTypes, size_t skip = 0); // skip: self у метода
    std::vector<std::shared_ptr<FunctionNode>>                      findMethods(const std::shared_ptr<StructNode>& structure, const std::string& name); // push и push(i32), push(string)
    void                                                            instantiateStruct(const std::string& name); // Stack<i32> -> копия шаблона
    // Шаблон, который зовёт себя с новым типом (deep([x])), не остановился бы никогда
    int                                                             templateDepth = 0;
    int                                                             templateCopies = 0;
    bool                                                            templateLimitHit = false;
    void                                                            checkTemplateLimit(const std::string& name, const std::string& arguments, const std::shared_ptr<ASTNode>& usage);
    std::string                                                     instantiateGeneric(const std::shared_ptr<FunctionNode>& generic, CallNode& call,
                                                                        const std::vector<std::shared_ptr<TypeNode>>& argTypes);
    bool                                                            lastAccessIndexedString = false; // Последнее звено цепочки это s[i]: писать туда нельзя
    void                                                            checkCharCast(ASTNode& node);
    void                                                            checkCast(const std::string& from, const std::string& to, ASTNode& node);
    void                                                            visitCast(UnaryOpNode& node);
    bool                                                            insideMethod = false;
    void                                                            warnDeadCode(const BlockNode& block);
    void checkMatch(MatchInfo& match, const std::shared_ptr<ASTNode>& node);
    std::set<int>                                                   deadLines; // О коде шаблона предупреждаем один раз, а не для каждой копии
    void                                                            checkCallArguments(std::vector<std::shared_ptr<ASTNode>>& arguments,
                                                                        const std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>>& parameters,
                                                                        size_t firstParameter, const std::string& name);
    // final без значения: присвоена точно, присвоена хотя бы на одном пути, и в каком цикле объявлена
    std::set<const ASTNode*>                                        assignedFinals;
    std::set<const ASTNode*>                                        maybeAssignedFinals;
    std::map<const ASTNode*, int>                                   finalLoopDepth;
    // Узлы живут до конца проверки: иначе адрес освобождённого занял бы новый узел и выглядел бы уже присвоенным
    std::vector<std::shared_ptr<ASTNode>>                           deferredFinals;
    std::set<std::shared_ptr<ASTNode>>                              readVariables;
    std::map<std::string, std::shared_ptr<FunctionNode>> foreignSymbols; // имя функции C и её первое объявление
    std::vector<std::pair<std::shared_ptr<VariableAssignNode>, std::shared_ptr<ASTNode>>> localResults; // переменные result<> текущей функции и их объявления
    int                                                             loopDepth = 0;
    void                                                            checkFinalAssigned(const std::shared_ptr<ASTNode>& variable, const std::string& name, const std::shared_ptr<ASTNode>& usage);

    std::vector<std::string>                                        types;

    Registry                                                        registry;

    std::shared_ptr<ProgramNode>                                    program; // Только для отладки

    std::string                                                     currentModuleName;

    // Все функции верхнего уровня по внутреннему имени, собранные до проверки тел
    std::unordered_map<std::string, std::shared_ptr<ASTNode>>       declaredFunctions;

    // Что видно каждому модулю: имя в коде -> функция. Свои функции плюс импортированные
    std::unordered_map<std::string,
        std::unordered_map<std::string, std::shared_ptr<FunctionNode>>> moduleScopes;

    // Чей это namespace и какие модули импортировал каждый модуль. Чужой namespace виден только через use в этом же файле
    std::unordered_map<std::string, std::string>                    namespaceModules;
    std::unordered_map<std::string, std::set<std::string>>          importedModules;
    void                                                            checkNamespaceVisible(const std::string& name, const std::shared_ptr<ASTNode>& node);
    void                                                            checkNotPrivate(const std::string& function, const std::shared_ptr<ASTNode>& node);

    void                                                            collectDeclarations(ProgramNode& node);

    // В @pure нельзя завести новую ссылку на объект, который передали снаружи
    // Имя константы, объект которой можно изменить через это значение. Пусто, если такой нет
    std::string                                                     constantBehind(const std::shared_ptr<ASTNode>& expr, bool shallowCopy = false);
    bool                                                            holdsObject(const std::shared_ptr<TypeNode>& type);
    void                                                            checkConstAlias(const std::shared_ptr<ASTNode>& expr, bool shallowCopy = false);
    void                                                            checkConstArguments(const std::vector<std::shared_ptr<ASTNode>>& arguments, const std::string& callee, bool keeps = false);
    void                                                            checkPureAlias(const std::shared_ptr<ASTNode>& expr, bool shallowCopy = false);
    // В @pure локальная func получает только лямбду (она тоже @pure), func-параметр или @pure функцию: тогда её вызов чистый
    void                                                            checkPureFuncSource(const std::shared_ptr<ASTNode>& expr, const std::string& name);

    /*
    Проверяет, существует ли переменная в реестре(если переданный node является идентификатором)
    */
   
    std::shared_ptr<TypeNode>                                       checkForIdentifier(std::shared_ptr<ASTNode>& node);

    void                                                            castNumbersInBinaryTree(
                                                                        std::shared_ptr<ASTNode>& node, 
                                                                        const std::string& expectedType);
    
    void                                                            validateCollectionElements(
                                                                        const std::shared_ptr<TypeNode>& expectedType,
                                                                        const std::shared_ptr<ASTNode>& expr,
                                                                        bool isAuto);

    void                                                            applyImplicitCastToNumeric(
                                                                        const std::shared_ptr<TypeNode>& expectedType,
                                                                        const std::shared_ptr<ASTNode>& expr,
                                                                        int maxRank,
                                                                        bool isAuto);

    void                                                            handlePlusOperator(
                                                                        std::shared_ptr<BinaryOpNode>& node, 
                                                                        std::shared_ptr<TypeNode> leftType, 
                                                                        std::shared_ptr<TypeNode> rightType);

    void                                                            handleMinusOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);

    void                                                            handleMulOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);
                                                                            
    void                                                            handleDivOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);

    void                                                            handleModOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);

    void                                                            handleBitwiseOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);

    void                                                            handlePowOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);
    
    void                                                            handleCompareOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);

    void                                                            handleLogicalOperator(
                                                                            std::shared_ptr<BinaryOpNode>& node, 
                                                                            std::shared_ptr<TypeNode> leftType, 
                                                                            std::shared_ptr<TypeNode> rightType);

    void                                                            castAndValidate(
                                                                            const std::shared_ptr<ASTNode>& node, 
                                                                            const std::string& targetType, 
                                                                            TypeSymbolVisitor* visitor);

    // Настоящий тип выражения; пустая строка - выражение только из литералов
    std::string                                                     resolveExprType(
                                                                            const std::shared_ptr<ASTNode>& node);

    // Единые правила приведения: ставит нужные касты или выдаёт ошибку
    void                                                            checkConversion(
                                                                            const std::shared_ptr<ASTNode>& node,
                                                                            const std::string& targetType,
                                                                            const std::string& errorPrefix = "");

    bool                                                            checkLabels(
                                                                            const std::string& label);

    void                                                            findMaxRank(
                                                                            const std::shared_ptr<ASTNode>& node, 
                                                                            int& maxRank);

    int                                                             getTypeRank(
                                                                        const std::string& type);

    std::string                                                     getTypeByRank(
                                                                        int rank);
    
    bool                                                            isNegativeLiteral(const std::shared_ptr<ASTNode>& node);
    void                                                            widenLiteral(BinaryOpNode& node);
    void                                                            checkLiteralValues(const std::shared_ptr<ASTNode>& node, const std::string& targetType);
    void                                                            castAllNumbersToType(
                                                                        const std::shared_ptr<ASTNode>& node, 
                                                                        const std::string& targetType); 

    std::shared_ptr<TypeNode>                                       get_common_type_from_list(
                                                                            std::vector<std::shared_ptr<TypeNode>>& types,
                                                                            std::shared_ptr<ASTNode> error_context_node, // Для LogError в правильном контексте
                                                                            bool allow_numeric_promotion_for_simple_types);
    // [1, 2] или {} прямо в выражении: своего типа у литерала нет, его даёт переменная или параметр
    static bool isCollectionLiteral(const std::shared_ptr<ASTNode>& node);
    std::shared_ptr<TypeNode>                                       infer_collection_type_revised(std::shared_ptr<BlockNode> block);

public:
    EffectAnalysis& effectsAnalysis() { return analysis; }
                                                                    TypeSymbolVisitor()
                                                                    {
                                                                        // Инициализация контекста
                                                                        Context globalContext = {
                                                                            .variables = {},
                                                                            .functions = {},
                                                                            .currentFunctionName = "",
                                                                            .returnType = nullptr
                                                                        };
                                                                        contexts.push_back(globalContext);

                                                                        // Инициализация встроенных типов
                                                                        registerBuiltInTypes(registry);

                                                                        // Поиск файла TOML
                                                                        std::string TOML_path = loader::findTomlPath();
                                                                        if (TOML_path.empty()) {
                                                                            std::cerr << "Warning: Не удалось найти путь к TOML-файлу" << std::endl;
                                                                            exit(1);
                                                                        }

                                                                        // Инициализация встроенных функций
                                                                        registerBuiltInFunctions(registry, TOML_path);
                                                                    };

    void                                                            debugContexts();
    
    // node - где ошибка; без него берётся проверяемый сейчас оператор. hint - строка "= hint:" под кодом
    [[noreturn]] void                                               LogError(const std::string& message, std::shared_ptr<ASTNode> node = nullptr, const std::string& hint = "");
    std::shared_ptr<ASTNode>                                        currentStatement; // Оператор, который проверяется сейчас
    // Подсказки для "не найдено": похожее имя переменной, функции, поля или типа. Пусто, если похожего нет
    std::string                                                     hintVariable(const std::string& name);
    std::string                                                     autoHint(const std::string& message); // Подсказка к частым ошибкам по их тексту
    std::string                                                     hintFunction(const std::string& name);
    bool                                                            isRuntimeName(const std::string& name) const; // len, substr, ms_...: имя занято компилятором или рантаймом
    std::string                                                     hintType(const std::string& name);
    std::string                                                     hintField(const std::string& name, const std::shared_ptr<StructNode>& structure);

    void                                                            visit(SimpleTypeNode& node) override;
    void                                                            visit(GenericTypeNode& node) override;
    void                                                            visit(ProgramNode& node) override;
    void                                                            visit(NamespaceNode& node) override;
    void                                                            visit(FunctionNode& node) override;
    void                                                            visit(StructNode& node) override;
    void                                                            visit(BlockNode& node) override;
    void                                                            visit(VariableAssignNode& node) override;
    void                                                            visit(ReassignMemberNode& node) override;
    void                                                            visit(VariableReassignNode& node) override;
    void                                                            visit(IfNode& node) override;
    void visit(AttemptNode& node) override;
    void                                                            visit(ForNode& node) override;
    void                                                            visit(WhileNode& node) override;
    void                                                            visit(ReturnNode& node) override;
    bool checkFFI(CallNode& node);
    void                                                            visit(CallNode& node) override;
    void                                                            visit(BinaryOpNode& node) override;
    void                                                            lowerPipe(BinaryOpNode& node); // x |> f(...) -> f(x, ...)
    void                                                            visit(UnaryOpNode& node) override;
    void                                                            visit(IdentifierNode& node) override;
    void                                                            visit(NumberNode& node) override;
    void                                                            visit(FloatNumberNode& node) override;
    void                                                            visit(StringNode& node) override;
    void                                                            visit(NullNode& node) override;
    void                                                            visit(NoneNode& node) override;
    void                                                            visit(KeyValueNode& node) override;
    void                                                            visit(BreakNode& node) override;
    void                                                            visit(ContinueNode& node) override;
    void                                                            visit(AccessExpression& node) override;
    void                                                            visit(ImportNode& node) override;
    void                                                            visit(LambdaNode& node) override;
    void                                                            visit(ModuleMark& node) override;
};

#endif // SYMANTICVISITOR_H