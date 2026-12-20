// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Complement_Components.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/complement_components.md
//
// API一覧
// complement_components(n,edges): 無向グラフの補グラフの連結成分を頂点列の配列で返す。
// 頂点番号は[0,n)。自己辺・平行辺は結果に影響しない。成分間と成分内の順序は任意。
// 補辺を列挙せずO(n+m)時間・領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COMPLEMENT_COMPONENTS_DEFINED
#define SIRKIT_COMPLEMENT_COMPONENTS_DEFINED

inline std::vector<std::vector<int>> complement_components(int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("complement_components: negative vertex count");
    }
#ifndef SKIP_RUNTIME_CHECKS
    const auto check = [n](int u, int v)
    {
        if (static_cast<unsigned>(u) >= static_cast<unsigned>(n) ||
            static_cast<unsigned>(v) >= static_cast<unsigned>(n))
        {
            throw std::out_of_range("complement_components: vertex out of range");
        }
    };
#endif
    std::vector<std::vector<int>> result;
    const auto size = static_cast<std::size_t>(n);
    const auto words = (size + 63) / 64;
    // 全行を走査しても辺数以下の語数で済む場合は、補辺を64頂点ずつ調べる。
    if (size != 0 && words <= edges.size() / size)
    {
        using Word = std::uint64_t;
        std::vector<Word> adjacency(size * words);
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            check(u, v);
#endif
            const auto a = static_cast<unsigned>(u);
            const auto b = static_cast<unsigned>(v);
            auto &block = adjacency[a * words + b / 64];
            const Word mask = Word{1} << (b % 64);
            if (block & mask)
            {
                continue;
            }
            block |= mask;
            adjacency[b * words + a / 64] |= Word{1} << (a % 64);
        }
        std::vector<Word> unseen(words, ~Word{0});
        unseen.back() >>= words * 64 - size;
        for (std::size_t i = 0; i < words; ++i)
        {
            while (unseen[i])
            {
                const int start = static_cast<int>(64 * i + std::countr_zero(unseen[i]));
                unseen[i] &= unseen[i] - 1;
                auto &component = result.emplace_back(1, start);
                for (std::size_t cursor = 0; cursor < component.size(); ++cursor)
                {
                    const auto *row = adjacency.data() + component[cursor] * words;
                    for (std::size_t j = i; j < words; ++j)
                    {
                        Word found = unseen[j] & ~row[j];
                        unseen[j] &= row[j];
                        while (found)
                        {
                            component.push_back(static_cast<int>(64 * j + std::countr_zero(found)));
                            found &= found - 1;
                        }
                    }
                }
            }
        }
        return result;
    }

    // 入力順のまま次数を集計し、連結性が確定しなければ隣接リストの構築に使う。
    std::vector<std::size_t> offset(size + 1);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        check(u, v);
#endif
        ++offset[u];
        ++offset[v];
    }
    if (size == 0)
    {
        return {};
    }
    const auto [low, high] = std::minmax_element(offset.begin(), offset.end() - 1);
    // 最小次数の頂点と各頂点が、補グラフで直接または共通の隣接点を介してつながる。
    if (*low == 0 || *low + *high < static_cast<std::size_t>(n - 1))
    {
        auto &all = result.emplace_back(n);
        std::iota(all.begin(), all.end(), 0);
        return result;
    }

    std::partial_sum(offset.begin(), offset.end(), offset.begin());
    std::vector<int> adjacency(offset.back());
    for (const auto &[u, v] : edges)
    {
        adjacency[--offset[u]] = v;
        adjacency[--offset[v]] = u;
    }
    std::vector<int> unseen(n), neighbor_of(n, -1);
    std::iota(unseen.begin(), unseen.end(), 0);
    while (!unseen.empty())
    {
        auto &component = result.emplace_back(1, unseen.back());
        unseen.pop_back();
        for (std::size_t cursor = 0; cursor < component.size() && !unseen.empty(); ++cursor)
        {
            const int u = component[cursor];
            for (auto i = offset[u]; i < offset[u + 1]; ++i)
            {
                neighbor_of[adjacency[i]] = u;
            }
            // 元のグラフで隣接する頂点だけを未訪問のまま先頭に詰める。
            std::size_t kept = 0;
            for (int v : unseen)
            {
                if (neighbor_of[v] == u)
                {
                    unseen[kept++] = v;
                }
                else
                {
                    component.push_back(v);
                }
            }
            unseen.resize(kept);
        }
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
