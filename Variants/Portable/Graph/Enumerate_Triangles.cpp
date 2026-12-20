// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Enumerate_Triangles.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/enumerate_triangles.md
//
// API一覧
// enumerate_triangles(n,edges,visit): 単純無向グラフの各三角形についてvisit(u,v,w)を1回呼ぶ。
// 頂点番号は[0,n)。自己辺・重複辺は不可。列挙順と引数の順序は任意。
// コールバックを除きO(n+m√m)時間・O(n+m)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ENUMERATE_TRIANGLES_DEFINED
#define SIRKIT_ENUMERATE_TRIANGLES_DEFINED

template <class Visit>
void enumerate_triangles(int n, std::span<const std::pair<int, int>> edges, Visit &&visit)
{
    if (n < 0)
    {
        throw std::length_error("enumerate_triangles: negative vertex count");
    }
    struct Row
    {
        std::size_t start = 0;
        int degree = 0, count = 0;
    };
    std::vector<Row> rows(n);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("enumerate_triangles: vertex out of range");
        }
        if (u == v)
        {
            throw std::invalid_argument("enumerate_triangles: self loop");
        }
#endif
        ++rows[u].degree;
        ++rows[v].degree;
    }

    // 次数が2未満の頂点は三角形に入らない。葉を除いても残る辺の本数を下から抑える。
    std::size_t active = 0;
    std::size_t leaves = 0;
    for (const auto &row : rows)
    {
        active += row.degree >= 2;
        leaves += row.degree == 1;
    }
    if (active < 3) return;
    const auto words = (active + 63) / 64;
    // 密な場合は頂点番号の昇順に向け、出先の共通部分を64頂点ずつ調べる。
    if (edges.size() > leaves && words + words / 3 <= (edges.size() - leaves) / active)
    {
        std::vector<int> vertices;
        vertices.reserve(active);
        for (int u = 0; u < n; ++u)
        {
            if (rows[u].degree < 2) continue;
            rows[u].start = vertices.size();
            vertices.push_back(u);
        }
        std::vector<std::uint64_t> masks(active * words);
        for (auto [u, v] : edges)
        {
            if (rows[u].degree < 2 || rows[v].degree < 2) continue;
            if (u > v) std::swap(u, v);
            const auto j = rows[v].start;
            masks[rows[u].start * words + j / 64] |= std::uint64_t{1} << (j % 64);
        }
        const auto emit = [&](int u, int v, int w) { visit(u, v, w); };
        for (std::size_t i = 0; i < active; ++i)
        {
            const auto *a = masks.data() + i * words;
            for (auto k = i / 64; k < words; ++k)
            {
                for (auto neighbors = a[k]; neighbors; neighbors &= neighbors - 1)
                {
                    const auto j = 64 * k + std::countr_zero(neighbors);
                    const auto *b = masks.data() + j * words;
                    for (auto t = k; t < words; ++t)
                    {
                        auto common = a[t] & b[t];
                        if (common == UINT64_MAX)
                        {
                            for (int bit = 0; bit < 64; ++bit)
                                emit(vertices[i], vertices[j], vertices[64 * t + bit]);
                        }
                        else
                        {
                            for (; common; common &= common - 1)
                                emit(vertices[i], vertices[j], vertices[64 * t + std::countr_zero(common)]);
                        }
                    }
                }
            }
        }
        return;
    }
    // 疎な場合は次数と頂点番号の順に向ける。各頂点の次数分を一括確保する。
    std::size_t capacity = 0;
    for (auto &row : rows)
    {
        row.start = capacity;
        if (row.degree >= 2) capacity += row.degree;
    }
    std::vector<int> forward(capacity);
    for (auto [u, v] : edges)
    {
        if (rows[u].degree < 2 || rows[v].degree < 2) continue;
        if (std::pair{rows[v].degree, v} < std::pair{rows[u].degree, u})
        {
            std::swap(u, v);
        }
        auto &row = rows[u];
        forward[row.start + row.count++] = v;
    }
    const auto neighbors = [&](int v)
    {
        return std::span<const int>(forward).subspan(rows[v].start, rows[v].count);
    };
    std::vector<int> marked(n, -1);
    for (int u = 0; u < n; ++u)
    {
        if (rows[u].count < 2) continue;
        for (int v : neighbors(u))
        {
            marked[v] = u;
        }
        for (int v : neighbors(u))
        {
            for (int w : neighbors(v))
            {
                if (marked[w] == u)
                {
                    visit(u, v, w);
                }
            }
        }
    }
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
