// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Terminal_Subtree_Counts.cpp"
#include "../Graph/Virtual_Tree.cpp"

#include <array>
#include <cassert>
#include <utility>
#include <vector>

int main()
{
    using Node = sirkit::TerminalSubtreeNode;
    const std::array star{Node{-1, false}, Node{0, true}, Node{0, true}, Node{0, true}};
    assert(sirkit::count_terminal_subtrees(star) == 7);
    assert(sirkit::count_terminal_subtrees(star, 6) == 1);

    const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {1, 3}, {3, 4}};
    const sirkit::VirtualTree tree(5, edges);
    const auto nodes = tree.build(std::array{0, 2, 4});
    assert(sirkit::count_terminal_subtrees(nodes) == 7);
    assert(sirkit::count_terminal_subtrees(tree.build({})) == 0);
}
