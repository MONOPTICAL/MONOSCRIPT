#include "../errors/headers/ErrorEngine.h"
#include "headers/Lexer.h"
#include "iostream"

Lexer::Lexer(const std::string &sourceCode)
{
    this->sourceCode = ParsingFunctions::split(sourceCode, "\n");
    this->currentLine = 1;
    this->currentIndex = -1;
    this->currentTokenType = TokenType::None;
    this->currentTokenValue = "";
    this->isStringnotFinished = false;
    this->isCharNotFinished = false;
    this->isInMultilineComment = false;
}

void Lexer::tokenize()
{
    for(auto x : this->sourceCode)
    {   
        for(auto y : x)
        {
            currentIndex++;
            if (this->isInMultilineComment)
                if(y!='*' || peek(1)!='/') // Комментарий закрывает только пара */
                    continue;
                else
                    this->isInMultilineComment=false;
            else if (isStringnotFinished)
            {
                // Кавычка экранирована, только если перед ней нечётное число обратных слешей
                size_t backslashes = 0;
                while (backslashes < currentTokenValue.size() && currentTokenValue[currentTokenValue.size()-1-backslashes] == '\\')
                    backslashes++;

                if (y == '"' && backslashes % 2 == 0)
                {
                    currentTokenValue += y;
                    isStringnotFinished = false;
                    addToken(TokenType::String, currentTokenValue); // Add the token to the current line
                    resetValues();
                    continue;
                }
                else
                    currentTokenValue += y;
                continue;
            }
            else if (isCharNotFinished)
            {
                // Как у строк: кавычка экранирована, только если перед ней нечётное число обратных слешей
                size_t backslashes = 0;
                while (backslashes < currentTokenValue.size() && currentTokenValue[currentTokenValue.size()-1-backslashes] == '\\')
                    backslashes++;

                currentTokenValue += y;
                if (y == '\'' && backslashes % 2 == 0)
                {
                    isCharNotFinished = false;
                    addToken(TokenType::Char, currentTokenValue);
                    resetValues();
                }
                continue;
            }
            // \\ вне строки: остаток строки файла это кусок многострочного литерала, как есть, без экранирования
            else if (y == '\\' && peek(1) == '\\')
            {
                if (currentTokenValue != "")
                {
                    TokenType keyword = IsKeyword(currentTokenValue);
                    keyword == TokenType::Identifier ? addToken(currentTokenType, currentTokenValue) : addToken(keyword, currentTokenValue);
                    resetValues();
                }
                std::string text = x.substr(currentIndex + 2);
                if (!text.empty() && text.back() == '\r') text.pop_back();
                currentTokens.push_back(Token{TokenType::LineString, text, currentLine, currentIndex});
                resetValues();
                break;
            }
            else if (y == '\'' && currentTokenType != TokenType::String)
            {
                if (currentTokenValue != "")
                {
                    TokenType keyword = IsKeyword(currentTokenValue);
                    keyword == TokenType::Identifier ? addToken(currentTokenType, currentTokenValue) : addToken(keyword, currentTokenValue);
                    resetValues();
                }
                currentTokenValue = "'";
                isCharNotFinished = true;
                continue;
            }

            TokenType type = IdentifyTokenType(y);
            TokenType keywordCheck;

            // Закрываем предыдущий токен и перед пайпом без пробела: x|>f.
            if (y == ' ' || type == TokenType::Pipe)
            {
                if(currentTokenValue!="")
                {
                    keywordCheck = IsKeyword(currentTokenValue); // Check if the current token is a keyword

                    keywordCheck==TokenType::Identifier ? addToken(currentTokenType, currentTokenValue) : addToken(keywordCheck, currentTokenValue);
                    
                    resetValues();
                }
                if (type == TokenType::Pipe) addToken(type, "|");
                continue;
            }

            keywordCheck = IsKeyword(currentTokenValue); // Check if the current token is a keyword
            if(keywordCheck != TokenType::Identifier)
            {
                std::optional<char> peekChar = peek(0);
                if (currentTokenValue == "i1" && y == '6')
                {
                    currentTokenValue += y;
                    currentIndex++;
                    continue;
                }
                if(peekChar.has_value() && IdentifyTokenType(peekChar.value())!=TokenType::Identifier && IdentifyTokenType(peekChar.value())!=TokenType::Number)
                {
                    addToken(keywordCheck, currentTokenValue);
                    resetValues();
                }
            }


            if (type != currentTokenType && (currentTokenType != TokenType::None && type != TokenType::Dot)) 
            {
                if (currentTokenType == TokenType::String && type != currentTokenType && isStringnotFinished)
                {
                    currentTokenType = TokenType::String;
                    currentTokenValue += y;
                    continue;
                }

                if (currentTokenType == TokenType::Identifier && type == TokenType::Number)
                {
                    currentTokenValue += y;
                    continue; 
                }

                if(currentTokenValue.length() > 0) 
                {
                    currentIndex--;
                    addToken(currentTokenType, currentTokenValue); // Add the previous token if it has more than 1 character
                    currentIndex++;
                }

                if (currentTokenType != TokenType::String)
                {
                    currentTokenType = type;
                    currentTokenValue = y;
                    if(type == TokenType::String)
                        isStringnotFinished = true;
                    continue;
                }
            }

            if (type == TokenType::Identifier && currentTokenType == TokenType::None)
            {
                currentTokenType = type;
                currentTokenValue = y;
                continue;
            }

            else if (type == TokenType::Identifier && currentTokenType == TokenType::Identifier)
            {
                currentTokenValue += y;
                continue;
            }

            if (type == TokenType::Number && currentTokenType == TokenType::None)
            {
                currentTokenType = type;
                currentTokenValue = y;
                continue;
            }
            else if (type == TokenType::Number && currentTokenType == TokenType::Number)
            {
                currentTokenValue += y;
                continue;
            }

            if (type == TokenType::Dot && currentTokenType == TokenType::Number)
            {
                currentTokenValue += y;
                continue;
            }

            if (type == TokenType::Operator && currentTokenType == TokenType::None)
            {
                if (y == '>' && currentIndex > 0 && x[currentIndex - 1] == '|' &&
                    !currentTokens.empty() && currentTokens.back().type == TokenType::Pipe)
                {
                    currentTokenValue = "|>";
                    currentTokens.pop_back();
                    addToken(TokenType::PipeArrow, currentTokenValue);
                    resetValues();
                    continue;
                }

                currentTokenType = type;
                currentTokenValue = y;
                continue;
            }
            else if (type == TokenType::Operator && currentTokenType == TokenType::Operator)
            {
                if (y == '>' && currentTokenValue == "!" && currentIndex >= 2 &&
                    x[currentIndex - 2] == '|' && !currentTokens.empty() && currentTokens.back().type == TokenType::Pipe) {
                    currentTokens.pop_back();
                    addToken(TokenType::PipeArrow, "|!>");
                    resetValues();
                    continue;
                }
                currentTokenValue += y;

                // Просто скипает */
                if (currentTokenValue == "*/"){resetValues();continue;}

                // Склеиваем только настоящие пары, иначе x=-1 станет оператором =-
                static const std::vector<std::string> operatorPairs = {
                    "==", "!=", "<=", ">=", "^=", "**", "//", "/*", "->", ">>", "+=", "-=", "*=", "/=", "%="
                };
                if (std::find(operatorPairs.begin(), operatorPairs.end(), currentTokenValue) == operatorPairs.end())
                {
                    currentIndex--;
                    addToken(currentTokenType, currentTokenValue.substr(0, 1));
                    currentIndex++;
                    currentTokenValue = y;
                    continue;
                }

                if (currentTokenValue != "//" && currentTokenValue != "/*" && currentTokenValue != "->" && currentTokenValue != ">>")
                {
                    addToken(currentTokenType, currentTokenValue); // Add the token to the current line
                    resetValues();
                    continue;
                }
                else if (currentTokenValue == ">>")
                {
                    addToken(currentTokenType, ">"); // Add the token to the current line
                    addToken(currentTokenType, ">"); // Add the token to the current line
                    resetValues();
                    continue;
                }
                else if (currentTokenValue == "**")
                {
                    addToken(TokenType::Operator, "**"); // Add the token to the current line
                    resetValues();
                    continue;
                }
                else if (currentTokenValue == "->")
                {
                    addToken(TokenType::Arrow, "->"); // Add the token to the current line
                    resetValues();
                    continue;
                }
                else if (currentTokenValue == "/*")
                {
                    resetValues();
                    this->isInMultilineComment = true;
                    continue;
                }
                else // Двойные слеши
                {
                    resetValues();
                    break;
                }
            }

            if(type == TokenType::String && currentTokenType != TokenType::String)
            {
                currentTokenType = type;
                currentTokenValue = y;
                isStringnotFinished = true;
                continue;
            }

            //IC(currentTokenValue, TokenTypeToString(currentTokenType), y);
            if(currentTokenValue.length() > 0) 
            {            
                currentIndex--;
                addToken(currentTokenType, currentTokenValue); // Add the previous token if it has more than 1 character
                currentIndex++;
            }
            currentTokenType = type;
            currentTokenValue = y;
            addToken(currentTokenType, currentTokenValue); // Add the token to the current line
            resetValues();
        }
        if (isCharNotFinished)
            fail("Char literal is not closed: " + currentTokenValue, "close it with ': 'a'");
        if(currentTokenType != TokenType::None)
            if (currentTokenType == TokenType::Identifier)
                addToken(IsKeyword(currentTokenValue), currentTokenValue); // Add the token to the current line
            else 
                addToken(currentTokenType, currentTokenValue); // Add the last token of the line to the current line
        if (isStringnotFinished)
            fail("String is not closed", "close it with \" on the same line");
        allTokens.push_back(currentTokens); // Add the current line tokens to the allTokens vector
        currentTokens.clear(); // Clear the current tokens for the next line
        currentIndex = -1; // Reset the current index for the next line
        currentTokenType = TokenType::None; // Reset the current token type for the next line
        currentTokenValue = ""; // Reset the current token value for the next line
        currentLine++; // Increment the line number

    }
    removeEmpty();
    // Select target branches before imports and template bodies are parsed.
    std::vector<std::vector<Token>> selected;
    std::vector<std::pair<size_t, bool>> branches;
    for (auto& row : allTokens) {
        size_t indent = 0;
        while (indent < row.size() && row[indent].type == TokenType::Pipe) ++indent;
        while (!branches.empty() && indent <= branches.back().first) branches.pop_back();
        if (!branches.empty() && !branches.back().second) continue;
        if (indent < row.size() && row[indent].value == "comptime") {
            currentLine = row[indent].line;
            if (row.size() != indent + 7 || row[indent+1].value != "if" ||
                row[indent+2].value != "target" || row[indent+3].value != "." ||
                row[indent+4].value != "os" || (row[indent+5].value != "==" && row[indent+5].value != "!=") ||
                row[indent+6].type != TokenType::String)
                fail("Expected comptime if target.os == a quoted platform", "");
#ifdef _WIN32
            const std::string os = "windows";
#else
            const std::string os = "linux";
#endif
            bool matches = row.back().value == "\"" + os + "\"";
            branches.emplace_back(indent, matches == (row[indent+5].value == "=="));
            continue;
        }
        row.erase(row.begin(), row.begin() + branches.size());
        selected.push_back(std::move(row));
    }
    allTokens = std::move(selected);
}

