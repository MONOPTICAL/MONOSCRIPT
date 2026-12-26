#include "headers/Parser.h"
#include "headers/EffectNames.h"
#include "../visitors/headers/TomlType.h"
#include "../CLI/headers/plugin.h"
#include <filesystem>
/*
Ну а тут уже парсеры для всех действий в языке
*/

std::shared_ptr<FunctionNode> Parser::parseFunction(const std::string& foreignLibrary)
{
    /*
    Function declaration:
    [array<i32>]bubbleSort(array<i32>: arr)
    [Type]functionName([Type]: variableName ...)
    */
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен
    consume(TokenType::LeftBracket, "Expected '[' before function declaration"); // Проверяем наличие левой скобки

    std::string association = "";

    std::shared_ptr<TypeNode> returnType = getFullType(); // Получаем полный тип функции
    consume(TokenType::RightBracket, "Expected ']' before function declaration"); 
    std::string functionName = current().value; // Сохраняем имя функции
    consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора
    if (functionName == "operator" && check(TokenType::Operator) && operatorMethods.count(current().value)) {
        functionName = operatorMethods.at(current().value); // operator+ это op_add
        advance();
    }

    // Такой вызов в начале тела читался бы как контракт, а дальше был бы ошибкой. У методов и чужих функций перед именем стоит точка
    if ((functionName == "requires" || functionName == "ensures") && !inStruct && namespaceName.empty() && foreignLibrary.empty()) {
        --tokenIndex;
        throwError("A function cannot be named " + functionName + ": this word starts a contract");
    }

    // Шаблон: [T]first<T>(array<T>: a)
    std::vector<std::string> typeParameters;
    if (check(TokenType::Operator) && current().value == "<")
    {
        advance();
        do
        {
            typeParameters.push_back(current().value);
            consume(TokenType::Identifier, "Expected type parameter name");
        } while (match(TokenType::Comma));

        if (!check(TokenType::Operator) || current().value != ">")
            throwError("Expected > to close type parameters");
        advance();
    }

    Restore outerStruct(inStruct, false);
    Restore outerGeneric(genericDepth, genericDepth + (typeParameters.empty() ? 0 : 1));

    // Пока разбираем сам шаблон, T это имя типа: x->T и T y = x должны разбираться
    const bool isTemplate = !typeParameters.empty() && typeSubstitution.empty();
    if (isTemplate)
        for (const auto& name : typeParameters) typeSubstitution[name] = name;

    if (check(TokenType::LeftParen)) // Если следующий токен - это левая скобка, то это функция с параметрами
    {
        advance(); // Переходим к следующему токену
        std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> parameters; // Вектор параметров функции
        using Effects = std::set<std::string>;
        std::map<std::string, Effects> bounds;
        Effects pureCallbacks, callbacks;
        auto parseEffects = [&](bool allowParameters) {
            Effects names;
            consume(TokenType::LeftParen, "Expected '(' after @effects");
            if (!check(TokenType::RightParen)) do {
                if (isEndOfLine() || !check(TokenType::Identifier))
                    throwError("Expected effect name");
                std::string name = current().value;
                advance();
                if (match(TokenType::Dot)) {
                    if (isEndOfLine()) throwError("Expected effect after '.'");
                    name += "." + current().value;
                    advance();
                }
                Effects expanded;
                if (name.ends_with(".*")) {
                    for (auto& e : effectNames)
                        if (e.starts_with(name.substr(0, name.size()-1))) expanded.insert(e);
                } else if (effectNames.contains(name)) expanded.insert(name);
                else if (allowParameters && callbacks.contains(name)) expanded.insert("$" + name);
                if (expanded.empty()) throwError("Unknown effect '" + name + "'");
                for (auto& e : expanded)
                    if (!names.insert(e).second) throwError("Duplicate effect '" + e + "'");
            } while (match(TokenType::Comma));
            consume(TokenType::RightParen, "Expected ')' after effects");
            return names;
        };
        int lambdaCounter = 0; // Счётчик лямбд

        if (!check(TokenType::RightParen)) // Если следующий токен - это не правая скобка, то это функция с параметрами
        {
            do
            {
                bool pure = check(TokenType::Label) && current().value == "@pure";
                bool bounded = check(TokenType::Label) && current().value == "@effects";
                if (pure || bounded) advance();
                Effects bound;
                if (bounded) bound = parseEffects(false);
                std::shared_ptr<TypeNode> paramType = getFullType(); // Получаем полный тип параметра функции
                consume(TokenType::Colon, "Expected ':' after parameter type"); // Проверяем наличие двоеточия после типа параметра функции
                if (!foreignLibrary.empty() && paramType->toString() == "cstr")
                    paramType = std::make_shared<SimpleTypeNode>("string");
                if (paramType->toString() == "func") // Если тип параметра не определён, выбрасываем исключение
                {
                    /*
                    func: (i8: a) -> i8
                    Params: 
                        func<i8, i8> : "@0" - последний параметр это return type а все остальные это параметры функции
                    */
                    std::string paramName;
                    if (check(TokenType::Identifier))
                    {
                        paramName = current().value; // Сохраняем имя параметра функции 
                        consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора параметра функции
                    }
                    else
                        paramName = "@" + std::to_string(lambdaCounter++);

                    consume(TokenType::LeftParen, "Expected '(' after function type"); // Проверяем наличие левой скобки после типа параметра функции
                    std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> params;
                    if (!check(TokenType::RightParen)) do // func: f() -> i32 без параметров
                    {
                        std::shared_ptr<TypeNode> paramType = getFullType(); // Получаем полный тип параметра функции
                        consume(TokenType::Colon, "Expected ':' after parameter type"); // Проверяем наличие двоеточия после типа параметра функции
                        std::string paramName = current().value; // Сохраняем имя параметра функции
                        consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора параметра функции

                        params.push_back({paramType, paramName}); // Добавляем параметр в вектор параметров функции
                    } while (match(TokenType::Comma)); // Пока следующий токен - это запятая, продолжаем добавлять параметры функции
                    consume(TokenType::RightParen, "Expected ')' after parameters in lambda/function literal");
                    consume(TokenType::Arrow, "Expected '->' after parameters in lambda/function literal"); // Проверяем наличие стрелки после параметров функции
                    auto returnType = getFullType(); // Получаем полный тип возвращаемого значения функции

                    std::shared_ptr<GenericTypeNode> genericType = std::make_shared<GenericTypeNode>("func"); // Создаём указатель на тип функции
                    genericType->line = lineIndex; genericType->column = tokenIndex; // Устанавливаем строку и колонку для узла
                    for (const auto& param : params) // Для каждого параметра функции
                    {
                        genericType->typeParameters.push_back(param.first); // Добавляем тип параметра в параметры функции
                    }
                    genericType->typeParameters.push_back(returnType); // Добавляем тип возвращаемого значения в параметры функции

                    parameters.push_back({genericType, paramName}); // Добавляем параметр в вектор параметров функции
                }
                else
                {
                    std::string paramName = current().value; // Сохраняем имя параметра функции
                    consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора параметра функции

                    parameters.push_back({paramType, paramName}); // Добавляем параметр в вектор параметров функции
                }
                const auto& [type, name] = parameters.back();
                if (type->toString().starts_with("func<")) {
                    if (pure) pureCallbacks.insert(name);
                    if (bounded || pure) bounds[name] = bound;
                    else callbacks.insert(name);
                } else if (bounded || pure) throwError("Effect bound requires a func parameter");
            } while (match(TokenType::Comma));
        }

        consume(TokenType::RightParen, "Expected ')' after function parameters"); // Проверяем наличие правой скобки после параметров функции
        
        Effects declared;
        bool annotated = false;
        std::vector<std::string> labels; // Вектор меток функции
        while (check(TokenType::Label))
        {
            std::string label = current().value;
            consume(TokenType::Label, "Expected label"); // Проверяем наличие метки функции

            if (label == "@effects") {
                if (annotated) throwError("Duplicate @effects declaration");
                annotated = true;
                declared = parseEffects(true);
            }
            if (!foreignLibrary.empty() && label != "@effects" && label != "@pure")
                throwError("Only @pure and @effects are allowed on an extern declaration");
            labels.push_back(label);
        }
        if (!foreignLibrary.empty()) {
            if (functionName == "main" || (!trusted && (functionName.starts_with("ms_") || functionName.starts_with("__ms_"))))
                throwError("Reserved runtime symbol in extern declaration");
            if (!typeParameters.empty() || !isEndOfLine()) throwError("Expected a plain C signature without a body");
            auto fn = std::make_shared<FunctionNode>(functionName, "", returnType, parameters, labels, nullptr);
            fn->effectsDeclared = annotated;
            fn->declaredEffects = std::move(declared);
            if (annotated && std::find(labels.begin(),labels.end(),"@pure") != labels.end())
                throwError("Use either @pure or @effects on an extern declaration");
            fn->library = isLibrary();
            fn->trusted = trusted;
            fn->foreignLibrary = foreignLibrary;
            fn->foreignSymbol = functionName;
            if (isPluginLibrary(foreignLibrary)) {
                if (annotated) throwError("A plugin takes no effect labels: it runs in a sandbox without access to files, network or memory of the program");
                // Память у плагина каждый раз новая, снаружи он ничего не видит: одинаковый вход всегда даёт
                // одинаковый ответ. Тут @pure не обещание автора, как у C, а свойство песочницы.
                // Но массив из аргумента плагин может поменять
                if (labels.empty() && !pluginChangesArguments(*fn)) fn->labels.push_back("@pure");
                fn->pluginPath = (std::filesystem::path(sourcePath).parent_path() / foreignLibrary).string();
            }
            fn->line = line; fn->column = token;
            return fn;
        }
        int expectedIndent = getIndentLevel(lines[lineIndex]) + 1; // Уровень отступа для блока if
        

        FunctionContracts contracts;
        std::shared_ptr<BlockNode> body = nullptr;
        
        {
            const int declIndent = getIndentLevel(lines[lineIndex]);
            const int expectedIndent = declIndent + 1;

            nextLine();

            if (isEndOfFile())
                throwError("Expected indentation after function declaration");

            if (getIndentLevel(lines[lineIndex]) == expectedIndent)
            {
                while (!isEndOfFile() && getIndentLevel(lines[lineIndex]) == expectedIndent) {
                    tokenIndex = expectedIndent;
                    if (!check(TokenType::Identifier) || (current().value != "requires" && current().value != "ensures"))
                        break;
                    inPostcondition = advance().value == "ensures";
                    if (!inPostcondition && !contracts.post.empty())
                        throwError("requires must precede ensures");
                    if (isEndOfLine()) throwError("Expected a contract expression");
                    activeContract = &contracts;
                    auto condition = parseExpression();
                    activeContract = nullptr;
                    if (!condition || !isEndOfLine()) throwError("Expected a contract expression");
                    (inPostcondition ? contracts.post : contracts.pre).push_back(condition);
                    nextLine();
                }
                body = parseBlock(expectedIndent);
                if (body->statements.empty() && (!contracts.pre.empty() || !contracts.post.empty()))
                    throwError("Expected a function body after contracts");
                lineIndex--; 
            }
            else
            {
                throwError("Expected indentation after function declaration");
            }
        }

        auto func = std::make_shared<FunctionNode>(functionName, association, returnType, parameters, labels, body); // Создаём узел функции
        func->line = line; func->column = token; // Устанавливаем строку и колонку для узла
        func->effectsDeclared = annotated;
        func->declaredEffects = std::move(declared);
        func->callbackBounds = std::move(bounds);
        func->pureCallbacks = std::move(pureCallbacks);
        func->contracts = std::move(contracts);
        func->library = isLibrary();
        func->trusted = trusted;

        // При разборе копии подстановка уже сделана, это обычная функция
        if (isTemplate)
        {
            typeSubstitution.clear();
            if (!sharedLines) sharedLines = std::make_shared<std::vector<std::vector<Token>>>(lines);
            func->typeParameters = typeParameters;

            auto source = sharedLines;
            const std::string module = moduleName;
            const bool isForeign = foreign;
            const std::string path = sourcePath;
            func->instantiate = [source, module, isForeign, path, line, token, trusted = trusted](const std::map<std::string, std::string>& types) {
                Parser copy(*source, module, line, isForeign);
                copy.sourcePath = path;
                copy.trusted = trusted;
                copy.typeSubstitution = types;
                copy.lineIndex = line;
                copy.tokenIndex = token;
                return copy.parseFunction();
            };
        }
        return func; // Возвращаем узел функции
    }
    else
    {
        throwError("Expected '(' after function name");
    }

    return nullptr; // Если ничего не найдено, возвращаем nullptr
}

