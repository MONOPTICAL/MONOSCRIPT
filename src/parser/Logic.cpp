#include "../errors/headers/ErrorEngine.h"
#include "headers/Parser.h"
#include "../visitors/headers/TomlType.h"
/*
Тут все логические и вспомогательные функции
По типу getIndentLevel, getLastTokenInCurrentLine и т.д.
Так сделано потому что язык очень гибкий и многофункциональный и написать всё в одном месте не удобно
*/

/// @brief Возвращает текущий токен
/// @details Возвращает текущий токен, если индекс токена меньше размера токенов
/// @return Текущий токен, если индекс токена меньше размера токенов, иначе возвращает токен с типом None и пустым значением
Token Parser::current()
{
    if (!isEndOfFile() && !isEndOfLine()) {
        return lines[lineIndex][tokenIndex];
    }
    return Token{TokenType::None, "", -1, -1};
}

/// @brief Переходит к следующему токену
/// @details Если индекс токена меньше размера токенов, увеличивает индекс токена на 1 и возвращает текущий токен
/// @return Текущий токен, если индекс токена меньше размера токенов, иначе возвращает токен с типом None и пустым значением
Token Parser::advance()
{
    if (!isEndOfFile() && !isEndOfLine())
    {
        return lines[lineIndex][tokenIndex++];
    }
    return Token{TokenType::None, "", -1, -1};
}

/// @brief Переходит к следующему токену, если текущий токен совпадает с заданным типом
/// @details Если текущий токен совпадает с заданным типом, увеличивает индекс токена на 1
/// @return true, если текущий токен совпадает с заданным типом, иначе возвращает false
bool Parser::match(TokenType type)
{
    if (check(type))
    {
        advance();
        return true;
    }
    return false;
}

/// @brief Проверяет, совпадает ли текущий токен с заданным типом
/// @details Если текущий токен совпадает с заданным типом, возвращает true, иначе возвращает false
/// @param type Тип токена, с которым нужно сравнить текущий токен
/// @return true, если текущий токен совпадает с заданным типом, иначе возвращает false
bool Parser::check(TokenType type)
{
    if (isEndOfFile()) return false;
    if (isEndOfLine()) return false;

    return lines[lineIndex][tokenIndex].type == type;
}

/// @brief Возвращает следующий токен без перехода к нему
/// @details Если индекс токена меньше размера токенов, возвращает следующий токен, иначе возвращает токен с типом None и пустым значением
/// @return Следующий токен, если индекс токена меньше размера токенов, иначе возвращает токен с типом None и пустым значением
Token Parser::peek()
{
    if (!isEndOfFile() && tokenIndex + 1 < lines[lineIndex].size())
    {
        return lines[lineIndex][tokenIndex+1];
    }
    return Token{TokenType::None, "", -1, -1};
}

/// @brief Переходит к следующей строке токенов
/// @details Если достигнут конец файла, возвращает false. Иначе увеличивает индекс строки на 1 и сбрасывает индекс токена на 0
/// @return true, если удалось перейти к следующей строке, иначе возвращает false
bool Parser::nextLine()
{
    if (isEndOfFile()) return false;
    lineIndex++;
    tokenIndex = 0;
    return true;
}

void Parser::throwError(const std::string &errMsg)
{
    // Конец строки или файла: показываем последнюю строку с токенами и место после её конца
    int line = std::min(lineIndex, static_cast<int>(lines.size()) - 1);
    while (line > 0 && lines[line].empty()) --line;
    const int token = line == lineIndex ? tokenIndex : static_cast<int>(line >= 0 ? lines[line].size() : 0);
    Diagnostic diagnostic;
    if (line >= 0) diagnostic = ErrorEngine::getInstance().locate(sourcePath, lines[line], token);
    diagnostic.message = errMsg;
    ErrorEngine::getInstance().fail(diagnostic);
}

void Parser::grow(const char* tooLong)
{
    if (++height > MAX_HEIGHT) throwError(tooLong);
}

/// @brief Проверяет, совпадает ли текущий токен с заданным типом и переходит к следующему токену, если совпадает
/// @param Token Тип токена, с которым нужно сравнить текущий токен
/// @param errMsg Сообщение об ошибке, если токен не совпадает с заданным типом
/// @throws std::runtime_error Если токен не совпадает с заданным типом, выбрасывает исключение с сообщением об ошибке
/// @details Если текущий токен совпадает с заданным типом, переходит к следующему токену. Иначе выбрасывает исключение с сообщением об ошибке
void Parser::consume(TokenType Token, const std::string &errMsg)
{
    if (match(Token)) return;

    if (Token == TokenType::Identifier && (check(TokenType::Keyword) || check(TokenType::Type)))
        throwError("'" + current().value + "' is a reserved word and cannot be a name");
    throwError(errMsg);
}

/// @brief  Проверяет, достигнут ли конец файла
/// @details Если индекс строки больше или равен размеру токенов, возвращает true
/// @return  true, если достигнут конец файла, иначе false
bool Parser::isEndOfFile() const
{
    return lineIndex >= lines.size();
}

/// @brief Проверяет, достигнут ли конец строки токенов
/// @return true, если достигнут конец строки токенов, иначе false
bool Parser::isEndOfLine() const
{
    return tokenIndex >= lines[lineIndex].size();
}

