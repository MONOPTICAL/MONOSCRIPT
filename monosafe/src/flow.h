#pragma once
#include "AST.h"
#include <monosafe/verify.h>

namespace monosafe {
struct Flow {
    std::set<const FunctionNode*> active;
    std::set<const FunctionNode*> caughtLambdas;
    std::map<const CallNode*, std::vector<const FunctionNode*>> callbacks;
    std::set<const ASTNode*> reachable;
    std::map<const ASTNode*, std::set<std::string>> changed;
    std::set<const ASTNode*> effects;
};
Flow buildFlow(const std::vector<const FunctionNode*>& functions, Report& report, const Progress& progress);
}
