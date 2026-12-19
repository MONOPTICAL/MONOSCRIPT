#include "headers/symantic.h"
#include "../visitors/headers/TypeSymbolVisitor.h"
#include "../includes/ASTDebugger.hpp"
#include "headers/ui.h"

std::shared_ptr<ProgramNode> symanticParseModule(std::shared_ptr<ProgramNode> combinedAST, bool showSymantic, const CLIOptions& options)
{
    // Type checking
    ui::stage("Semantic analysis: checking types, @strict and @pure");
    TypeSymbolVisitor typeSymbolVisitor;
    combinedAST->accept(typeSymbolVisitor);
    typeSymbolVisitor.effectsAnalysis().finish(options);
    
    if (showSymantic && combinedAST) {
        std::cout << "\n--- AST(2) ---\n";
        ASTDebugger::debug(combinedAST);
        std::cout << "--- END AST(2) ---\n";
    }

    return combinedAST;
}