/// @brief Получает уровень отступа для данной строки токенов
/// @details Уровень отступа определяется количеством токенов типа Pipe в начале строки
/// @param line Строка токенов, для которой нужно получить уровень отступа 
/// @return Уровень отступа для данной строки токенов
bool Parser::branchFollows(int indent)
{
    size_t next = lineIndex;
    while (next < lines.size() && static_cast<size_t>(getIndentLevel(lines[next])) == lines[next].size()) next++;
    if (next >= lines.size() || getIndentLevel(lines[next]) != indent) return false;
    const auto& line = lines[next];
    const Token& word = line[indent];
    if (word.type != TokenType::Keyword || (word.value != "else" && word.value != "panic" && word.value != "finally")) return false;
    if (word.value == "panic" && line.size() > static_cast<size_t>(indent) + 1 && line[indent + 1].type == TokenType::LeftParen) return false;
    lineIndex = next;
    tokenIndex = indent;
    return true;
}

int Parser::getIndentLevel(const std::vector<Token>& line)
{
    int indentLevel = 0;
    for (const auto& token : line)
    {
        if (token.type == TokenType::Pipe) // если токен - отступ
        {
            indentLevel++;
        }
        else
        {
            break; // выходим из цикла, если встретили не отступ
        }
    }
    return indentLevel;
}

/// @brief Получает последний токен в текущей строке
/// @return Последний токен в текущей строке, если индекс строки меньше размера токенов, иначе возвращает токен с типом None и пустым значением
Token Parser::getLastTokenInCurrentLine() const
{
    if (lineIndex < lines.size())
    {
        const std::vector<Token>& currentLine = lines[lineIndex];
        if (!currentLine.empty())
        {
            return currentLine.back(); // возвращаем последний токен в текущей строке
        }
    }
    return Token{TokenType::None, "", -1, -1};
}

/// @brief Возвращает полный тип токена
/// @details Может быть случий когда пользователь использует array<i32> или array<string> и т.д. и такие случии обрабатываются в Lexer как {Type, "array"} {Operator, "<"} {Type, "i32"} {Operator, ">"}
/// @return Полный тип токена, если он существует, иначе возвращает пустую строку
std::shared_ptr<TypeNode> Parser::getFullType()
{
    Nested nested(*this);
    Token currentToken = current();
    if (currentToken.type != TokenType::Type && currentToken.type != TokenType::Identifier) {
        throwError("Expected type identifier");
    }
    
    std::string baseName = current().value;
    // result лексер читает как идентификатор, но это встроенный generic-тип, как array и map
    const bool userType = currentToken.type == TokenType::Identifier && baseName != "result" && baseName != "task" && baseName != "chan";
    advance();

    // Тип из namespace: Xyi.x
    if (check(TokenType::Dot) && peek().type == TokenType::Identifier) typeMentions.push_back({baseName, lineIndex, tokenIndex - 1});
    while (check(TokenType::Dot) && peek().type == TokenType::Identifier) {
        advance();
        baseName += "." + current().value;
        advance();
    }

    // В копии шаблона T это уже конкретный тип
    if (auto substituted = typeSubstitution.find(baseName); substituted != typeSubstitution.end()) {
        // Копия generic-структуры (Stack<u8>) это простой тип с таким именем, а не array или map
        const std::string& value = substituted->second;
        const std::string base = value.substr(0, value.find('<'));
        if (value.find('<') != std::string::npos && base != "ptr" && base != "array" && base != "map" && base != "result" && base != "task" && base != "chan" && base != "func") {
            auto type = std::make_shared<SimpleTypeNode>(value);
            type->line = lineIndex; type->column = tokenIndex;
            return type;
        }
        auto type = parseTomlType(value);
        type->line = lineIndex; type->column = tokenIndex;
        return type;
    }
    
    // Проверяем, является ли это параметризованным типом (generic)
    if (check(TokenType::Operator) && current().value == "<") {
        advance(); // Пропускаем <
        
        auto genericType = std::make_shared<GenericTypeNode>(baseName);
        genericType->line = lineIndex;
        genericType->column = tokenIndex;
        
        // Парсим параметры типа
        do {
            genericType->typeParameters.push_back(getFullType());
            
            if (check(TokenType::Comma)) {
                advance(); // Пропускаем ,
            } else {
                break;
            }
        } while (true);
        
        // Проверяем закрывающий >
        if (!check(TokenType::Operator) || current().value != ">") {
            throwError("Expected > to close generic type");
        }
        advance(); // Пропускаем >

        // Stack<i32> это обычная структура с таким именем: её копию создаст семантика. array, map, result и func это Type
        if (userType) {
            std::string arguments;
            for (const auto& parameter : genericType->typeParameters)
                arguments += (arguments.empty() ? "" : ",") + parameter->toString();
            auto node = std::make_shared<SimpleTypeNode>(baseName + "<" + arguments + ">");
            node->written = true;
            node->arguments = genericType->typeParameters;
            node->line = genericType->line; node->column = genericType->column;
            return node;
        }
        return genericType;
    } else {
        // Простой тип
        auto node = std::make_shared<SimpleTypeNode>(baseName);
        node->written = true;
        node->line = lineIndex; node->column = tokenIndex;
        return node;
    }
}

