// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
int main() {
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::pair<int,int>> edges(m);
    for (auto &[u,v] : edges) verify_in >> u >> v;
    auto ids = general_b_matching(std::vector<int>(n,1), edges);
    verify_out << ids.size() << '\n';
    for (auto i : ids) verify_out << edges[i].first << ' ' << edges[i].second << '\n';
}