// Литерал получает тип сразу вместе со значением: 300->u8 это 44
static bool castLiteral(NumberNode& number, const std::string& type)
{
    if (type == "char" && !number.isCharLiteral) { number.value &= 255; return true; }
    if (number.isCharLiteral || !isIntegerTypeName(type)) return false;
    if (type == "i1") { number.value = number.value != 0; return true; }
    number.isBoolLiteral = false; // true->i32 это число 1
    const int width = integerWidth(type);
    if (width == 64) return !(type == "u64" && number.value < 0); // Такое число u64 в NumberNode не помещается
    const uint64_t low = static_cast<uint64_t>(number.value) & ((uint64_t{1} << width) - 1);
    const bool negative = !isUnsignedTypeName(type) && (low >> (width - 1));
    number.value = static_cast<int64_t>(negative ? low - (uint64_t{1} << width) : low);
    return true;
}

// x->T для чисел и char. У литерала каст остаётся на нём самом: литералы нужны и там, где выражений нет
static std::shared_ptr<ASTNode> castTo(const std::shared_ptr<ASTNode>& expression, const std::shared_ptr<TypeNode>& type)
{
    const std::string name = type->toString();
    auto number = std::dynamic_pointer_cast<NumberNode>(expression);
    const bool fraction = name == "float" || name == "f64";
    const bool sameKind = number ? !fraction : fraction && std::dynamic_pointer_cast<FloatNumberNode>(expression);
    const bool numeric = isIntegerTypeName(name) || fraction || name == "char";
    if ((number && castLiteral(*number, name)) || !numeric || (sameKind && !expression->implicitCastTo)) {
        expression->implicitCastTo = type;
        return expression;
    }
    auto cast = std::make_shared<UnaryOpNode>("cast", expression);
    cast->castType = type;
    cast->line = expression->line; cast->column = expression->column;
    return cast;
}