/// @brief Получает приоритет токена
// Пайпы слабее or. -1 завершает разбор выражения.
int Parser::getPrecedence(const Token &token) const
{
    if (token.type != TokenType::Operator && token.type != TokenType::Keyword && token.type != TokenType::PipeArrow) return -1;
    if (token.value == "or") return 1; // keyword
    if (token.value == "and") return 2; // keyword
    if (token.type == TokenType::PipeArrow) return 0;
    if (token.value == "==" || token.value == "<" || token.value == ">" || token.value == "!=" || token.value == "<=" || token.value == ">=") return 4; // operator
    // Битовые выше сравнения, как в Python: x band 1 == 0 это (x band 1) == 0
    if (token.value == "bor") return 5; // keyword
    if (token.value == "xor") return 6; // keyword
    if (token.value == "band") return 7; // keyword
    if (token.value == "shl" || token.value == "shr") return 8; // keyword
    if (token.value == "+" || token.value == "-") return 9; // operator
    if (token.value == "*" || token.value == "/" || token.value == "%") return 10; // operator
    if (token.value == "**") return 11; // operator

    return -1; // Для компилятора, чтобы не ругался на -Wreturn-type
}

std::shared_ptr<ASTNode> Parser::parseBinary(int precedence) 
{
    Nested nested(*this);
    const int outerHeight = height; // высота левого соседа, наше дерево считается с нуля
    height = 0;
    auto left = parseUnary(); // 2
    const int startLine = left ? left->line : lineIndex, startColumn = left ? left->column : tokenIndex; // Место начала a в a + b
    while (true) {
        // Только внешний уровень забирает продолжение, в том числе после ? else.
        if (current().type == TokenType::None && precedence == 0 && lineIndex + 1 < lines.size()) {
            const auto& next = lines[lineIndex + 1];
            const size_t indent = getIndentLevel(next);
            if (indent < next.size() && next[indent].type == TokenType::PipeArrow) {
                nextLine();
                tokenIndex = indent;
                if (static_cast<int>(indent) < blockIndent)
                    throwError("This " + current().value + " continues the statement above and needs at least the same indentation");
            }
        }
        const Token op = current();
        int rank = getPrecedence(op);
        if (rank < precedence) break;
        const int opLine = lineIndex, opColumn = tokenIndex;
        advance();
        if (op.type == TokenType::PipeArrow) {
            auto stage = std::make_shared<BinaryOpNode>(left, "|>", nullptr);
            stage->tap = op.value == "|!>";
            stage->line = opLine;
            stage->column = opColumn;
            stage->pipeBinding = "$pipe" + std::to_string(opLine) + "_" + std::to_string(opColumn);
            auto outer = pipeStage;
            pipeStage = stage.get();
            if (isEndOfLine()) throwError("Expected an expression after " + op.value);
            stage->right = parseBinary(1);
            pipeStage = outer;
            if (!stage->explicitInput && !stage->tap) stage->pipeBinding.clear();
            left = stage;
        } else {
            auto right = parseBinary(op.value == "**" ? rank : rank + 1);
            left = std::make_shared<BinaryOpNode>(left, op.value, right);
            left->line = startLine;
            left->column = startColumn;
        }
        grow();
    }
    height = std::max(height, outerHeight);
    return left; // Возвращаем разобранное выражение
}

std::shared_ptr<ASTNode> Parser::parseUnary()
{
    Token currentToken = current();
    if ((currentToken.type == TokenType::Operator && (currentToken.value == "!" || currentToken.value == "-" || currentToken.value == "?"))
        || (currentToken.type == TokenType::Keyword && currentToken.value == "bnot"))
    {
        const int line = lineIndex, column = tokenIndex;
        Nested nested(*this);
        advance(); // Переходим к следующему токену
        auto right = parseUnary(); // Рекурсивно разбираем правую часть выражения
        // A bare 1 fits i1, but -1 needs a signed representation even without a target type.
        if (currentToken.value == "-") {
            auto number = std::dynamic_pointer_cast<NumberNode>(right);
            if (number && number->value == 1 && !number->isBoolLiteral && !number->isCharLiteral && !number->implicitCastTo)
                number->type = std::make_shared<SimpleTypeNode>("i8");
        }
        auto node = std::make_shared<UnaryOpNode>(currentToken.value, right); // Создаём новый узел унарной операции
        node->line = line; node->column = column;
        return node; // Возвращаем узел унарной операции
    }
    return parsePostfix(parsePrimary());
}

std::shared_ptr<ASTNode> Parser::parsePostfix(std::shared_ptr<ASTNode> expression)
{
    while (check(TokenType::Operator) && current().value == "?") {
        const int line = lineIndex, column = tokenIndex;
        advance();
        grow();
        if (activeContract) throwError("Cannot propagate errors from a contract");
        auto unwrap = std::make_shared<UnaryOpNode>("try", expression);
        expression = unwrap;
        expression->line = line; expression->column = column;
        if (current().value == "else") {
            advance();
            if (match(TokenType::Colon)) unwrap->errorBody = parseInlineHandler();
            else unwrap->fallback = parseBinary(1);
            break;
        }
        if (check(TokenType::Dot) || check(TokenType::LeftBracket)) { // f()?.name, f()?[0]: дальше по цепочке, как у f().name
            auto root = std::make_shared<AccessExpression>();
            root->line = line; root->column = column;
            root->expression = expression;
            expression = parseAccessChain(root);
        }
        else if (check(TokenType::Arrow)) expression = parseCast(expression);
    }
    return expression;
}

std::shared_ptr<ASTNode> Parser::parsePrimary()
{
    const int line = lineIndex, column = tokenIndex;
    auto node = parsePrimaryBody();
    if (node) { node->line = line; node->column = column; }
    return node;
}

bool Parser::lineStringFollows()
{
    if (!isEndOfLine() || lineIndex + 1 >= static_cast<int>(lines.size()) || lines[lineIndex].empty()) return false;
    const auto& next = lines[lineIndex + 1];
    const size_t first = getIndentLevel(next);
    return first < next.size() && next[first].type == TokenType::LineString
        && next[first].line == lines[lineIndex].front().line + 1
        && static_cast<int>(first) == getIndentLevel(lines[lineIndex]) + 1;
}

