// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Graph_Isomorphism.cpp"
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>

int main()
{
    using Edges = std::vector<std::pair<int, int>>;
    const Edges first{{0, 1}, {1, 2}}, second{{2, 0}, {0, 1}};
    // 向きを保つなら、始点は 0 から 2 へ、中央は 1 から 0 へ移る。
    const auto p = sirkit::graph_isomorphism(3, first, second, true);
    assert(p && *p == std::vector<int>({2, 0, 1}));
    assert(sirkit::is_graph_isomorphism(*p, first, second, true));
    for (int v : *p)
    {
        std::cout << v << '\n';
    }

    const Edges fork{{0, 1}, {0, 2}};
    assert(sirkit::graphs_isomorphic(3, first, fork));
    assert(!sirkit::graphs_isomorphic(3, first, fork, true));
    // 色7の頂点が端から中央へ移る対応は、向きを無視しても使えない。
    const std::vector<int> colors{7, 0, 0};
    assert(!sirkit::graphs_isomorphic(3, first, fork, false, colors, colors));
}