static void castsTo(const std::string& type) { enumCasts().insert(type.substr(type.rfind('.') + 1)); }

std::shared_ptr<ASTNode> Parser::parseCast(std::shared_ptr<ASTNode> expression)
{
    consume(TokenType::Arrow, "Expected '->' after expression"); // Проверяем наличие стрелки после выражения

    // x->T в копии шаблона
    if (check(TokenType::Identifier) && typeSubstitution.count(current().value))
    {
        const std::string name = typeSubstitution.at(current().value);
        castsTo(name);
        advance();
        return castTo(expression, parseTomlType(name));
    }
    // n->json.Kind: enum из namespace. Модуль может быть ещё не разобран, поэтому имя не сверяем, это сделает семантика
    if (check(TokenType::Identifier) && peek().type == TokenType::Dot && tokenIndex + 2 < lines[lineIndex].size()
        && lines[lineIndex][tokenIndex + 2].type == TokenType::Identifier)
    {
        const std::string typeName = current().value + "." + lines[lineIndex][tokenIndex + 2].value;
        castsTo(typeName);
        typeMentions.push_back({current().value, lineIndex, tokenIndex});
        expression->implicitCastTo = std::make_shared<SimpleTypeNode>(typeName);
        expression->implicitCastTo->line = lineIndex; expression->implicitCastTo->column = tokenIndex;
        advance(); advance(); advance();
        return expression;
    }
    // n->Kind внутри [namespace]json это n->json.Kind
    if (check(TokenType::Identifier) && !namespaceName.empty() && enumTypeNames().count(namespaceName + "." + current().value))
    {
        castsTo(current().value);
        expression->implicitCastTo = std::make_shared<SimpleTypeNode>(namespaceName + "." + current().value);
        expression->implicitCastTo->line = lineIndex; expression->implicitCastTo->column = tokenIndex;
        advance();
        return expression;
    }
    // n->Color: каст в enum, объявленный выше
    if (check(TokenType::Identifier) && enumTypeNames().count(current().value))
    {
        castsTo(current().value);
        expression->implicitCastTo = std::make_shared<SimpleTypeNode>(current().value);
        expression->implicitCastTo->line = lineIndex; expression->implicitCastTo->column = tokenIndex;
        advance();
        return expression;
    }
    if(check(TokenType::Type))
    {
        std::string typeName = current().value; // Сохраняем имя типа
        if(typeName != "ptr" && typeName != "array" && typeName != "func" && typeName != "string" && typeName != "struct" && typeName != "map" && typeName != "void")
        {
            advance(); // Переходим к следующему токену
        }
        else
        {
            throwError("Expected primitive type after '->'");
        }
        auto type = std::make_shared<SimpleTypeNode>(typeName);
        type->line = lineIndex; type->column = tokenIndex; // Устанавливаем строку и колонку для узла
        return castTo(expression, type);
    }
    else
    {
        throwError("Expected primitive type after '->'");
    }
    return nullptr; // Если ничего не найдено, возвращаем nullptr
}

std::shared_ptr<BlockNode> Parser::parseBranchBody(int indent, const std::string& kind, bool* elseFollows)
{
    if (match(TokenType::Colon)) {
        if (isEndOfLine()) throwError("Expected a statement after ':'");
        if (check(TokenType::LeftBracket) || (check(TokenType::Keyword) &&
            current().value != "return" && current().value != "break" &&
            current().value != "continue" && current().value != "unset" && current().value != "const" && current().value != "final" &&
            !(current().value == "panic" && peek().type == TokenType::LeftParen)))
            throwError("Inline " + kind + " requires a single simple statement");
        auto body = std::make_shared<BlockNode>();
        body->line = lineIndex; body->column = tokenIndex;
        const int bodyLine = lineIndex;
        body->statements.push_back(parseStatement());
        if (elseFollows && lineIndex == bodyLine && !isEndOfLine() && check(TokenType::Keyword) && current().value == "else") {
            *elseFollows = true; // else разберёт вызывающий, строка ещё не закончена
            return body;
        }
        if (lineIndex != bodyLine || !isEndOfLine())
            throwError("Inline " + kind + " requires a single simple statement");
        nextLine();
        return body;
    }
    if (!isEndOfLine()) throwError(kind == "if/else" ? "Expected ':' or end of line after condition" : "Expected ':' or end of line after the pattern");
    nextLine();
    if (isEndOfFile() || getIndentLevel(lines[lineIndex]) != indent + 1)
        throwError("Expected indentation after " + kind);
    return parseBlock(indent + 1);
}

bool Parser::isMatchStatement()
{
    if (!check(TokenType::Identifier) || current().value != "match") return false;
    const auto& row = lines[lineIndex];
    if (tokenIndex + 1 >= static_cast<int>(row.size())) return false;
    // match = 1, match ^= f(): присваивание. match x = f(): переменная типа match
    int depth = 0;
    for (const auto& token : row) {
        if (token.type == TokenType::LeftParen || token.type == TokenType::LeftBracket || token.type == TokenType::LeftBrace) ++depth;
        if (token.type == TokenType::RightParen || token.type == TokenType::RightBracket || token.type == TokenType::RightBrace) --depth;
        if (token.type == TokenType::Operator && (token.value == "=" || token.value == "^=" || isCompoundAssignment(token.value))) return false;
    }
    if (depth != 0) return false; // match([i32](i32: x) и тело лямбды на следующей строке
    if (lineIndex + 1 < static_cast<int>(lines.size())) {
        const auto& next = lines[lineIndex + 1];
        const size_t indent = getIndentLevel(next);
        if (static_cast<int>(indent) > getIndentLevel(row))
            return indent >= next.size() || (next[indent].type != TokenType::PipeArrow && next[indent].type != TokenType::LineString);
    }
    // Веток нет. match f(x) ничем другим быть не может, пусть ошибка скажет про ветки
    return peek().type == TokenType::Identifier && tokenIndex + 2 < static_cast<int>(row.size());
}