const std::vector<std::vector<Token>> &Lexer::getTokens() const
{
    return allTokens;
}

void Lexer::printTokens()
{
    std::cout << "\nTokens for each line:" << std::endl;
    int currentLineFor = 1;
    for (const auto &lineTokens : allTokens)
    {
        std::cout << "Line " << currentLineFor << ": ";
        for (const auto &token : lineTokens)
        {
            std::cout << "{" << TokenTypeToString(token.type) << ", \"" << token.value << "\"} ";
        }
        std::cout << std::endl;
        currentLineFor++;
    }
}

void Lexer::addToken(TokenType type, const std::string &value)
{
    std::string trimmed = ParsingFunctions::trim(value); // for safety reasons
    if (trimmed.empty())
        return;
    char first = trimmed[0]; if(first-0 < 33) return; // ёбанный компилятор сука
    //IC(trimmed);
    if (type == TokenType::Type && trimmed == "usize") trimmed = sizeof(void*) == 8 ? "u64" : "u32";
    if (type == TokenType::Type && trimmed == "isize") trimmed = sizeof(void*) == 8 ? "i64" : "i32";
    Token token = {type, trimmed, currentLine, currentIndex};
    currentTokens.push_back(token);
}

TokenType Lexer::IdentifyTokenType(const char &value) const
{
    if (isalpha(value) || value == '_')
        return TokenType::Identifier;
    else if (value == '.')
    {
        return TokenType::Dot;
    }
    else if (isdigit(value))
        return TokenType::Number;
    else if (value == '"')
        return TokenType::String;
    else if (value == '+' || value == '-' || value == '*' || value == '%' || value == '/' || value == '^' || value == '=' || value == '!' || value == '<' || value == '>' || value == '?')
        return TokenType::Operator;
    else if (value == '(')
        return TokenType::LeftParen;
    else if (value == ')')
        return TokenType::RightParen;
    else if (value == '[')
        return TokenType::LeftBracket;
    else if (value == ']')
        return TokenType::RightBracket;
    else if (value == '{')
        return TokenType::LeftBrace;
    else if (value == '}')
        return TokenType::RightBrace;
    else if (value == ',')
        return TokenType::Comma;
    else if (value == ';')
        return TokenType::Semicolon;
    else if (value == ':')
        return TokenType::Colon;
    else if (value == '|')
        return TokenType::Pipe;

    // Add more token types as needed
    return TokenType::Identifier; // Default case, can be changed as needed
}

