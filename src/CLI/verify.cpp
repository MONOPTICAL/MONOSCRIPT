#include "headers/cli.h"
#include "headers/ui.h"
#include "../errors/headers/ErrorEngine.h"
#include "../parser/headers/AST.h"
#ifdef MS_MONOSAFE
#include <monosafe/verify.h>
#endif

void verifyContracts(const ProgramNode& program, const CLIOptions& options) {
    auto& diagnostics = ErrorEngine::getInstance();
#ifdef MS_MONOSAFE
    using monosafe::Verdict;
    monosafe::Report report;
    try {
        report = monosafe::analyze(program, ui::stage);
    } catch (const std::exception& e) {
        diagnostics.fail({.message = std::string("MONOSAFE analysis failed: ") + e.what()});
    }
    if (options.verbose) for (const auto& summary : report.activeEffects) {
        std::string names;
        for (const auto& e : summary.effects) names += (names.empty() ? "" : ", ") + e;
        diagnostics.note("Effects of " + summary.function + ": " + names, summary.line);
    }
    unsigned proven = 0, possible = 0, unknown = 0;
    for (const auto& f : report.findings) {
        std::string hint = f.contractLine < 0 ? "" : "Contract at " + diagnostics.location(f.contractLine);
        if (!f.witness.empty()) hint += (hint.empty() ? "" : ", ") + std::string("example: ") + f.witness;
        if (f.verdict == Verdict::Caught) {
            if (options.verbose) diagnostics.note("Caught contract panic: " + f.description, f.line, f.column);
            continue;
        }
        if (f.verdict == Verdict::Proven) {
            ++proven;
            if (options.verbose) diagnostics.note("Proven: " + f.description, f.line, f.column);
            continue;
        }
        const bool uncertain = f.verdict == Verdict::Unknown;
        const std::string prefix = uncertain ? "Unresolved: " : f.verdict == Verdict::Possible ?
            "Possible violation of " : f.contractLine < 0 ? "Safety violation: " : "Contract violation: ";
        if (f.native) hint += (hint.empty() ? "" : ". ") + std::string("Native memory access has no automatic bounds check");
        if (options.verifyStrict || f.verdict == Verdict::Violated)
            diagnostics.reportWithHint(f.line, f.column, "", prefix + f.description, hint);
        if (uncertain) ++unknown; else ++possible;
        if (!uncertain || f.native || options.verbose)
            diagnostics.warn(f.line, f.column, prefix + f.description, hint);
    }
    if (options.verbose) diagnostics.note(std::string(report.souffle ? "Souffle" : "Native CFG") + ": " +
        std::to_string(report.reachable) + "/" + std::to_string(report.nodes) + " reachable nodes, " +
        std::to_string(report.edges) + " edges, " + std::to_string(report.calls) + " call edges, " +
        std::to_string(report.dependencies) + " data dependencies");
    diagnostics.note("MONOSAFE: " + std::to_string(proven) + " proven, " + std::to_string(possible) +
        " possible violation" + (possible == 1 ? "" : "s") + ", " + std::to_string(unknown) +
        " unknown (runtime contracts retained)");
#else
    diagnostics.fail({.message = "--verify requires MONOSAFE", .hint = "Install Z3 development files and build with -DMS_MONOSAFE=ON"});
#endif
}