std::shared_ptr<ASTNode> Parser::parseMatch()
{
    /*
    match status                    match parse.int32(text)
    |   Status.Running: ...         |   ok(value): ...
    |   else: ...                   |   err(error): ...
    Получается if status == Status.Running ... else ..., а для result: if r.ok, value ^= r.value ... else error ^= r
    */
    const int line = lineIndex, column = tokenIndex;
    const int indent = getIndentLevel(lines[lineIndex]);
    auto at = [](auto node, int line, int column) { node->line = line; node->column = column; return node; };
    advance(); // match

    auto info = std::make_shared<MatchInfo>();
    auto block = at(std::make_shared<BlockNode>(), line, column);
    block->match = info;

    // Значение вычисляется один раз. Переменной временная копия не нужна: все сравнения идут до тела ветки
    const int subjectColumn = tokenIndex;
    auto subject = parseExpression();
    if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");
    // Пробел, чтобы не совпасть с именем из программы
    std::string name = "match " + std::to_string(line) + " " + std::to_string(column);
    if (auto variable = std::dynamic_pointer_cast<IdentifierNode>(subject); variable && !variable->implicitCastTo) name = variable->name;
    else {
        auto value = at(std::make_shared<VariableAssignNode>(name, false, std::make_shared<SimpleTypeNode>("auto"), subject), line, column);
        value->fromMatch = true;
        block->statements.push_back(value);
    }
    auto read = [&] { return at(std::make_shared<IdentifierNode>(name), line, subjectColumn); };
    auto field = [&](const std::string& member) {
        auto root = at(std::make_shared<AccessExpression>(member, read()), line, subjectColumn);
        root->baseName = name; root->notation = ".";
        auto next = at(std::make_shared<AccessExpression>("", at(std::make_shared<IdentifierNode>(member), line, subjectColumn)), line, subjectColumn);
        next->baseName = member;
        root->nextAccess = next;
        return root;
    };
    info->subject = read();

    nextLine();
    if (isEndOfFile() || getIndentLevel(lines[lineIndex]) != indent + 1) throwError("Expected indented match branches");

    std::vector<std::shared_ptr<IfNode>> branches;
    std::shared_ptr<BlockNode> elseBody;
    while (!isEndOfFile() && getIndentLevel(lines[lineIndex]) > indent) {
        if (getIndentLevel(lines[lineIndex]) != indent + 1) throwError("Unexpected indentation");
        tokenIndex = indent + 1;
        if (isEndOfLine()) { nextLine(); continue; }
        const int armLine = lineIndex, armColumn = tokenIndex;
        if (elseBody) throwError("else must be the last branch of a match");
        if (current().value == "else") {
            if (branches.empty()) throwError("match needs at least one branch before else");
            advance();
            elseBody = parseBranchBody(indent + 1, "match branch");
            info->hasElse = true;
            continue;
        }

        grow("Too many match branches, the limit is 1000"); // каждая ветка это if внутри else
        MatchInfo::Arm arm;
        std::shared_ptr<ASTNode> condition;
        std::vector<std::shared_ptr<ASTNode>> bindings;
        const bool onResult = (current().value == "ok" || current().value == "err") && peek().type == TokenType::LeftParen;
        if (!branches.empty() && onResult != info->onResult)
            throwError("One match cannot mix ok/err with enum members");
        info->onResult = onResult;
        if (onResult) {
            arm.member = current().value;
            for (const auto& other : info->arms)
                if (other.member == arm.member) throwError("Duplicate " + arm.member + " branch in match");
            advance(); advance();
            const int nameColumn = tokenIndex;
            if (!check(TokenType::RightParen)) {
                arm.binding = current().value;
                consume(TokenType::Identifier, "Expected a name in " + arm.member + "(name)");
            }
            consume(TokenType::RightParen, "Expected ')' after the name in " + arm.member + "(name)");
            condition = field("ok");
            if (arm.member == "err") condition = at(std::make_shared<UnaryOpNode>("!", condition), armLine, armColumn);
            if (!arm.binding.empty() && arm.binding != "_") {
                const bool error = arm.member == "err";
                std::shared_ptr<ASTNode> source = read();
                if (!error) source = field("value");
                auto binding = at(std::make_shared<VariableAssignNode>(arm.binding, error, std::make_shared<SimpleTypeNode>("auto"), source), armLine, nameColumn);
                binding->fromMatch = true;
                binding->bindsError = error;
                bindings.push_back(binding);
            }
        } else {
            // Только путь Color.Red: вызов или число здесь были бы сравнением, а не вариантом
            int last = tokenIndex;
            const auto& row = lines[lineIndex];
            auto is = [&](int i, TokenType type) { return i < static_cast<int>(row.size()) && row[i].type == type; };
            while (is(last, TokenType::Identifier) && is(last + 1, TokenType::Dot)) last += 2;
            if (last == tokenIndex || !is(last, TokenType::Identifier) || (last + 1 < static_cast<int>(row.size()) && !is(last + 1, TokenType::Colon)))
                throwError("Expected a match branch: an enum member like Color.Red, ok(name), err(name) or else");
            arm.member = row[last].value;
            auto pattern = parseMemberExpression();
            condition = at(std::make_shared<BinaryOpNode>(read(), "==", pattern), armLine, armColumn);
        }
        arm.place = at(std::make_shared<IdentifierNode>(arm.member), armLine, armColumn);
        info->arms.push_back(arm);
        auto body = parseBranchBody(indent + 1, "match branch");
        body->statements.insert(body->statements.begin(), bindings.begin(), bindings.end());
        branches.push_back(at(std::make_shared<IfNode>(condition, body), armLine, armColumn));
    }
    --lineIndex; // как у if: следующую строку разбирает вызывающий
    tokenIndex = static_cast<int>(lines[lineIndex].size());
    if (branches.empty()) throwError("match has no branches");

    std::shared_ptr<ASTNode> rest = elseBody;
    if (info->onResult && branches.size() == 2) {
        if (elseBody) throwError("else never runs: ok and err already cover a result");
        rest = branches.back()->thenBlock;
        branches.pop_back();
    } else if (!info->onResult && !elseBody) {
        // 7->Color компилятор пропускает, поэтому и у полного match может не найтись ветки
        auto text = std::make_shared<StringNode>("match: the value is not a member of its enum");
        auto fail = at(std::make_shared<CallNode>("panic", std::vector<std::shared_ptr<ASTNode>>{at(text, line, column)}), line, column);
        auto missing = at(std::make_shared<BlockNode>(), line, column);
        missing->statements.push_back(fail);
        missing->unreachable = info;
        rest = missing;
    }
    for (auto branch = branches.rbegin(); branch != branches.rend(); ++branch) {
        (*branch)->elseBlock = rest;
        rest = *branch;
    }
    block->statements.push_back(rest);
    return block;
}

