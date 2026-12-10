// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

int main() {
    int left{}, right{}, m{};
    if (!(verify_in >> left >> right >> m)) return 0;
    const int vertices = left + right;
    // 頂点数に対して辺が極端に少なければ、登場した頂点だけをソートする。
    const bool use_sort = vertices > 8 * m;
    // 左右の頂点数が近い疎な入力では、頂点番号を添字として使える。
    const bool buffered = use_sort || (vertices >= 4096 && m <= vertices &&
                                      std::min(left, right) >= std::max(left, right) / 2);
    bool compress = buffered;
    bool omit_isolated = false;
    std::vector<std::pair<int, int>> input;
    std::vector<int> left_ids, right_ids;
    std::vector<int> left_index, right_index;
    if (use_sort) {
        input.resize(m);
        left_ids.reserve(m);
        right_ids.reserve(m);
        for (auto& [from, to] : input) {
            verify_in >> from >> to;
            left_ids.push_back(from);
            right_ids.push_back(to);
        }
        std::sort(left_ids.begin(), left_ids.end());
        left_ids.erase(std::unique(left_ids.begin(), left_ids.end()), left_ids.end());
        std::sort(right_ids.begin(), right_ids.end());
        right_ids.erase(std::unique(right_ids.begin(), right_ids.end()), right_ids.end());
        for (auto& [from, to] : input) {
            from = static_cast<int>(std::lower_bound(left_ids.begin(), left_ids.end(), from) - left_ids.begin());
            to = static_cast<int>(std::lower_bound(right_ids.begin(), right_ids.end(), to) - right_ids.begin());
        }
    } else if (buffered) {
        left_index.resize(left);
        right_index.resize(right);
        input.resize(m);
        for (auto& [from, to] : input) {
            verify_in >> from >> to;
            ++left_index[from];
            right_index[to] = 1;
        }
        const auto isolated_left = std::count(left_index.begin(), left_index.end(), 0);
        const auto isolated = isolated_left + std::count(right_index.begin(), right_index.end(), 0);
        const auto low_degree = std::count_if(left_index.begin(), left_index.end(),
                                              [](int degree) { return degree == 1 || degree == 2; });
        // 次数の低い左頂点が多ければ、番号を詰めずに孤立点につながる辺だけを省く。
        const bool too_many_low_degree = low_degree > (left - isolated_left) / 2;
        const bool worthwhile = isolated >= vertices / 16;
        compress = worthwhile && !too_many_low_degree;
        omit_isolated = worthwhile && !compress;
        if (compress) {
            for (int v = 0; v < left; ++v) {
                if (left_index[v] == 0) continue;
                left_index[v] = static_cast<int>(left_ids.size());
                left_ids.push_back(v);
            }
            for (int v = 0; v < right; ++v) {
                if (right_index[v] == 0) continue;
                right_index[v] = static_cast<int>(right_ids.size());
                right_ids.push_back(v);
            }
            for (auto& [from, to] : input) {
                from = left_index[from];
                to = right_index[to];
            }
        }
    }
    if (compress) {
        left = static_cast<int>(left_ids.size());
        right = static_cast<int>(right_ids.size());
    }
    const int source = left + right, sink = source + 1;
    MaxFlowGraph<int> network(sink + 1);
    network.reserve_edges(static_cast<std::size_t>(left) + right + m);
    for (int i = 0; i < left; ++i)
        if (!omit_isolated || left_index[i] != 0) network.add_edge(source, i, 1);
    for (int i = 0; i < right; ++i)
        if (!omit_isolated || right_index[i] != 0) network.add_edge(left + i, sink, 1);
    const int first = static_cast<int>(network.edge_count());
    for (int i = 0; i < m; ++i) {
        int from{}, to{};
        if (buffered) {
            from = input[i].first;
            to = input[i].second;
        } else verify_in >> from >> to;
        network.add_edge(from, left + to, 1);
    }
    verify_out << network.flow(source, sink, std::min(left, right)) << '\n';
    for (int i = 0; i < m; ++i) {
        const auto edge = network.get_edge(first + i);
        if (edge.flow) {
            if (compress) verify_out << left_ids[edge.from] << ' ' << right_ids[edge.to - left] << '\n';
            else verify_out << edge.from << ' ' << edge.to - left << '\n';
        }
    }
}
