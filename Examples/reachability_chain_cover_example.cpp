// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Reachability_Chain_Cover.cpp"

#include <array>
#include <cassert>
#include <utility>

int main()
{
    const std::array edges{std::pair{0, 2}, std::pair{1, 2}, std::pair{2, 3}, std::pair{2, 4}};
    const auto proof = sirkit::reachability_chain_certificate(5, edges);
    assert(proof.chains.size() == 2);
    assert(proof.antichain.size() == 2);

    // 必要な結果だけを受け取る場合。
    const auto chains = sirkit::minimum_reachability_chain_cover(5, edges);
    const auto vertices = sirkit::maximum_reachability_antichain(5, edges);
    const auto count = sirkit::minimum_reachability_chain_count(5, edges);
    assert(chains.size() == 2);
    assert(vertices.size() == 2);
    assert(count == 2);
}