std::shared_ptr<ASTNode> Parser::parseLineString()
{
    const int line = lineIndex, column = tokenIndex;
    const int statementIndent = getIndentLevel(lines[lineIndex]);
    // С начала своей строки: продолжения на том же отступе. После = на строке оператора: на один глубже
    const int indent = tokenIndex == statementIndent ? statementIndent : statementIndent + 1;
    std::string text = current().value;
    int sourceLine = current().line;
    advance();
    while (lineIndex + 1 < static_cast<int>(lines.size())) {
        const auto& next = lines[lineIndex + 1];
        const size_t first = getIndentLevel(next);
        // Пустая строка или комментарий между кусками заканчивают литерал: продолжение только на соседней строке файла
        if (first >= next.size() || next[first].type != TokenType::LineString || next[first].line != sourceLine + 1) break;
        lineIndex++;
        tokenIndex = static_cast<int>(first);
        if (static_cast<int>(first) != indent)
            throwError("Every line of a multi-line string must have the same indent");
        text += "\n" + next[first].value;
        sourceLine = next[first].line;
        advance();
    }
    // f(\\текст ... ) и [\\a, \\b]: строка с ) , или ] на отступ меньше продолжает выражение, как после блочной лямбды
    if (lineIndex + 1 < static_cast<int>(lines.size())) {
        const auto& next = lines[lineIndex + 1];
        const size_t first = getIndentLevel(next);
        if (first < next.size() && static_cast<int>(first) == indent - 1 && next[first].line == sourceLine + 1
            && (next[first].type == TokenType::RightParen || next[first].type == TokenType::Comma || next[first].type == TokenType::RightBracket)) {
            lineIndex++;
            tokenIndex = static_cast<int>(first);
        }
    }
    auto node = std::make_shared<StringNode>(text);
    node->line = line; node->column = column;
    return node;
}