TokenType Lexer::IsKeyword(const std::string &value) const
{
    std::vector <std::string> keywords = {
        "if",  // If statement
        "and", // Logical AND
        "or", // Logical OR
        "else",  // Else statement
        "attempt", "panic", "finally",
        "namespace",
        "while",  // While loop
        "for",  // For loop
        "return", // Return statement
        "break", // Break statement
        "continue", // Continue statement
        "true", // Boolean true
        "false", // Boolean false
        "null", // Null value
        "use", // Import module
        "const", // Constant declaration
        "in", // In operator for iteration
        "band", "bor", "xor", "shl", "shr", "bnot", // Битовые операции словами, как and и or: | уже занят отступом
        "is", // Type check operator
        "final", // Final keyword for initialization
        "public", // Public access modifier
        "private", // Private access modifier
        "this", // Class access
        "none", // None value
        "defined", "late", "unset", "unsafe", "extern"
    }; 

    std::vector<std::string> builtinTypes = {
        "usize", "isize", "ptr", "i1", "i8", "i16","i32", "i64", "u8", "u16", "u32", "u64", "string", "void", "array", "map", "float", "f64", "char", "struct", "func"
    };

    std::vector<std::string> labels = {
        "@strict",
        "@pure",
        "@entry",
        "@public",
        "@private",
        "@test",
        "@repr", "@overwrite"
    };

    std::string trimmedValue = ParsingFunctions::trim(value);

    if (std::find(keywords.begin(), keywords.end(), trimmedValue) != keywords.end())
    {
        return TokenType::Keyword;
    }

    if (std::find(labels.begin(), labels.end(), trimmedValue) != labels.end())
    {
        return TokenType::Label;
    }

    if (std::find(builtinTypes.begin(), builtinTypes.end(), trimmedValue) != builtinTypes.end())
    {
        return TokenType::Type; // Treat builtin types as keywords
    }

    return TokenType::Identifier; // Default case, can be changed as needed
}

