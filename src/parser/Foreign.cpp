#include "headers/Parser.h"

std::shared_ptr<ASTNode> Parser::parseExtern() {
    int indent = getIndentLevel(lines[lineIndex]);
    if (indent) throwError("extern must be declared at module level");
    advance(); advance();
    consume(TokenType::RightBracket, "Expected ']' after extern");
    auto ns = std::make_shared<NamespaceNode>();
    ns->name = current().value;
    consume(TokenType::Identifier, "Expected namespace name");
    consume(TokenType::LeftParen, "Expected a library name in parentheses");
    auto library = current().value;
    consume(TokenType::String, "Expected a quoted library name");
    library = library.substr(1, library.size()-2);
    if (library.empty() || library.front() == '-' ||
        library.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_+-.") != std::string::npos)
        throwError("Expected a library name, not a path or linker flags");
    consume(TokenType::RightParen, "Expected ')' after library name");
    if (!isEndOfLine()) throwError("Unexpected token after extern declaration");
    auto body = std::make_shared<BlockNode>();
    while (lineIndex + 1 < lines.size() && getIndentLevel(lines[lineIndex+1]) > indent) {
        nextLine();
        tokenIndex = getIndentLevel(lines[lineIndex]);
        if (isEndOfLine()) continue;
        if (tokenIndex != indent + 1) throwError("External functions have no body");
        body->statements.push_back(parseFunction(library));
    }
    if (body->statements.empty()) throwError("Expected at least one external function");
    ns->body = body;
    return ns;
}

std::shared_ptr<ASTNode> Parser::parseCStruct(const std::string& name) {
    int indent = getIndentLevel(lines[lineIndex]);
    advance();
    consume(TokenType::LeftParen, "Expected @repr(C)");
    if (current().value != "C") throwError("Expected @repr(C)");
    advance();
    consume(TokenType::RightParen, "Expected @repr(C)");
    if (!isEndOfLine()) throwError("Unexpected token after @repr(C)");
    auto body = std::make_shared<BlockNode>();
    while (lineIndex + 1 < lines.size() && getIndentLevel(lines[lineIndex+1]) > indent) {
        nextLine();
        tokenIndex = getIndentLevel(lines[lineIndex]);
        if (isEndOfLine()) continue;
        if (tokenIndex != indent + 1) throwError("Expected a C field");
        auto type = getFullType();
        auto field = std::make_shared<VariableAssignNode>(current().value, false, type, nullptr);
        field->line = lineIndex; field->column = tokenIndex;
        consume(TokenType::Identifier, "Expected field name");
        if (match(TokenType::LeftBracket)) {
            auto n = current().value;
            if (n.empty() || n.size() > 7 || n.find_first_not_of("0123456789") != std::string::npos || std::stoi(n) < 1)
                throwError("Invalid fixed array length");
            field->fixedCount = std::stoi(n);
            advance();
            consume(TokenType::RightBracket, "Expected ']'");
        }
        if (!isEndOfLine()) throwError("C fields are zero-initialized");
        body->statements.push_back(field);
    }
    if (body->statements.empty()) throwError("Expected C fields");
    auto structure = std::make_shared<StructNode>(name, body);
    structure->reprC = true;
    return structure;
}
