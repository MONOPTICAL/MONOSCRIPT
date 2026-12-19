#include "datalog.h"
#include <souffle/SouffleInterface.h>
#include <stdexcept>

namespace souffle { SouffleProgram* newInstance_msflow(); }

namespace monosafe {
void solveFlow(Facts& f) {
    using namespace souffle;
    std::unique_ptr<SouffleProgram> program(newInstance_msflow());
    auto relation = [&](const char* name) -> Relation& {
        auto* r = program->getRelation(name);
        if (!r) throw std::runtime_error(std::string("Missing Souffle relation ") + name);
        return *r;
    };
    auto input = [&](const char* name, const Pairs& pairs) {
        auto& r = relation(name);
        for (auto [a,b] : pairs) {
            tuple row(&r);
            row << RamSigned(a) << RamSigned(b);
            r.insert(row);
        }
    };
    auto& entry = relation("Entry");
    for (int id : f.entry) {
        tuple row(&entry);
        row << RamSigned(id);
        entry.insert(row);
    }
    input("Edge", f.edge);
    input("Owner", f.owner);
    input("Inside", f.inside);
    input("Invoke", f.invoke);
    input("Read", f.read);
    input("Write", f.write);
    program->run();
    for (auto& row : relation("Reach")) f.reach.insert(row[0]);
    auto output = [&](const char* name, Pairs& pairs) {
        for (auto& row : relation(name)) pairs.emplace(row[0], row[1]);
    };
    output("Changed", f.changed);
    output("Calls", f.calls);
    output("Depends", f.depends);
}
}
