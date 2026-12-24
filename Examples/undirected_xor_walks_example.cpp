// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Undirected_Xor_Walks.cpp"

#include <array>
#include <cassert>

int main()
{
    const std::array edges{sirkit::XorWalkEdge{0, 1, 6}, sirkit::XorWalkEdge{1, 2, 7},
                           sirkit::XorWalkEdge{0, 2, 4}};
    const sirkit::UndirectedXorWalks walks(4, edges);
    assert(walks.size() == 4 && !walks.empty());
    assert(walks.component_count() == 2 && walks.component_size(1) == 3);
    assert(walks.connected(0, 2) && !walks.connected(0, 3));
    // 0 → 1 → 2 なら 6 XOR 7 = 1、0 → 2 なら 4。閉路の XOR は 5。
    assert(walks.xor_rank(0) == 1);
    assert(walks.kth_xor(0, 2, 0) == 1 && walks.kth_xor(0, 2, 1) == 4);
    assert(!walks.kth_xor(0, 2, 2));
    assert(walks.min_xor(0, 2) == 1);
    assert(walks.max_xor(0, 2) == 4);
    assert(walks.attainable(0, 2, 4));
    assert(!walks.min_xor(0, 3));
    // 連結な3組の最小値は、(0,1) が 3、(0,2) が 1、(1,2) が 2。
    assert(walks.pair_count() == 3);
    assert(walks.count_pairs_below(2) == 1);
    assert(walks.count_pairs_equal(2) == 1);
    assert(walks.count_pairs_in(2, 3) == 2);
    assert(walks.count_pairs_at_most(2) == 2);
}
