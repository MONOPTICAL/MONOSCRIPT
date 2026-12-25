#include "headers/Parser.h"

/*
Ну а это уже самый главный парсер, который парсит распредиляет линии по разным handler'ам
*/

/// @brief Парсит программу
/// @details Создает узел программы и добавляет в него все узлы, которые были распознаны в процессе парсинга
/// @return Указатель на узел программы, содержащий все узлы, которые были распознаны в процессе парсинга
std::shared_ptr<ProgramNode> Parser::parse()
{
    auto program = std::make_shared<ProgramNode>();
    program->line = lineIndex; program->column = tokenIndex;
    program->moduleName = moduleName;
    
    while (!isEndOfFile())
    {
        if (check(TokenType::None)) break; // конец файла
        int currentLine = lineIndex;
        auto statement = parseStatement();
        if (!statement)
        {
            std::runtime_error("Parser Error: Expected statement at line " + std::to_string(current().line) +
                ", column " + std::to_string(current().column) +
                ": " + current().value);
        }
        if (statement) program->body.push_back(statement);
        // После оператора с блоком tokenIndex равен 0. Иначе выражение ушло на следующую строку и не доразобрано
        if (!isEndOfLine() && (currentLine == lineIndex || tokenIndex != 0)) throwError("Unexpected '" + current().value + "' after the end of the statement");
        if (!nextLine()) break; // если не удалось перейти к следующей строке, выходим из цикла
    }
    program->typeMentions = std::move(typeMentions);
    return program;
}

/// @brief Парсит оператор
/// @details Разбирает оператор в зависимости от его типа. Если оператор не распознан, выбрасывает исключение.
/// @return Указатель на узел AST, представляющий разобранный оператор.
std::shared_ptr<ASTNode> Parser::parseStatement()
{
    Nested nested(*this);
    const int line = lineIndex, column = tokenIndex;
    const int outerHeight = height; // у каждого оператора свои выражения
    height = 0;
    auto statement = parseStatementBody();
    if (auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement); field && inStruct && check(TokenType::Label)) {
        if (current().value != "@private") throwError("A field can only be marked @private, not " + current().value);
        field->isPrivate = true;
        advance();
    }
    height = std::max(height, outerHeight);
    if (statement && !std::dynamic_pointer_cast<FunctionNode>(statement)) { statement->line = line; statement->column = column; }
    return statement;
}