std::shared_ptr<ASTNode> Parser::parsePrimaryBody()
{
    // x = в конце строки, а следующая начинается с \\: значение это многострочная строка
    if (lineStringFollows()) {
        lineIndex++;
        tokenIndex = getIndentLevel(lines[lineIndex]);
    }
    if (current().type == TokenType::LineString) return parseLineString();
    Token currentToken = current();
    if (activeContract && currentToken.value == "old" && peek().type == TokenType::LeftParen) {
        if (!inPostcondition || inSnapshot) throwError("old() is only allowed directly in ensures");
        advance(); advance();
        if (check(TokenType::RightParen)) throwError("Expected one argument to old()");
        inSnapshot = true;
        auto value = parseExpression();
        inSnapshot = false;
        consume(TokenType::RightParen, "Expected one argument to old()");
        auto name = "$old." + std::to_string(activeContract->snapshots.size());
        activeContract->snapshots.emplace_back(name, value);
        return std::make_shared<IdentifierNode>(name);
    }
    if (pipeStage && (currentToken.type == TokenType::Dot ||
                      (currentToken.type == TokenType::Identifier && currentToken.value == "_"))) {
        pipeStage->explicitInput = true;
        currentToken.value = pipeStage->pipeBinding;
        if (currentToken.type == TokenType::Dot || peek().type == TokenType::Dot || peek().type == TokenType::LeftBracket) {
            if (currentToken.type != TokenType::Dot) advance();
            auto root = std::make_shared<AccessExpression>();
            root->baseName = currentToken.value;
            root->expression = std::make_shared<IdentifierNode>(root->baseName);
            return parseAccessChain(root);
        }
    }
    if ((currentToken.value == "sizeof" || currentToken.value == "alignof") && peek().type == TokenType::LeftParen) {
        advance(); advance();
        auto call = std::make_shared<CallNode>();
        call->callee = currentToken.value;
        call->ffiType = getFullType();
        consume(TokenType::RightParen, "Expected ')' after ABI type");
        return call;
    }
    // make остаётся обычным именем в выражениях вроде make < limit.
    auto isMakeCall = [&]() {
        if (currentToken.value != "make" || peek().value != "<") return false;
        const auto& tokens = lines[lineIndex];
        int depth = 0;
        for (size_t i = tokenIndex + 1; i + 1 < tokens.size(); ++i) {
            if (tokens[i].value == "<") ++depth;
            if (tokens[i].value == ">" && --depth == 0) return tokens[i + 1].type == TokenType::LeftParen;
        }
        return false;
    };
    if (currentToken.type == TokenType::Number) // Если токен - число
    {
        advance(); // Переходим к следующему токену
        std::optional<int64_t> intValue; // Переменная для хранения значения числа
        std::optional<double> floatValue; // Переменная для хранения значения числа с плавающей точкой
        try
        {
            if (std::count(currentToken.value.begin(), currentToken.value.end(), '.') > 1)
                throw std::invalid_argument(currentToken.value); // stod прочитал бы 1.2.3 как 1.2
            if(std::find(currentToken.value.begin(), currentToken.value.end(), '.') != currentToken.value.end()) // Если число с плавающей точкой
            {
                floatValue = std::stod(currentToken.value); // Преобразуем строку в число с плавающей точкой
            }
            else
            {
                intValue = std::stoll(currentToken.value); // Преобразуем строку в число
            }
        }
        catch (const std::invalid_argument& e) // Если преобразование не удалось, выбрасываем исключение
        {
            --tokenIndex;
            throwError("Invalid number: " + currentToken.value);
        }
        catch (const std::out_of_range& e) // Если число не влезает в тип
        {
            --tokenIndex;
            throwError("Number is too big for i64: " + currentToken.value);
        }

        if (intValue.has_value()) // Если число целое
        {
            std::shared_ptr<SimpleTypeNode> type;
            if (intValue.value() == 0 || intValue.value() == 1) {
                type = std::make_shared<SimpleTypeNode>("i1");
            }
            else if (intValue.value() >= -128 && intValue.value() <= 127) {
                type = std::make_shared<SimpleTypeNode>("i8");
            }
            else if (intValue.value() >= -32768 && intValue.value() <= 32767) {
                type = std::make_shared<SimpleTypeNode>("i16");
            }
            else if (intValue.value() >= -2147483648 && intValue.value() <= 2147483647) {
                type = std::make_shared<SimpleTypeNode>("i32");
            }
            else {
                type = std::make_shared<SimpleTypeNode>("i64");
            }
            type->line = lineIndex; type->column = tokenIndex;

            auto ASTnode = std::make_shared<NumberNode>(intValue.value(), type); // Создаём узел числа

            ASTnode->line = lineIndex; ASTnode->column = tokenIndex; // Устанавливаем строку и колонку для узла
            if(check(TokenType::Arrow)) return parseCast(ASTnode); // Если есть каст, то кастим
            return ASTnode; // Возвращаем узел числа
        }
        else
        {
            auto ASTnode = std::make_shared<FloatNumberNode>(floatValue.value()); // Создаём узел числа с плавающей точкой
            
            ASTnode->line = lineIndex; ASTnode->column = tokenIndex; // Устанавливаем строку и колонку для узла

            if(check(TokenType::Arrow)) return parseCast(ASTnode); // Если есть каст, то кастим
            return ASTnode; // Возвращаем узел числа с плавающей точкой
        }
    }
    else if (currentToken.type == TokenType::Char) // Литерал 'a': один байт
    {
        std::string text = currentToken.value.substr(1, currentToken.value.size() - 2);
        int code = -1;
        if (text.size() == 1 && text[0] != '\\') {
            code = static_cast<unsigned char>(text[0]);
        } else if (text.size() == 2 && text[0] == '\\') {
            switch (text[1]) {
                case 'n': code = '\n'; break;
                case 't': code = '\t'; break;
                case 'r': code = '\r'; break;
                case 'f': code = '\f'; break;
                case 'b': code = '\b'; break;
                case '0': code = 0; break;
                case '\'': code = '\''; break;
                case '"': code = '"'; break;
                case '\\': code = '\\'; break;
                default: throwError("Unknown escape in char literal: " + text);
            }
        } else if (text.empty()) {
            throwError("Empty char literal");
        } else {
            throwError("A char is one byte, this does not fit: '" + text + "'. Use a string");
        }

        advance();
        auto ASTnode = std::make_shared<NumberNode>(code, std::make_shared<SimpleTypeNode>("char"));
        ASTnode->isCharLiteral = true;
        ASTnode->line = lineIndex; ASTnode->column = tokenIndex;
        if(check(TokenType::Arrow)) return parseCast(ASTnode);
        return ASTnode;
    }
    else if (currentToken.type == TokenType::String) // Если токен - строка
    {
        std::string strValue = currentToken.value.substr(1, currentToken.value.length()-2); // Получаем значение строки обрезая кавычки

        // Обрабатываем экранированные последовательности
        std::string processedValue;
        processedValue.reserve(strValue.length()); // Резервируем память для оптимизации
        
        for (size_t i = 0; i < strValue.length(); ++i) {
            if (strValue[i] == '\\' && i + 1 < strValue.length()) {
                // Обработка экранированных последовательностей
                switch (strValue[i + 1]) {
                    case 'n': processedValue.push_back('\n'); break;
                    case 't': processedValue.push_back('\t'); break;
                    case 'r': processedValue.push_back('\r'); break;
                    case 'f': processedValue.push_back('\f'); break;
                    case 'b': processedValue.push_back('\b'); break;
                    case '0': processedValue.push_back('\0'); break;
                    case '\'': processedValue.push_back('\''); break;
                    case '"': processedValue.push_back('"'); break;
                    case '\\': processedValue.push_back('\\'); break;
                    default: {
                        size_t end = i + 2; // символ UTF-8 показываем целиком
                        while (end < strValue.size() && (static_cast<unsigned char>(strValue[end]) & 0xC0) == 0x80) end++;
                        throwError("Unknown escape in string: \\" + strValue.substr(i + 1, end - i - 1) + ". For a backslash write \\\\");
                    }
                }
                ++i;
            } else {
                processedValue.push_back(strValue[i]);
            }
        }
        
        advance(); // Только теперь: ошибка выше должна указать на саму строку
        auto stringNode = std::make_shared<StringNode>(processedValue); // Используем обработанное значение // Создаём узел строки обризаяя кавычки
        stringNode->line = lineIndex; stringNode->column = tokenIndex; // Устанавливаем строку и колонку для узла
        
        return stringNode; // Возвращаем узел строки
    }
    else if (currentToken.type == TokenType::Identifier &&
             (peek().type == TokenType::LeftParen || isMakeCall()))
    {
        advance();
        std::shared_ptr<TypeNode> element;
        if (current().value == "<") {
            advance();
            element = getFullType();
            if (current().value != ">") throwError("Expected '>' after make element type");
            advance();
            if (!check(TokenType::LeftParen)) throwError("Expected '(' after make<T>");
        }
        consume(TokenType::LeftParen, "Expected '(' after function name");
        std::vector<std::shared_ptr<ASTNode>> arguments;
        if (!check(TokenType::RightParen)) {
            do {
                arguments.push_back(parseExpression());
            } while (match(TokenType::Comma));
        }
        consume(TokenType::RightParen, "Expected ')' after function arguments");
        auto call = std::make_shared<CallNode>(currentToken.value, arguments);
        call->makeElementType = element;
        call->line = lineIndex; call->column = tokenIndex;
        if (check(TokenType::Dot) || check(TokenType::LeftBracket)) {
            auto root = std::make_shared<AccessExpression>();
            root->line = call->line; root->column = call->column;
            root->baseName = call->callee;
            root->expression = call;
            return parseAccessChain(root);
        }
        if (check(TokenType::Arrow)) return parseCast(call);
        return call;
    }
    else if (currentToken.type == TokenType::Identifier && peek().type == TokenType::LeftBracket)
    {
        return parseMemberExpression();
    }
    else if (currentToken.type == TokenType::Identifier && peek().type == TokenType::Dot)
    {
        return parseMemberExpression();
    }
    else if (currentToken.type == TokenType::LeftBracket && (peek().type == TokenType::Type || isLambdaHeader()))
    {
        // У лямбды своя область видимости. Внешний _ в неё не протекает.
        struct RestoreStage {
            BinaryOpNode*& slot;
            BinaryOpNode* outer;
            ~RestoreStage() { slot = outer; }
        } restore{pipeStage, pipeStage};
        pipeStage = nullptr;
        const int firstLine = lineIndex, firstToken = tokenIndex;
        // Все имена от начала лямбды до текущего места, кроме полей после точки
        auto mentionedNames = [&] {
            std::set<std::string> names;
            for (int line = firstLine; line <= lineIndex && line < static_cast<int>(lines.size()); ++line) {
                const auto& row = lines[line];
                const size_t end = line == lineIndex ? std::min<size_t>(tokenIndex, row.size()) : row.size();
                for (size_t i = line == firstLine ? firstToken : 0; i < end; ++i)
                    if (row[i].type != TokenType::String && (i == 0 || row[i - 1].type != TokenType::Dot)) names.insert(row[i].value);
            }
            return names;
        };
        advance(); // [

        std::shared_ptr<TypeNode> returnType = getFullType();

        consume(TokenType::RightBracket, "Expected ']' after type in lambda/function literal");
        consume(TokenType::LeftParen, "Expected '(' after function name"); // Проверяем наличие правой скобки

        // Парсим параметры
        std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> params;
        while (!check(TokenType::RightParen)) // [i32]() -> x: лямбда без параметров, например для spawn
        {
            std::shared_ptr<TypeNode> paramType = getFullType(); // Получаем полный тип параметра функции
            consume(TokenType::Colon, "Expected ':' after parameter type"); // Проверяем наличие двоеточия после типа параметра функции

            std::string paramName = current().value; // Сохраняем имя параметра функции
            consume(TokenType::Identifier, "Expected identifier"); // Проверяем наличие идентификатора параметра функции

            params.push_back({paramType, paramName}); // Добавляем параметр в вектор параметров функции
            if (!match(TokenType::Comma)) break; // Пока следующий токен - это запятая, продолжаем добавлять параметры функции
        }
    
        consume(TokenType::RightParen, "Expected ')' after parameters in lambda/function literal");

        // Парсим тело
        if(check(TokenType::Arrow))
        {
            advance(); // Переходим к следующему токену
            auto expression = parseBinary(restore.outer ? 1 : 0);
            // Тело-выражение сразу становится блоком с return: литерал [1, 2] и {..} тоже BlockNode, семантика спутала бы их с телом
            std::shared_ptr<ASTNode> statement = expression;
            if (returnType->toString() != "void") statement = std::make_shared<ReturnNode>(expression);
            statement->line = expression->line; statement->column = expression->column;
            auto body = std::make_shared<BlockNode>(std::vector<std::shared_ptr<ASTNode>>{statement});
            auto lambda = std::make_shared<LambdaNode>(returnType, params, body);
            lambda->library = isLibrary();
            lambda->trusted = trusted;
            lambda->mentioned = mentionedNames();
            lambda->line = lineIndex; lambda->column = tokenIndex; // Устанавливаем строку и колонку для узла
            return lambda; // Возвращаем узел лямбда-функции
        }
        else if(check(TokenType::Colon))
        {
            int expectedIndent = getIndentLevel(lines[lineIndex]) + 1; // Уровень отступа для блока if
            nextLine(); // Переходим к следующему токену
            
            auto body = parseBlock(expectedIndent);

            // Лямбда внутри вызова: f(a, [i32](i32: x):  ... блок ...  ) или , на строке после блока продолжает выражение
            if (lineIndex < static_cast<int>(lines.size())) {
                const auto& next = lines[lineIndex];
                const size_t first = getIndentLevel(next);
                if (static_cast<int>(first) == expectedIndent - 1 && first < next.size()
                    && (next[first].type == TokenType::RightParen || next[first].type == TokenType::Comma)) {
                    tokenIndex = first;
                    auto lambda = std::make_shared<LambdaNode>(returnType, params, body);
                    lambda->library = isLibrary();
                    lambda->trusted = trusted;
                    lambda->mentioned = mentionedNames();
                    lambda->line = lineIndex; lambda->column = tokenIndex;
                    return lambda;
                }
            }

            lineIndex--; // Без этого он скипает 2 линии а не одну
            tokenIndex = lines[lineIndex].size(); // Тело разобрано целиком, выражение продолжит только следующая строка
            auto lamda = std::make_shared<LambdaNode>(returnType, params, body);
            lamda->library = isLibrary();
            lamda->trusted = trusted;
            lamda->mentioned = mentionedNames();
            lamda->line = lineIndex; lamda->column = tokenIndex; // Устанавливаем строку и колонку для узла
            return lamda; // Возвращаем узел лямбда-функции
        }
        else
        {
            throwError("Expected '->' or ':' after parameters in lambda/function literal");
        }

        // Вернуть FunctionLiteralNode или аналогичный узел

        /*
        FunctionNode(const std::string& name, const std::string& associated, std::shared_ptr<TypeNode> returnType, const std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>> parameters, std::shared_ptr<ASTNode> body) 
            : name(name), associated(associated), returnType(returnType), parameters(parameters), body(body) {}
        */
    }
    else if (currentToken.type == TokenType::LeftBracket)
    {
        std::shared_ptr<BlockNode> body = std::make_shared<BlockNode>();
        body->line = lineIndex; body->column = tokenIndex; // Устанавливаем строку и колонку для узла
        if(peek().type == TokenType::RightBracket) {
            auto none = std::make_shared<NoneNode>(); 
            none->line = lineIndex; none->column = tokenIndex; // Устанавливаем строку и колонку для узла
            advance(); advance(); // съедаем [ и ]
            none->isEmptyLiteral = true;
            return none; // Возвращаем узел none
        }// если нихуя нету в скобках скипай

        do 
        {
            advance();

            auto value = parseExpression(); 

            body->statements.push_back(value);
        } while(current().type == TokenType::Comma);

        consume(TokenType::RightBracket, "Expected ']' after array arguments");
        return body;
    }
    else if (currentToken.type == TokenType::LeftBrace)
    {
        if(peek().type == TokenType::RightBrace)
        {
            advance(); advance(); // съедаем { и }
            auto none = std::make_shared<NoneNode>();
            none->isEmptyLiteral = true;
            return none;
        }

        std::shared_ptr<BlockNode> body = std::make_shared<BlockNode>();
        body->line = lineIndex; body->column = tokenIndex; // Устанавливаем строку и колонку для узла
        
        do 
        {
            std::shared_ptr<KeyValueNode> key_value = std::make_shared<KeyValueNode>();
            key_value->line = lineIndex; key_value->column = tokenIndex; // Устанавливаем строку и колонку для узла

            advance();

            key_value->keyName = current().value; // {[here] : value}

            auto key = parseExpression(); // {[here] : value}
            key_value->key = key; 

            consume(TokenType::Colon, "Expected : after key"); // Ну сжираем нахуй : между ними

            auto value = parseExpression(); // {key : [here]}
            key_value->value = value;

            body->statements.push_back(key_value);
        } while(current().type == TokenType::Comma);

        consume(TokenType::RightBrace, "Expected '}' after map arguments");
        return body;
    }
    else if (currentToken.type == TokenType::LeftParen) // Если токен - левая скобка
    {
        advance(); // Переходим к следующему токену
        auto expression = parseExpression(); // Разбираем выражение внутри скобок

        consume(TokenType::RightParen, "Expected ')' after expression"); // Проверяем наличие правой скобки

        if(check(TokenType::Arrow)) return parseCast(expression); // Если есть каст, то кастим

        return expression; // Возвращаем разобранное выражение
    }
    else if (currentToken.type == TokenType::Keyword)
    {
        if (currentToken.value == "true" || currentToken.value == "false") // Если токен - булевый литерал
        {
            advance(); // Переходим к следующему токену
            auto type = std::make_shared<SimpleTypeNode>("i1"); // Создаём тип bool
            
            type->line = lineIndex; type->column = tokenIndex; // Устанавливаем строку и колонку для узла
            
            auto numberNode = std::make_shared<NumberNode>(currentToken.value == "true", type); // Создаём узел булевого значения
            numberNode->isBoolLiteral = true;

            numberNode->line = lineIndex; numberNode->column = tokenIndex; // Устанавливаем строку и колонку для узла
            if (check(TokenType::Arrow)) return parseCast(numberNode); // true->i32
            return numberNode; // Создаём узел булевого значения
        }
        else if (currentToken.value == "null") // Если токен - null
        {
            advance(); // Переходим к следующему токену
            auto nullNode = std::make_shared<NullNode>(); // Создаём узел null
            nullNode->line = lineIndex; nullNode->column = tokenIndex; // Устанавливаем строку и колонку для узла
            return nullNode; // Возвращаем узел null
        }
        else if (currentToken.value == "none")
        {
            advance(); // Переходим к следующему токену
            auto noneNode = std::make_shared<NoneNode>(); // Создаём узел none
            noneNode->line = lineIndex; noneNode->column = tokenIndex; // Устанавливаем строку и колонку для узла
            return noneNode; // Возвращаем узел none
        }
        else if (currentToken.value == "defined")
        {
            advance();
            auto call = std::make_shared<CallNode>();
            call->line = lineIndex; call->column = tokenIndex; // Устанавливаем строку и колонку для узла
            call->callee = "defined";
            Nested nested(*this);
            call->arguments.push_back(parseUnary());
            return call;
        }
    }
    else if (currentToken.type == TokenType::Identifier && (peek().value != "." || peek().value != "["))
    {
        advance();
        auto ASTnode = std::make_shared<IdentifierNode>(currentToken.value);
        ASTnode->line = lineIndex; ASTnode->column = tokenIndex; // Устанавливаем строку и колонку для узла
        if(check(TokenType::Arrow)) return parseCast(ASTnode); // Если есть каст, то кастим
        else return ASTnode; // Возвращаем узел идентификатора
    }
    if (currentToken.type == TokenType::None) throwError("Expected an expression, but the line ends here");
    throwError("Expected an expression, got '" + currentToken.value + "'");
}

