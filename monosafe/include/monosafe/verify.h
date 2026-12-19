#pragma once
#include <functional>
#include <string>
#include <vector>

class ProgramNode;

namespace monosafe {
enum class Verdict { Proven, Violated, Possible, Unknown, Caught };
struct Finding {
    Verdict verdict;
    int line, column, contractLine;
    std::string description;
    std::string witness;
    bool native = false;
};
struct Report {
    struct EffectSummary {
        std::string function;
        int line;
        std::vector<std::string> effects;
    };
    std::vector<EffectSummary> activeEffects;
    std::vector<Finding> findings;
    size_t nodes = 0, edges = 0, reachable = 0, calls = 0, dependencies = 0;
    bool souffle = false;
};
using Progress = std::function<void(const std::string&)>;
Report analyze(const ProgramNode& program, Progress progress = {}, unsigned timeoutMs = 100);
std::vector<Finding> verify(const ProgramNode& program, unsigned timeoutMs = 100);
}