std::shared_ptr<ASTNode> Parser::parseIf()
{
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен

    const int indent = getIndentLevel(lines[lineIndex]);
    consume(TokenType::Keyword, "Expected 'if' keyword");
    auto condition = parseExpression();
    bool elseOnSameLine = false; // if a: x else: y
    auto branchBody = [&] { return parseBranchBody(indent, "if/else", &elseOnSameLine); };
    auto thenBlock = branchBody();
    std::shared_ptr<ASTNode> elseBlock;
    if (elseOnSameLine) {
        advance(); // else
        if (check(TokenType::Keyword) && current().value == "if") {
            grow("Too many else if branches in a row, the limit is 1000");
            elseBlock = parseIf();
            lineIndex++;
        } else {
            elseOnSameLine = false;
            elseBlock = branchBody();
            if (elseOnSameLine) throwError("Unexpected 'else' after else branch");
        }
    }
    else if (!isEndOfFile() && getIndentLevel(lines[lineIndex]) == indent) {
        tokenIndex = indent;
        if (current().value == "else") {
            advance();
            if (current().value == "if") {
                grow("Too many else if branches in a row, the limit is 1000"); // else if это if внутри else: длинная цепочка растит дерево, как длинная сумма
                elseBlock = parseIf();
                lineIndex++;
            } else {
                elseBlock = branchBody();
            }
        }
    }
    lineIndex--; // The surrounding block advances to the next unconsumed line.
    tokenIndex = lines[lineIndex].size();

    auto ifNode = std::make_shared<IfNode>(condition, thenBlock, elseBlock);
    ifNode->line = line; ifNode->column = token; // Устанавливаем строку и колонку для узла
    
    return ifNode; // Возвращаем узел if
}

std::shared_ptr<ASTNode> Parser::parseFor()
{
    /*
    For statement:
    for [iteration variable] in [variable]
    for i in arr
    */
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен

    consume(TokenType::Keyword, "Expected 'for' keyword"); // Проверяем наличие ключевого слова for

    std::string iterationVariable = current().value; // Сохраняем имя переменной итерации
    consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора

    if (!check(TokenType::Keyword) || current().value != "in")
    {
        throwError("Expected 'in' in for: for x in items");
    }
    consume(TokenType::Keyword, "Expected 'in' keyword"); // Проверяем наличие ключевого слова in
    
    int currentLine = lineIndex; // Сохраняем текущую линию
    auto iterable = parseExpression(); // Парсим переменную для итерации
    if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");
    if (currentLine < lineIndex) // Если мы не перешли на следующую линию, то это не for
        lineIndex--;

    int expectedIndent = getIndentLevel(lines[lineIndex]) + 1; // Уровень отступа для блока for
    nextLine(); // Переходим к следующему токену 

    auto body = parseBlock(expectedIndent); // Парсим тело цикла for

    lineIndex--; // Без этого он скипает 2 линии а не одну

    auto forNode = std::make_shared<ForNode>(iterationVariable, iterable, body); // Создаём узел цикла for
    forNode->line = line; forNode->column = token; // Устанавливаем строку и колонку для узла
    
    return forNode; // Возвращаем узел цикла for
}

std::shared_ptr<ASTNode> Parser::parseWhile()
{
    /*
    While statement: 
    while (expression)
    |   {body}
    */
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен

    consume(TokenType::Keyword, "Expected 'while' keyword"); // Проверяем наличие ключевого слова while
    auto condition = parseExpression();
    if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");

    int expectedIndent = getIndentLevel(lines[lineIndex]) + 1;
    nextLine();

    auto body = parseBlock(expectedIndent);

    lineIndex--; // Без этого он скипает 2 линии а не одну


    auto whileNode = std::make_shared<WhileNode>(condition, body);
    whileNode->line = line; whileNode->column = token; // Устанавливаем строку и колонку для узла
    return whileNode; // Возвращаем узел цикла while
}

std::shared_ptr<BlockNode> Parser::parseBlock(int expectedIndent)
{
    /*
    Как выглядят блоки в коде:
    |
    |   *code*
    |
    */
    auto block = std::make_shared<BlockNode>();
    block->line = lineIndex; block->column = tokenIndex; // Устанавливаем строку и колонку для узла
    Restore outerIndent(blockIndent, expectedIndent);
    while (!isEndOfFile()) {
        int actualIndent = getIndentLevel(lines[lineIndex]);

        if (actualIndent < expectedIndent) break;
        
        if (actualIndent > expectedIndent) {
            tokenIndex = actualIndent;
            if (tokenIndex < static_cast<int>(lines[lineIndex].size()) && lines[lineIndex][tokenIndex].type == TokenType::LineString)
                throwError("A multi-line string continues only on the very next line: an empty line or a comment ends it");
            throwError("Unexpected indentation");
        }

        // пропустить Pipe токены
        tokenIndex = actualIndent;

        int currentLine = lineIndex;
        auto stmt = parseStatement();  // не должен заниматься отступами
        if (stmt) block->statements.push_back(stmt);
        // После оператора с блоком tokenIndex равен 0. Иначе выражение ушло на следующую строку и не доразобрано
        if (!isEndOfLine() && (currentLine == lineIndex || tokenIndex != 0)) throwError("Unexpected '" + current().value + "' after the end of the statement");
        nextLine();
    }

   return block;
}

/*
if totalScore > 10 and !(totalScore == 15)
|   echo("Above threshold")
else if totalScore == 15
|   echo("Exact match")
else
|   echo("Below threshold")
*/

std::shared_ptr<ASTNode> Parser::parseReturn()
{
    /*
    Return statement:
    return [expression]
    return 0
    */
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен

    consume(TokenType::Keyword, "Expected 'return' keyword"); // Проверяем наличие ключевого слова return
    std::shared_ptr<ASTNode> expression;
    if(current().column != -1 && !check(TokenType::Semicolon))
        expression = parseExpression(); 
    else
        expression = std::make_shared<NullNode>();

    auto returnNode = std::make_shared<ReturnNode>(expression); // Создаём узел возврата
    returnNode->line = line; returnNode->column = token; // Устанавливаем строку и колонку для узла
    return returnNode; // Возвращаем узел возврата
}

std::shared_ptr<ASTNode> Parser::parseExpression()
{
    return parseBinary();
}

