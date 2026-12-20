// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Common_Interval_Decomposition.cpp
// 参考: I. Belghiti, M. Habib, A general method for common intervals
// (https://arxiv.org/abs/1309.7141) の商と分解木。区間探索を含むコードは独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/common_interval_decomposition.md
//
// API一覧
// common_interval_decomposition(permutation): 0..N-1の順列の強区間木を、親が先の順序で返す。O(N)時間・領域。
// CommonIntervalNode: 位置[left,right)、値[value_begin,value_end)、親parent（根は-1）、種類kind。
// 順列の部分区間の値が連続し、他の連続値区間と包含・互いに素であるとき強区間という。
// CommonIntervalKind: leaf（1要素）、increasing/decreasing（子の値区間が順/逆順）、prime（それ以外）。
// 空列は空。通常版で範囲外や重複値はinvalid_argument。節の添字はint。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COMMON_INTERVAL_DECOMPOSITION_DEFINED
#define SIRKIT_COMMON_INTERVAL_DECOMPOSITION_DEFINED

enum class CommonIntervalKind
{
    leaf,
    increasing,
    decreasing,
    prime,
};

struct CommonIntervalNode
{
    int left;
    int right;
    int value_begin;
    int value_end;
    int parent;
    CommonIntervalKind kind;
};

namespace detail
{
inline int CommonIntervalSize(std::size_t count)
{
    constexpr auto kMaximum = static_cast<std::size_t>(std::numeric_limits<int>::max() / 2) + 1;
    if (count > kMaximum)
    {
        throw std::length_error("common_interval_decomposition: node indices do not fit in int");
    }
    return static_cast<int>(count);
}

inline std::vector<int> CommonIntervalLimits(std::span<const int> p, int n)
{
    struct Links
    {
        int lower;
        int upper;
    };
    // まず逆順列を作り、値の昇順に位置を双方向リストで結ぶ。n は番兵。
    std::vector<int> limit(n, -1);
    for (int i = 0; i < n; ++i)
    {
        const int x = p[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (x < 0 || x >= n || limit[x] != -1)
        {
            throw std::invalid_argument("common_interval_decomposition: expected a permutation of 0..N-1");
        }
#endif
        limit[x] = i;
    }
    std::vector<Links> path;
    path.reserve(n + 1);
    for (const auto x : p)
    {
        path.push_back({x == 0 ? n : limit[x - 1], x + 1 == n ? n : limit[x + 1]});
    }
    path.push_back({-1, -1});
    // 左から順に除く。残った値のうち p[i] から p[i+1] 側に隣接する値の
    // 位置を記録する。長さ2以上の共通区間が i から始まるなら必ずこの位置を含む。
    for (int i = 0; i + 1 < n; ++i)
    {
        const auto [lower, upper] = path[i];
        limit[i] = p[i + 1] < p[i] ? lower : upper;
        path[lower].upper = upper;
        path[upper].lower = lower;
    }
    limit[n - 1] = n - 1;
    return limit;
}

} // namespace detail

inline std::vector<CommonIntervalNode> common_interval_decomposition(std::span<const int> permutation)
{
    if (permutation.empty())
    {
        return {};
    }
    const int n = detail::CommonIntervalSize(permutation.size());
    const auto limit = detail::CommonIntervalLimits(permutation, n);
    struct Interval
    {
        int left, low, high;
        CommonIntervalKind kind;
    };
    std::vector<Interval> raw;
    raw.reserve(n - 1);

    // 右端の候補で森を区切る。各ブロックで値を覆う最小の半開区間を [low,high)
    // とし、複数の根を含むときだけ several を立てる。先頭ブロックは末尾に置く。
    struct Block
    {
        int right, low, high;
        bool several;
    };
    std::vector<Block> blocks;
    blocks.reserve(n);
    for (int l = n - 1; l >= 0; --l)
    {
        const int x = permutation[l];
        Block current{l + 1, x, x + 1, false};
        // limit[l] を含まない右端は、左に延ばしても使えない。右端 n は必ず残る。
        while (!blocks.empty() && blocks.back().right <= limit[l])
        {
            const auto tail = blocks.back();
            blocks.pop_back();
            auto &last = blocks.back();
            last.several = true;
            last.low = std::min(last.low, tail.low);
            last.high = std::max(last.high, tail.high);
        }
        // 近い候補から順に結合する。値の抜けは候補より右にはないので、
        // 一度失敗したら、さらに右の候補もこの左端では共通区間にならない。
        while (!blocks.empty())
        {
            const auto block = blocks.back();
            const int low = std::min(block.low, current.low);
            const int high = std::max(block.high, current.high);
            if (high - low != block.right - l)
            {
                break;
            }
            blocks.pop_back();
            auto kind = CommonIntervalKind::prime;
            if (!block.several)
            {
                kind = current.low == low ? CommonIntervalKind::increasing : CommonIntervalKind::decreasing;
            }
            raw.push_back({l, low, high, kind});
            current = {block.right, low, high, false};
        }
        blocks.push_back(current);
    }

    // 内部節を逆順に読むと左端の小さい順で、同じ左端なら親から先に現れる。
    // 同じ向きの線形節をまとめながら各位置の葉を挿入する。
    std::vector<CommonIntervalNode> result;
    result.reserve(static_cast<std::size_t>(n) + raw.size());
    int parent = -1;
    for (int l = 0; l < n; ++l)
    {
        while (parent >= 0 && result[parent].right == l)
        {
            parent = result[parent].parent;
        }
        while (!raw.empty() && raw.back().left == l)
        {
            const auto [left, low, high, kind] = raw.back();
            raw.pop_back();
            if (parent >= 0 && kind != CommonIntervalKind::prime && result[parent].kind == kind)
            {
                continue;
            }
            result.push_back({left, left + (high - low), low, high, parent, kind});
            parent = static_cast<int>(result.size()) - 1;
        }
        result.push_back({l, l + 1, permutation[l], permutation[l] + 1, parent, CommonIntervalKind::leaf});
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