std::optional<char> Lexer::peek(int offset) const
{
    //IC(currentIndex, currentLine,offset);
    if (currentIndex + offset < sourceCode[currentLine-1].length())
    {
        return sourceCode[currentLine-1][currentIndex+offset];
    }
    return std::nullopt;
}

void Lexer::resetValues()
{
    currentTokenType = TokenType::None; // Reset the current token type for the next token
    currentTokenValue = ""; // Reset the current token value for the next token
}

void Lexer::removeEmpty()
{
    this->allTokens.erase(
        std::remove_if(
            this->allTokens.begin(), this->allTokens.end(),
            [](const std::vector<Token>& token) {return token.empty();}
        ),
        this->allTokens.end()
    );
    // Сделано так а не .erase(remove(.begin(), .end(), std::vector<Token>()))
    // Для будущего а то вдруг, хуй знает
}
void Lexer::fail(const std::string& message, const std::string& hint) const
{
    Diagnostic diagnostic;
    diagnostic.message = message;
    diagnostic.hint = hint;
    diagnostic.file = sourcePath;
    diagnostic.line = currentLine;
    if (currentLine >= 1 && currentLine <= static_cast<int>(sourceCode.size())) {
        const std::string& text = sourceCode[currentLine - 1];
        diagnostic.fallbackSource = text;
        // Незакрытый литерал начинается с последней кавычки строки
        const size_t quote = text.find_last_of("\"'");
        if (quote != std::string::npos) { diagnostic.column = static_cast<int>(quote); diagnostic.width = static_cast<int>(text.size() - quote); }
    }
    ErrorEngine::getInstance().fail(diagnostic);
}