std::shared_ptr<ASTNode> Parser::parseAssignment(bool isConst)
{
    /*
    Variable declaration or assignment:
    i32 i = 0 -- статическая переменная
    i ^= 0 -- динамическая переменная

    const i32 i = 0 -- константа с статической инициализацией
    final i ^= 0  -- константа с динамической инициализацией
    */                           
    std::shared_ptr<TypeNode> type;                                           // Переменная для хранения типа
    std::string variableName;                                   // Переменная для хранения имени переменной
    bool finalFlag = false;                                     // Флаг для проверки наличия ключевого слова final

    if(isConst)
    {                                     
        std::string keyWord = current().value;                  // Сохраняем текущее значение токена
        if (keyWord != "const" && keyWord != "final")           // Проверяем наличие ключевого слова const или final
        {
            throwError("Expected 'const' or 'final'");
        }
        keyWord != "const" ? finalFlag = true : finalFlag = false; // Если токен - это const, то finalFlag = false, иначе finalFlag = true
        advance();                                                 // Переходим к следующему токену
    }

    if(current().type == TokenType::Type && (current().value != "ptr" && current().value != "array" && current().value != "map" && current().value != "func"))                       // Проверяем наличие типа
    {
        type = std::make_shared<SimpleTypeNode>(current().value); // Сохраняем тип переменной   
        type->line = lineIndex; type->column = tokenIndex; // Устанавливаем строку и колонку для узла
        
        consume(TokenType::Type, "Expected type");              // Проверяем наличие типа
        variableName = current().value;                         // Сохраняем имя переменной
        consume(TokenType::Identifier, "Expected identifier");  // Проверяем наличие идентификатора
        if(!check(TokenType::Operator) || current().value != "=") // Проверяем наличие оператора присваивания
        {   
            std::shared_ptr<NoneNode> none = std::make_shared<NoneNode>();
            none->line = lineIndex; none->column = tokenIndex; // Устанавливаем строку и колонку для узла

            auto varAssign = std::make_shared<VariableAssignNode>(variableName, isConst, type, none);
            varAssign->line = lineIndex; varAssign->column = tokenIndex; // Устанавливаем строку и колонку для узла
            varAssign->isDeferred = finalFlag;
            return varAssign;
        }
    }
    else if(current().type == TokenType::Identifier && peek().value == "^=") // Проверяем наличие идентификатора
    {
        type = std::make_shared<SimpleTypeNode>("auto"); // Сохраняем тип переменной
        type->line = lineIndex; type->column = tokenIndex; // Устанавливаем строку и колонку для узла

        variableName = current().value;                         // Сохраняем имя переменной
        consume(TokenType::Identifier, "Expected identifier");  // Проверяем наличие идентификатора
        if(!check(TokenType::Operator) || current().value != "^=") // Проверяем наличие оператора присваивания
        {
            throwError("Expected '^=' operator after static variable declaration");
        }
    }
    else if(current().type == TokenType::Identifier && isCompoundAssignment(peek().value))
    {
        variableName = current().value;
        auto target = std::make_shared<IdentifierNode>(variableName);
        target->line = lineIndex; target->column = tokenIndex;
        advance();
        const std::string op = current().value.substr(0, 1);
        advance();
        auto value = std::make_shared<BinaryOpNode>(target, op, parseExpression());
        value->line = target->line; value->column = target->column;
        auto varReassign = std::make_shared<VariableReassignNode>(variableName, value);
        varReassign->line = target->line; varReassign->column = target->column;
        return varReassign;
    }
    else if(current().type == TokenType::Identifier && peek().value == "=")
    {
        // ну тут тогда простой assignment
        variableName = current().value;                         // Сохраняем имя переменной
        consume(TokenType::Identifier, "Expected identifier");  // Проверяем наличие идентификатора
        consume(TokenType::Operator, "Expected = operator");
        auto expression = parseExpression();
        auto varReassign = std::make_shared<VariableReassignNode>(variableName, expression);
        varReassign->line = lineIndex; varReassign->column = tokenIndex; // Устанавливаем строку и колонку для узла
        return varReassign; // Возвращаем узел присваивания переменной
    }
    else
    {   // Тут обрабатываются случаи с динамической инициализацией переменной и с кастомным типом(например, array<i32>)
        // Все случаи:
        /*
        array<i32> i = 0
        map<string,i32> i = 0
        customType i = 0
        customeType<i32> i = 0
        Обрабатываются они вместе потому что в Lexer они обрабатываются как 
        {Type, "array"} {Operator, "<"} {Type, "i32"} {Operator, ">"} {Identifier, "i"}
        {Identifier, "customType"} {Operator, "<"} {Type, "i32"} {Operator, ">"} {Identifier, "i"}
        {Identifier, "customType"} {Identifier, "i"}
        И если посмотреть так образно то у них одинаковое окончание с Identifier и одинаковый оператор присваивания
        */
        type = getFullType(); // Получаем полный тип переменной               
        variableName = current().value;

        consume(TokenType::Identifier, "Expected identifier");  // Проверяем наличие идентификатора
        if(!check(TokenType::Operator) || current().value != "=") // Проверяем наличие оператора присваивания
        {
            std::shared_ptr<NoneNode> none = std::make_shared<NoneNode>();
            none->line = lineIndex; none->column = tokenIndex; // Устанавливаем строку и колонку для узла

            auto varAssign = std::make_shared<VariableAssignNode>(variableName, isConst, type, none);
            varAssign->line = lineIndex; varAssign->column = tokenIndex; // Устанавливаем строку и колонку для узла
            varAssign->isDeferred = finalFlag;
            return varAssign; // Возвращаем узел присваивания переменной
        }
    }
    // Здесь мы уже у оператора присваивания, который идёт после имени переменной
    advance(); // Переходим к следующему токену
    //std::cout << "[parseAssignment] Current token: " << current().value << std::endl; // Выводим текущий токен в консоль
    std::shared_ptr<ASTNode> expression = parseExpression(); // Разбираем выражение справа от оператора присваивания
    
    if (!expression) // Если выражение не разобрано, выбрасываем исключение
    {
        throwError("Expected expression after assignment operator");
    }

    auto varAssign = std::make_shared<VariableAssignNode>(variableName, isConst, type ,expression); // Создаём узел присваивания переменной
    varAssign->line = lineIndex; varAssign->column = tokenIndex; // Устанавливаем строку и колонку для узла
    return varAssign; // Возвращаем узел присваивания переменной
}

std::shared_ptr<ASTNode> Parser::parseNamespace()
{
    /*
    Namespace definition:
    [namespace] MyNamespace
    | // body
    */
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен
    consume(TokenType::LeftBracket, "Expected '[' before namespace declaration"); // Проверяем наличие левой скобки
    consume(TokenType::Keyword, "Expected 'namespace' keyword"); // Проверяем наличие ключевого слова namespace
    consume(TokenType::RightBracket, "Expected ']' before namespace declaration"); // Проверяем наличие правой скобки

    std::string name = current().value; // Сохраняем имя пространства имён
    consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора
    if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");

    std::shared_ptr<NamespaceNode> namespaceNode = std::make_shared<NamespaceNode>();
    namespaceNode->line = line; namespaceNode->column = token;
    namespaceNode->name = name;

    const int declIndent = getIndentLevel(lines[lineIndex]);
    const int expectedIndent = declIndent + 1;

    nextLine();

    if (isEndOfFile())
        throwError("Expected indentation after function declaration");

    if (getIndentLevel(lines[lineIndex]) == expectedIndent)
    {
        const std::string outerNamespace = namespaceName;
        namespaceName = name;
        namespaceNode->body = parseBlock(expectedIndent);
        namespaceName = outerNamespace;
        lineIndex--; 
    }
    else
    {
        throwError("Expected indentation after function declaration");
    }
    
    return namespaceNode;
}