void Parser::parseDotNotation(std::shared_ptr<AccessExpression> next)
{
    // Точечная нотация
    advance(); // пропускаем .

    if (!(check(TokenType::Identifier) || check(TokenType::Type)))
    {
        throwError("Expected Identifier or Type after dot notation");
    }

    next->baseName = current().value; // Сохраняем имя текущего члена
    if(peek().type == TokenType::LeftParen)
    {
        next->expression = parseCall();
    }
    else
    {
        next->expression = std::make_shared<IdentifierNode>(current().value); // Изначально выражение - это идентификатор
        next->expression->line = lineIndex; next->expression->column = tokenIndex; // ns.x сворачивается в этот узел, ошибка укажет сюда
        if(!check(TokenType::LeftBracket)) advance();
    }

    if(check(TokenType::Dot))
    {
        next->notation = "."; // Устанавливаем нотацию для текущего узла
    }
    else if(check(TokenType::LeftBracket))
    {
        next->notation = "[]"; // Устанавливаем нотацию для текущего узла
    }
}

void Parser::parseArrayNotation(std::shared_ptr<AccessExpression> next)
{
    // Индексная нотация
    advance(); // пропускаем [
    
    if (check(TokenType::RightBracket))
    {
        throwError("Expected primary-expression before ']'");
    }
    
    next->expression = parseExpression();
    
    consume(TokenType::RightBracket, "Expected ']' after array notation");

    if(check(TokenType::Dot))
    {
        next->notation = "."; // Устанавливаем нотацию для текущего узла
    }
    else if(check(TokenType::LeftBracket))
    {
        next->notation = "[]"; // Устанавливаем нотацию для текущего узла
    }
}

