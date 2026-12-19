#pragma once
#include "../../parser/headers/AST.h"
#include "../../CLI/headers/cli.h"

class EffectAnalysis {
    using Fn = FunctionNode*;
    using Set = std::set<std::string>;
    struct Target {
        Fn function = nullptr;
        std::string parameter;
    };
    struct Edge {
        int line, column;
        Target target;
        std::map<size_t, Target> arguments;
        Set direct;
        std::string name;
    };
    std::map<Fn, std::vector<Edge>> graph;
    std::vector<Fn> order;
    std::map<StructNode*,FunctionNode> defaults;
    std::map<Fn,std::map<std::string,Target>> bindings;
    std::map<Fn,Set> reassigned;
    // Collection identities are declarations and function results. Aliases
    // share all possible writes, including writes seen after the call site.
    using Node = std::shared_ptr<ASTNode>;
    struct Table {
        std::set<Node> aliases;
        std::set<Fn> targets;
        bool opaque = false;
    };
    struct Lookup { Fn caller; Node table; std::shared_ptr<CallNode> site; };
    std::map<Node, Table> tables;
    std::map<Node, Node> origins;
    std::vector<Lookup> lookups;
    void connectTables();
    Fn current = nullptr;
    FunctionNode startup;
    Target resolve(const std::shared_ptr<ASTNode>& value);
public:
    struct Scope {
        Fn& slot;
        Fn previous;
        ~Scope() { slot = previous; }
    };
    Scope enter(FunctionNode& fn);
    Scope enterProgram();
    FunctionNode& initializer(StructNode& record);
    void bind(const std::string& name, const std::shared_ptr<ASTNode>& value);
    void invalidate(const std::string& name);
    void add(ASTNode& site, std::string effect);
    void call(ASTNode& site, Fn fn, const std::vector<std::shared_ptr<ASTNode>>& args, size_t offset = 0);
    void indirect(CallNode& site, std::shared_ptr<ASTNode> value = {});
    void tableRef(ASTNode& expression, const Node& declaration, const std::shared_ptr<TypeNode>& type);
    void tableValue(Node declaration, const Node& value, const std::shared_ptr<TypeNode>& type);
    void tableWrite(const Node& access, const Node& value);
    void finish(const CLIOptions& options);
};