std::shared_ptr<ASTNode> Parser::parseStatementBody()
{
    Token currentToken = current();
    if (currentToken.type == TokenType::Identifier && (currentToken.value == "requires" || currentToken.value == "ensures"))
        throwError("Contracts must be at the beginning of a function");
    if (isMatchStatement()) return parseMatch();
    if (currentToken.type == TokenType::Keyword && currentToken.value == "late") {
        advance();
        auto type = getFullType();
        const auto name = current().value;
        consume(TokenType::Identifier, "Expected field name after late type");
        if (!isEndOfLine() && !check(TokenType::Label)) throwError("A late field cannot have an initializer");
        auto field = std::make_shared<VariableAssignNode>(name, false, type, std::make_shared<NoneNode>());
        field->isLate = true;
        return field;
    }
    if (currentToken.type == TokenType::Keyword && currentToken.value == "unset") {
        advance();
        auto clear = std::make_shared<ReassignMemberNode>();
        clear->isUnset = true;
        clear->accessExpression = parseUnary();
        return clear;
    }
    if (currentToken.type == TokenType::LeftBracket && peek().value == "extern") return parseExtern();
    if (currentToken.type == TokenType::LeftBracket && peek().value == "struct") return parseStruct();
    if (currentToken.type == TokenType::Keyword && currentToken.value == "unsafe") {
        int indent = getIndentLevel(lines[lineIndex]);
        advance();
        if (!isEndOfLine() || !nextLine() || isEndOfFile() || getIndentLevel(lines[lineIndex]) != indent + 1)
            throwError("Expected an indented unsafe block");
        auto block = parseBlock(indent + 1);
        block->unsafeBlock = true;
        --lineIndex;
        return block;
    }
    // Function declaration
        // [Type]functionName([Type]: variableName ...)
        // [array<i32>]bubbleSort(array<i32>: arr)
        // ↑ if we have left bracket, we have function declaration
    if (currentToken.type == TokenType::LeftBracket && (getLastTokenInCurrentLine().type == TokenType::RightParen || getLastTokenInCurrentLine().type == TokenType::Label))
    {
        return parseFunction();
        
    }
    // Use statement
        // use 
        // |> std -> io : alias
        // ↑ if we have keyword use, we have use statement
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "use")
    {
        return parseUse();
    }
    else if (currentToken.type == TokenType::LeftBracket && peek().value == "enum")
    {
        return parseEnum();
    }
    // If statement
        // if [expression] or if [expression]
        // if 2 > 0
        // ↑ if we have keyword if, we have if statement
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "attempt")
    {
        return parseAttempt();
    }
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "if")
    {
        return parseIf();
    }
    // For statement
        // for [iteration variable] in [variable]
        // for i in arr
        // ↑ if we have keyword for, we have for statement
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "for")
    {
        return parseFor();
    }
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "while")
    {
        return parseWhile();
    }
    // Return statement
        // return [expression]
        // return 0
        // ↑ if we have keyword return, we have return statement    
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "return")
    {
        return parseReturn();
    }
    // Break statement
        // break
        // ↑ if we have keyword break, we have break statement
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "break")
    {
        auto breakNode = std::make_shared<BreakNode>(); // А тут и в continue нехуй заморачиваться, правильно? правильно
        breakNode->line = lineIndex; breakNode->column = tokenIndex;
        advance();
        return breakNode;
    }
    // Continue statement
        // continue
        // ↑ if we have keyword continue, we have continue statement
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "continue")
    {
        auto continueNode = std::make_shared<ContinueNode>();
        continueNode->line = lineIndex; continueNode->column = tokenIndex;
        advance();
        return continueNode;
    }
    // Присваивание само разбирает пайп справа (в том числе у полей и индексов).
    else if ([&] {
        for (size_t i = tokenIndex; i < lines[lineIndex].size(); ++i) {
            const auto& token = lines[lineIndex][i];
            if (token.type == TokenType::Operator &&
                (token.value == "=" || token.value == "^=" || isCompoundAssignment(token.value))) return false;
            if (token.type == TokenType::PipeArrow) return true;
        }
        if (lineIndex + 1 >= lines.size()) return false;
        const auto& next = lines[lineIndex + 1];
        const size_t indent = getIndentLevel(next);
        return indent < next.size() && next[indent].type == TokenType::PipeArrow;
    }())
    {
        return parseExpression();
    }
    // Переменная с типом из namespace: Xyi.x p = Xyi.x()
    else if (currentToken.type == TokenType::Identifier && peek().type == TokenType::Dot
             && tokenIndex + 3 < lines[lineIndex].size()
             && lines[lineIndex][tokenIndex + 2].type == TokenType::Identifier
             && lines[lineIndex][tokenIndex + 3].type == TokenType::Identifier)
    {
        return parseAssignment(false);
    }
    else if (currentToken.type == TokenType::Identifier && (peek().type == TokenType::Dot || peek().type == TokenType::LeftBracket))
    {
        const int startLine = lineIndex, startToken = tokenIndex;
        auto memberExpression = parsePostfix(parseMemberExpression());

        if(!isEndOfLine() && check(TokenType::Operator))
        {
            if(isCompoundAssignment(current().value))
            {
                // p.x += e это p.x = p.x + (e). Цель читаем второй раз, чтобы не делить один узел AST
                // shortcut: индекс в a[f()] += 1 вычисляется дважды, если понадобится однократно — нужен временный адрес в кодгене
                const std::string op = current().value.substr(0, 1);
                const int opLine = lineIndex, opToken = tokenIndex;
                lineIndex = startLine; tokenIndex = startToken;
                auto operand = parsePostfix(parseMemberExpression());
                lineIndex = opLine; tokenIndex = opToken;
                advance();
                auto reassignNode = std::make_shared<ReassignMemberNode>();
                reassignNode->line = lineIndex; reassignNode->column = tokenIndex;
                reassignNode->accessExpression = memberExpression;
                reassignNode->expression = std::make_shared<BinaryOpNode>(operand, op, parseExpression());
                reassignNode->expression->line = reassignNode->line; reassignNode->expression->column = reassignNode->column;
                return reassignNode;
            }
            if(current().value == "=")
            {
                advance();
                auto reassignNode = std::make_shared<ReassignMemberNode>();
                reassignNode->line = lineIndex; reassignNode->column = tokenIndex;
                reassignNode->accessExpression = memberExpression;
                reassignNode->expression = parseExpression();

                return reassignNode;
            }
            else
            {
                throwError("Expected = symbol when assigning value to member expression");
            }
        }

        return memberExpression;
    }
    // Dynamic variable declaration or assignment
        // [variableName] = [expression] or [variableName] ^= [expression]
        // i = 0 or i ^= 0
        // ↑ if we have identifier, and next token is operator and is not dot(Dot annotation), we have dynamic variable declaration or assignment
    else if (currentToken.type == TokenType::Identifier && peek().type == TokenType::Operator)
    {
        if (peek().value == "?") return parseExpression();
        return parseAssignment(false);
    }
    // Static variable declaration
        // [Type] [variableName] = [expression] or [variableName] ^= [expression]
        // i32 i = 0 or i ^= 0
        // ↑ if we have type, and next token is identifier, we have static variable declaration
    else if (currentToken.type == TokenType::Type) //&& peek().type == TokenType::Identifier)
    {
        return parseAssignment(false);
    }
    // Struct variable declaration
        // [StructName] [variableName] = [expression]
        // User u = User()
        // ↑ if we have two identifiers in a row, the first one is a struct type
    else if (currentToken.type == TokenType::Identifier && peek().type == TokenType::Identifier)
    {
        return parseAssignment(false);
    }
    // Const variable declaration
        // const [Type] [variableName] = [expression] or [variableName] ^= [expression]
        // const i32 i = 0 or i ^= 0
        // ↑ if we have keyword const, and next token is type, we have const variable declaration
    else if (currentToken.type == TokenType::Keyword && currentToken.value == "const" && (peek().type == TokenType::Type || peek().type == TokenType::Identifier))
    {
        return parseAssignment(true);
    }
    // Final variable declaration
        // final [Type] [variableName] = [expression] or [variableName] ^= [expression]
        // final i32 i = 0 or i ^= 0
        // ↑ if we have keyword final, and next token is type, we have final variable declaration
    else if(currentToken.type == TokenType::Keyword && currentToken.value == "final" && (peek().type == TokenType::Type || peek().type == TokenType::Identifier))
    {
        return parseAssignment(true);
    }
    //else if((currentToken.type == TokenType::Type || currentToken.type == TokenType::Operator) && )
    // Function call
        // [functionName]([expression], [expression], ...)
        // bubbleSort(arr, 0, 10)
        // ↑ if we have identifier, and next token is left parenthesis, we have function call
    else if (currentToken.type == TokenType::Identifier && peek().type == TokenType::LeftParen)
    {
        return parseExpression();
    }
    // убрать это нахуй, какой бля нормальный человек начнёт писать строку с (
    else if (currentToken.type == TokenType::LeftParen)
    {
        return parseExpression();
    }
    // panic function call
    else if(currentToken.type == TokenType::Keyword && currentToken.value == "panic" && peek().type == TokenType::LeftParen)
    {
        lines[lineIndex][tokenIndex].type = TokenType::Identifier;
        auto funcCall = parseCall();
        return funcCall;
    }
    else if (currentToken.type == TokenType::LeftBracket && peek().value == "namespace")
    {
        // [namespace] namespaceName
        return parseNamespace();
    }
    else
    {
        if(currentToken.line != -1)
            throwError("Unknown statement");
    }
    return nullptr;
}
bool Parser::isLambdaHeader() {
    const auto& tokens = lines[lineIndex];
    int depth = 0;
    for (size_t i = tokenIndex; i < tokens.size(); ++i) {
        if (tokens[i].type == TokenType::LeftBracket) ++depth;
        else if (tokens[i].type == TokenType::RightBracket && --depth == 0)
            return i + 1 < tokens.size() && tokens[i + 1].type == TokenType::LeftParen;
    }
    return false;
}