std::shared_ptr<ASTNode> Parser::parseMemberExpression()
{
    std::shared_ptr<AccessExpression> root = std::make_shared<AccessExpression>();
    root->line = lineIndex; root->column = tokenIndex; // Устанавливаем строку и колонку для узла

    if (!(check(TokenType::Identifier) || check(TokenType::Type)))
    {
        throwError("Expected type or identifier in member expression");
    }
    
    root->baseName= current().value;
    root->expression = std::make_shared<IdentifierNode>(root->baseName); // Изначально выражение - это идентификатор
    advance();

    return parseAccessChain(root);
}

std::shared_ptr<ASTNode> Parser::parseAccessChain(std::shared_ptr<AccessExpression> root)
{
    auto currentNode = root;
    while (check(TokenType::Dot) || check(TokenType::LeftBracket) || 
           (check(TokenType::LeftParen) && currentNode->baseName.size() > 0))
    {
        grow();
        auto next = std::make_shared<AccessExpression>();
        next->line = lineIndex; next->column = tokenIndex; // Устанавливаем строку и колонку для узла
        
        if (check(TokenType::Dot))
        {
            parseDotNotation(next);
            if (root->notation.empty()) root->notation = "."; // Устанавливаем нотацию для корневого узла
        }
        else if (check(TokenType::LeftBracket))
        {
            parseArrayNotation(next);
            if (root->notation.empty()) root->notation = "[]"; // Устанавливаем нотацию для корневого узла
        }
        else if (check(TokenType::LeftParen))
        {
            next->expression = parseCall();
            next->baseName = std::dynamic_pointer_cast<CallNode>(next->expression)->callee; // Получаем имя функции из узла вызова
            root->notation = ".";
        }
        
        if (currentNode->memberName.empty()) currentNode->memberName = next->baseName;
        currentNode->nextAccess = next;
        currentNode = next;

    }
    
    if (root->nextAccess == nullptr && !root->expression)
    {
        auto IdentifierASTNode = std::make_shared<IdentifierNode>(root->memberName);
        IdentifierASTNode->line = lineIndex; IdentifierASTNode->column = tokenIndex; // Устанавливаем строку и колонку для узла
        return IdentifierASTNode; // Возвращаем узел идентификатора
    }

    // table["k"](3): звено [] дало значение func, скобки после него вызывают это значение
    if (check(TokenType::LeftParen)) {
        Nested nested(*this); // f[0](1)[0](1)...: продолжение цепочки разбирает рекурсивный вызов
        auto call = std::make_shared<CallNode>();
        call->line = lineIndex; call->column = tokenIndex;
        advance();
        if (!check(TokenType::RightParen))
            do { call->arguments.push_back(parseExpression()); } while (match(TokenType::Comma));
        consume(TokenType::RightParen, "Expected ')' after function arguments");
        call->calleeValue = root;
        // t["p"](1).x, fs[0](5)[1]: результат вызова идёт дальше по цепочке, как у divide(4, 2).value
        if (check(TokenType::Dot) || check(TokenType::LeftBracket)) {
            auto next = std::make_shared<AccessExpression>();
            next->line = call->line; next->column = call->column;
            next->expression = call;
            return parseAccessChain(next);
        }
        if (check(TokenType::Arrow)) return parseCast(call);
        return call;
    }

    if (check(TokenType::Arrow)) return parseCast(root); // a[0]->i32
    
    return root;
}