std::shared_ptr<ASTNode> Parser::parseEnum()
{
    /*
    [enum]Color
    |   Red
    |   Green = 5     // значение по умолчанию: предыдущее + 1, первое 0
    Это namespace Color с константами типа Color: Color.Red
    */
    int line = lineIndex; int token = tokenIndex;
    consume(TokenType::LeftBracket, "Expected '[' before enum declaration");
    advance(); // enum
    consume(TokenType::RightBracket, "Expected ']' after enum");
    std::string name = current().value;
    consume(TokenType::Identifier, "Expected enum name");
    if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");
    // Внутри [namespace]json это json.Kind: тип, значения json.Kind.Null; короткое Kind внутри json переписывает семантика
    if (!namespaceName.empty()) name = namespaceName + "." + name;
    enumTypeNames().insert(name);

    auto body = std::make_shared<BlockNode>();
    const int expectedIndent = getIndentLevel(lines[lineIndex]) + 1;
    int64_t next = 0;
    std::set<std::string> members;
    nextLine();
    while (!isEndOfFile() && getIndentLevel(lines[lineIndex]) >= expectedIndent) {
        if (getIndentLevel(lines[lineIndex]) > expectedIndent) throwError("Unexpected indentation");
        tokenIndex = expectedIndent;
        if (isEndOfLine()) { nextLine(); continue; }

        int memberLine = lineIndex, memberToken = tokenIndex;
        std::string member = current().value;
        consume(TokenType::Identifier, "Expected enum member name");
        if (!members.insert(member).second) throwError("Enum " + name + " already has a member named " + member);
        if (check(TokenType::Operator) && current().value == "=") {
            advance();
            const bool negative = check(TokenType::Operator) && current().value == "-";
            if (negative) advance();
            const std::string digits = current().value;
            if (!check(TokenType::Number)) throwError("Expected a number for enum member value");
            if (digits.find('.') != std::string::npos) throwError("Enum member value must be a whole number, not " + digits);
            // 18 цифр заведомо влезают в i64, диапазон i32 проверяем ниже
            next = digits.size() > 18 ? INT64_MAX : std::stoll(digits) * (negative ? -1 : 1);
            if (next < INT32_MIN || next > INT32_MAX) throwError("Enum member value does not fit i32: " + std::string(negative ? "-" : "") + digits);
            advance();
        }
        else if (next > INT32_MAX) {
            tokenIndex = memberToken;
            throwError("The next value after 2147483647 does not fit i32: give " + member + " its own value");
        }
        if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");

        auto value = std::make_shared<NumberNode>(next++, std::make_shared<SimpleTypeNode>("i32"));
        value->line = memberLine; value->column = memberToken;
        auto constant = std::make_shared<VariableAssignNode>(member, true, std::make_shared<SimpleTypeNode>(name), value);
        constant->line = memberLine; constant->column = memberToken;
        body->statements.push_back(constant);
        nextLine();
    }
    lineIndex--; // как у namespace: следующую строку разбирает вызывающий
    if (body->statements.empty()) throwError("Enum " + name + " has no members");

    auto enumNode = std::make_shared<NamespaceNode>(name, body);
    enumNode->isEnum = true;
    enumNode->line = line; enumNode->column = token;
    return enumNode;
}

std::shared_ptr<ASTNode> Parser::parseCall()
{
    /*
    Function call:
    [functionName]([expression], [expression], ...)
    bubbleSort(arr, 0, 10)
    */
    std::shared_ptr<CallNode> callNode = std::make_shared<CallNode>();
    callNode->line = lineIndex; callNode->column = tokenIndex; // Устанавливаем строку и колонку для узла
    callNode->callee = current().value;
    consume(TokenType::Identifier, "Expected function name"); // Проверяем наличие идентификатора функции
    consume(TokenType::LeftParen, "Expected '(' after function name");
    
    std::vector<std::shared_ptr<ASTNode>> arguments; // Вектор аргументов функции

    if (!check(TokenType::RightParen)) // Если после ( там нету сразу ) значит есть аргументы ёпта
    {
        do
        {
            arguments.push_back(parseExpression()); // Если аргумент разобран, добавляем его в вектор
        } while (match(TokenType::Comma));
    }

    consume(TokenType::RightParen, "Expected ')' after function arguments"); // Проверяем наличие правой скобки
    callNode->arguments = arguments;

    return callNode; // Создаём узел идентификатора
}

std::shared_ptr<ASTNode> Parser::parseStruct()
{
    /*
|   // Struct definition
|   [struct] User
|   | string name = "name"
|   | i32 age = 42
|   | bool isActive = true
    */
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен
    consume(TokenType::LeftBracket, "Expected '[' before struct declaration"); // Проверяем наличие левой скобки
    consume(TokenType::Type, "Expected 'struct' keyword"); // Проверяем наличие ключевого слова struct
    consume(TokenType::RightBracket, "Expected ']' before struct declaration"); // Проверяем наличие левой скобки

    std::string name = current().value; // Сохраняем имя структуры
    consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора структуры

    if (current().value == "@repr") return parseCStruct(name);
    // Шаблон: [struct]Stack<T>
    std::vector<std::string> typeParameters;
    if (check(TokenType::Operator) && current().value == "<") {
        advance();
        do {
            typeParameters.push_back(current().value);
            consume(TokenType::Identifier, "Expected type parameter name");
        } while (match(TokenType::Comma));
        if (!check(TokenType::Operator) || current().value != ">")
            throwError("Expected > to close type parameters");
        advance();
    }
    if (!isEndOfLine()) throwError("Unexpected '" + current().value + "' after the end of the statement");

    if (!typeParameters.empty() && genericDepth > 0) {
        tokenIndex = token;
        throwError("A generic struct cannot be declared inside a generic function or struct");
    }
    Restore outerStruct(inStruct, true);
    Restore outerGeneric(genericDepth, genericDepth + (typeParameters.empty() ? 0 : 1));

    // Пока разбираем шаблон, T это имя типа. В копии подстановка уже задана, и имя копии Stack<i32>
    const bool isTemplate = !typeParameters.empty() && typeSubstitution.empty();
    if (isTemplate)
        for (const auto& parameter : typeParameters) typeSubstitution[parameter] = parameter;
    else if (!typeParameters.empty()) {
        std::string arguments;
        for (const auto& parameter : typeParameters)
            arguments += (arguments.empty() ? "" : ",") + typeSubstitution.at(parameter);
        name += "<" + arguments + ">";
    }

    int expectedIndent = getIndentLevel(lines[lineIndex]) + 1; // Уровень отступа для блока структуры
    nextLine(); // Переходим к следующему токену
    auto body = parseBlock(expectedIndent); // Парсим тело структуры
    
    lineIndex--; // Без этого он скипает 2 линии а не одну    
    
    // Метод это обычная функция, у которой первым параметром идёт сам объект
    if (auto block = std::dynamic_pointer_cast<BlockNode>(body)) {
        for (const auto& statement : block->statements) {
            if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement)) {
                if (!method->typeParameters.empty())
                    throwError("Generic methods are not supported yet: " + method->name);
                method->associated = name;
                auto self = std::make_shared<SimpleTypeNode>(name);
                self->written = true;
                method->parameters.insert(method->parameters.begin(), {self, "self"});
            }
        }
        // Перегруженный метод, как и функция, получает имя с сигнатурой без self: push(i32). Вызов выбирает семантика
        std::map<std::string, std::vector<std::shared_ptr<FunctionNode>>> sameName;
        for (const auto& statement : block->statements)
            if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement)) sameName[method->name].push_back(method);
        for (auto& [methodName, methods] : sameName) {
            if (methods.size() < 2) continue;
            std::set<std::string> signatures;
            for (const auto& method : methods) {
                std::string signature;
                for (size_t i = 1; i < method->parameters.size(); i++)
                    signature += (i == 1 ? "" : ",") + method->parameters[i].first->toString();
                if (!signatures.insert(signature).second)
                    throwError("Method " + name + "." + methodName + "(" + signature + ") is already defined");
                method->name = methodName + "(" + signature + ")";
            }
        }
    }

    auto structNode = std::make_shared<StructNode>(name, body); // Создаём узел структуры
    structNode->line = line; structNode->column = token; // Устанавливаем строку и колонку для узла

    if (isTemplate) {
        typeSubstitution.clear();
        if (!sharedLines) sharedLines = std::make_shared<std::vector<std::vector<Token>>>(lines);
        structNode->typeParameters = typeParameters;
        auto source = sharedLines;
        const std::string module = moduleName;
        const bool isForeign = foreign;
        const std::string path = sourcePath;
        structNode->instantiate = [source, module, line, token, isForeign, path](const std::map<std::string, std::string>& types) {
            Parser copy(*source, module, line, isForeign);
            copy.sourcePath = path;
            copy.typeSubstitution = types;
            copy.lineIndex = line;
            copy.tokenIndex = token;
            return std::static_pointer_cast<StructNode>(copy.parseStruct());
        };
    }
    return structNode; // Возвращаем узел структуры
}

