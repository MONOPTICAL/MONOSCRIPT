#include "../../lexer/headers/Token.h"
#include "../../includes/ic.hpp"
#include "AST.h"
#include <memory>
#include <stdexcept>
#include <string_view>
#include <iostream>
#include <optional>
#include <algorithm>

// x += e парсер разворачивает в x = x + (e), поэтому работают и числа, и строки, и operator+ у структур
inline bool isCompoundAssignment(const std::string& op) {
    return op.size() == 2 && op[1] == '=' && std::string_view("+-*/%").find(op[0]) != std::string_view::npos;
}

class Parser {
public:
    // startLine: строки до него принадлежат другим файлам. Номер строки в узлах тогда общий для всех модулей, как в ErrorEngine
    // foreign: не главный файл программы, паника внутри берёт строку места вызова
    Parser(const std::vector<std::vector<Token>>& tokens, std::string module, int startLine = 0, bool foreign = false) : 
    lines(tokens), moduleName(module), foreign(foreign), lineIndex(startLine), tokenIndex(0)
    {
        if (module.ends_with(".ms")) sourcePath = module; // Главный файл парсер получает по пути
        this->currentNode = nullptr;
    };

    std::shared_ptr<ProgramNode> parse();
    bool trusted = false; // Файл из mono.*, ставит Linker
    std::string sourcePath; // Файл для сообщений об ошибках: главный файл или модуль, пустой в REPL
    std::string namespaceName; // Имя namespace, тело которого сейчас разбирается: enum внутри получает полное имя ns.Kind

private:
    std::vector<std::vector<Token>> lines; // вектор токенов
    std::string moduleName; // имя модуля
    bool foreign = false;
    FunctionContracts* activeContract = nullptr;
    bool inPostcondition = false, inSnapshot = false;
    bool isLibrary() const { return foreign; }
    int lineIndex; // индекс текущей строки токенов
    int tokenIndex; // индекс текущего токена в строке
    int currentIndent; // текущий уровень отступа

    // Парсер и все проходы по дереву рекурсивные, без пределов кривой или сгенерированный файл уронил бы компилятор.
    // nesting: скобки, блоки и типы друг в друге. height: высота дерева выражения, у a + b + c она растёт и без скобок
    static constexpr int MAX_NESTING = 256, MAX_HEIGHT = 1000;
    int nesting = 0;
    int height = 0;
    struct Nested {
        Parser& parser;
        explicit Nested(Parser& parser) : parser(parser) {
            if (++parser.nesting > MAX_NESTING) parser.throwError("Code is nested too deeply, the limit is " + std::to_string(MAX_NESTING) + " levels");
        }
        ~Nested() { --parser.nesting; }
    };
    void grow(const char* tooLong = "Expression is too long, the limit is 1000 operations in a row. Split it into several statements"); // дерево стало на узел выше
    static_assert(MAX_HEIGHT == 1000, "the number is in the messages");
    // Меняет поле на время разбора вложенной конструкции
    template <typename Value> struct Restore {
        Value& field;
        Value outer;
        Restore(Value& field, Value inner) : field(field), outer(field) { field = inner; }
        ~Restore() { field = outer; }
        Restore(const Restore&) = delete;
    };
    int blockIndent = 0;        // Отступ текущего оператора: продолжение |> не может стоять левее
    int genericDepth = 0;       // Сколько шаблонов вокруг разбираемого места
    bool inStruct = false;      // Разбираем поля и методы структуры
    BinaryOpNode* pipeStage = nullptr; // ближайшая правая часть пайпа
    std::vector<TypeMention> typeMentions; // json.Value в позиции типа по всему файлу
    std::map<std::string, std::string> typeSubstitution; // При разборе копии шаблона: T -> конкретный тип
    std::shared_ptr<std::vector<std::vector<Token>>> sharedLines; // Токены для копий шаблонов, одни на весь файл
    std::shared_ptr<ASTNode> currentNode; // указатель на текущий узел AST

