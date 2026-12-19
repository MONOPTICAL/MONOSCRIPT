#pragma once
#include <set>
#include <utility>

namespace monosafe {
using Pairs = std::set<std::pair<int,int>>;
struct Facts {
    std::set<int> entry, reach;
    Pairs edge, owner, inside, invoke, read, write;
    Pairs changed, calls, depends;
};
void solveFlow(Facts& facts);
}