std::shared_ptr<ASTNode> Parser::parseUse()
{
    std::map<std::vector<std::string>, std::string> paths;
    int line = lineIndex; int token = tokenIndex; // Запоминаем строку и токен

    consume(TokenType::Keyword, "Expected 'use' keyword"); // Проверяем наличие ключевого слова use

    // Один импорт: mono.core.math, mono.core.math -> sqrt, mono.core.math -> pow : power.
    // inlineForm: запись в строке use, там импорты разделяет запятая
    const auto parseEntry = [&](bool inlineForm) {
        std::vector<std::string> path;
        std::string alias;
        const auto endsEntry = [&]() { return current().value.empty() || (inlineForm && check(TokenType::Comma)); };
        do {
            path.push_back(current().value);
            consume(TokenType::Identifier, "Expected identifier in import path");
            // std.strings.utf8
            while (match(TokenType::Dot)) {
                path.back() += "." + current().value;
                consume(TokenType::Identifier, "Expected identifier after '.' in module name");
            }
            if (!endsEntry() && !(check(TokenType::Arrow) || check(TokenType::Colon)))
                throwError(inlineForm ? "Imports in one line are separated by ','" : "Import path must be a single word without spaces");
        } while (match(TokenType::Arrow));

        if (check(TokenType::Colon) && path.size() == 1)
            // Семантика переименовывает только одну функцию: alias модуля молча терялся бы
            throwError("An alias renames one imported function, for example: use " + path[0] + " -> name : other. "
                       "A whole module keeps its own name");
        if (match(TokenType::Colon)) {
            alias = current().value;
            consume(TokenType::Identifier, "Expected alias name after ':'");
            if (!endsEntry())
                throwError("Alias must be a single word without spaces");
        }
        paths.insert({path, alias});
    };

    // use mono.core.strings, mono.core.math -> sqrt
    if (!isEndOfLine()) {
        do parseEntry(true);
        while (match(TokenType::Comma));
        if (!isEndOfLine())
            throwError("Expected ',' or end of line after import");
    }

    // use
    // |> mono.core.strings
    // Разбор заканчивается в конце последней строки импорта, дальше строку переключает parse()
    const auto importOnNextLine = [&]() {
        const size_t next = static_cast<size_t>(lineIndex) + 1;
        return next < lines.size() && !lines[next].empty() && lines[next][0].type == TokenType::PipeArrow && lines[next][0].value == "|>";
    };
    while (importOnNextLine())
    {
        nextLine();
        consume(TokenType::PipeArrow, "Expected '|>' at start of import entry");
        parseEntry(false);
    }

    auto importNode = std::make_shared<ImportNode>(paths);
    importNode->line = line; importNode->column = token; // Устанавливаем строку и колонку для узла
    return importNode; // Возвращаем узел импорта
}

std::shared_ptr<BlockNode> Parser::parseInlineHandler() {
    auto body = std::make_shared<BlockNode>();
    body->line = lineIndex; body->column = tokenIndex;
    do {
        if (isEndOfLine()) throwError("Expected statement in local error handler");
        if (check(TokenType::LeftBracket) || (check(TokenType::Keyword) &&
            current().value != "return" && current().value != "break" &&
            current().value != "continue" && current().value != "unset" && current().value != "const" && current().value != "final"))
            throwError("Local error handler requires simple statements");
        const int line = lineIndex;
        body->statements.push_back(parseStatement());
        if (line != lineIndex) throwError("Local error handler must stay on one line");
    } while (match(TokenType::Semicolon));
    return body;
}

std::shared_ptr<ASTNode> Parser::parseAttempt() {
    auto node = std::make_shared<AttemptNode>();
    node->line = lineIndex; node->column = tokenIndex;
    const int indent = getIndentLevel(lines[lineIndex]);
    advance();
    auto body = [&]() {
        if (!isEndOfLine()) throwError("Expected end of line before attempt/handler body");
        nextLine();
        if (isEndOfFile() || getIndentLevel(lines[lineIndex]) != indent + 1)
            throwError("Expected indented attempt/handler body");
        return parseBlock(indent + 1);
    };
    node->body = body();
    while (!isEndOfFile() && getIndentLevel(lines[lineIndex]) == indent) {
        tokenIndex = indent;
        const std::string kind = current().value;
        if (kind == "panic" && peek().type == TokenType::LeftParen) break;
        if (kind != "else" && kind != "panic" && kind != "finally") break;
        if (node->finallyBody) throwError("finally must be the last block of an attempt");
        if (kind == "finally") {
            advance();
            node->finallyBody = body();
            continue;
        }
        advance();
        std::string name = current().value;
        consume(TokenType::Identifier, "Expected error binding after '" + kind + "'");
        if (kind == "else") {
            if (node->errorBody) throwError("Duplicate else handler");
            node->errorName = name; node->errorBody = body();
        } else {
            if (node->panicBody) throwError("Duplicate panic handler");
            node->panicName = name; node->panicBody = body();
        }
    }
    if (!node->errorBody && !node->panicBody && !node->finallyBody)
        throwError("attempt requires an else or panic handler, or a finally block");
    --lineIndex;
    tokenIndex = lines[lineIndex].size();
    return node;
}