    // указатель на текущий токен
    Token current(); // возвращает текущий токен
    Token advance(); // переходит к следующему токену
    Token peek(); // возвращает следующий токен без перехода к нему
    bool isLambdaHeader(); // На [: за парной ] идёт (, как в [Point](): лямбда, а не литерал массива
    bool lineStringFollows();                   // Строка кончилась, а следующая начинается с \\: литерал продолжает выражение
    std::shared_ptr<ASTNode> parseLineString(); // Подряд идущие строки \\текст, склеенные через перевод строки
    bool nextLine(); // переходит к следующей строке токенов
    bool match(TokenType type); // проверяет, совпадает ли текущий токен с заданным типом
                                // и если да, переходит к следующему токену
    bool check(TokenType type); // проверяет, является ли текущий токен заданного типа
                                // и если да, возвращает true, без перехода к следующему токену
    // парсеры
    std::shared_ptr<ASTNode> parseStatement(); // Ставит узлу место его начала: ошибка подчёркивает строку оператора
    std::shared_ptr<ASTNode> parseStatementBody();
    std::shared_ptr<ASTNode> parseExpression();
    std::shared_ptr<FunctionNode> parseFunction(const std::string& foreignLibrary = {});
    std::shared_ptr<ASTNode> parseExtern();
    std::shared_ptr<ASTNode> parseCStruct(const std::string& name);
    std::shared_ptr<BlockNode> parseBlock(int);
    std::shared_ptr<ASTNode> parseAssignment(bool);
    std::shared_ptr<ASTNode> parseIf();
    // Тело ветки if и match: один оператор после : или блок с отступом. Встаёт на следующую неразобранную строку.
    // elseFollows: можно ли продолжить строку через else, и нашёлся ли он
    std::shared_ptr<BlockNode> parseBranchBody(int indent, const std::string& kind, bool* elseFollows = nullptr);
    bool isMatchStatement(); // match это обычное имя, оператором его делает форма строки
    std::shared_ptr<ASTNode> parseMatch();
    std::shared_ptr<ASTNode> parseAttempt();
    std::shared_ptr<BlockNode> parseInlineHandler();
    std::shared_ptr<ASTNode> parseFor();
    std::shared_ptr<ASTNode> parseWhile();
    std::shared_ptr<ASTNode> parseReturn();
    std::shared_ptr<ASTNode> parseCall();
    std::shared_ptr<ASTNode> parseStruct();
    std::shared_ptr<ASTNode> parseNamespace();
    std::shared_ptr<ASTNode> parseEnum();

    std::shared_ptr<ASTNode> parseUse();

    std::shared_ptr<ASTNode> parseCast(std::shared_ptr<ASTNode> expression);

/*
все возможные случаи это
_______________________________________
Объявление функции: (есть)
[array<i32>]bubbleSort(array<i32>: arr)
[Type]functionName([Type]: variableName ...)

Объявление переменной: (есть)
i32 i = 0 или i ^= 0
Type variableName = expression или variableName ^= expression

Изменение переменной: (есть)
i = 0
variableName = expression

Условия: (есть)
if (expression) или if expression
| Body              | Body
else if             else if
| Body              | Body
else                else
| Body              | Body

Циклы: (есть)
for [iteration var name] in [variable]
| Body

Вызов функции: (есть)
functionName([expression], [expression], ...)

Возврат значения: (есть)
return [expression]

*/
    // выражения
    std::shared_ptr<ASTNode> parseBinary(int precedence = 0);
    std::shared_ptr<ASTNode> parseUnary();
    std::shared_ptr<ASTNode> parsePostfix(std::shared_ptr<ASTNode> expression);
    std::shared_ptr<ASTNode> parsePrimary(); // Ставит узлу место его первого токена, а не токена после него
    std::shared_ptr<ASTNode> parsePrimaryBody();
    std::shared_ptr<ASTNode> parseMemberExpression();
    std::shared_ptr<ASTNode> parseAccessChain(std::shared_ptr<AccessExpression> root);
    
    void parseDotNotation(std::shared_ptr<AccessExpression>);
    void parseArrayNotation(std::shared_ptr<AccessExpression>);

    // вспомогательное
    void consume(TokenType, const std::string& errMsg);
    bool isEndOfFile() const; 
    bool isEndOfLine() const; // проверяет, достигнут ли конец строки
    int getIndentLevel(const std::vector<Token>& line);
    // Комментарии и пустые строки перед else, panic и finally: встаёт на ветку, если она следующая на этом отступе
    bool branchFollows(int indent);
    Token getLastTokenInCurrentLine() const;
    int getPrecedence(const Token& token) const;
    void throwError(const std::string& errMsg);

    std::shared_ptr<TypeNode> getFullType();
};
    