#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 1dbc9000fcc702411f7dc1b17cfc5af2a7f2d6327ca48f2db08e6f8ba64fde0a
// Verify: https://judge.yosupo.jp/problem/euclidean_mst
// Submission: https://judge.yosupo.jp/submission/427697

// Library: Geometry/Euclidean_MST_3D.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Borůvka法と同一成分の部分木の除外）: Prokopenko, Sao, Lebrun-Grandié,
// A single-tree algorithm to compute the Euclidean minimum spanning tree on GPUs
// https://doi.org/10.1145/3545008.3546185 。整数点を扱う逐次版として独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/euclidean_mst_3d.md
//
// API一覧
// EuclideanMstPoint3D{x,y,z}: 各座標の絶対値が10^9以下の3次元整数点。
// euclidean_mst_3d(points): ユークリッド距離の総和が最小の全域木を返す。0点・1点なら空。
// EuclideanMst3DEdge{from,to,distance_squared}: 元の点の0始まり添字と距離の二乗。
// 重複点も別の頂点とする。from < toとし、(distance_squared,from,to)の辞書順で辺を選んで返す。
// 範囲外の座標はstd::out_of_range。SKIP_RUNTIME_CHECKSを定義した場合も座標の制約を守る。
// 点数をnとして最悪O(1+n^2 log(n+1))時間・O(n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EUCLIDEAN_MST_POINT_3D_DEFINED
#define SIRKIT_EUCLIDEAN_MST_POINT_3D_DEFINED
struct EuclideanMstPoint3D
{
    std::int64_t x, y, z;
};
#endif

#ifndef SIRKIT_EUCLIDEAN_MST_3D_EDGE_DEFINED
#define SIRKIT_EUCLIDEAN_MST_3D_EDGE_DEFINED
struct EuclideanMst3DEdge
{
    std::size_t from, to;
    std::uint64_t distance_squared;
};
#endif

#ifndef SIRKIT_EUCLIDEAN_MST_3D_SEARCH_DEFINED
#define SIRKIT_EUCLIDEAN_MST_3D_SEARCH_DEFINED
namespace detail
{
class EuclideanMst3DSearch
{
    using Coordinates = std::array<std::int32_t, 3>;
    using Edge = EuclideanMst3DEdge;
    static constexpr std::size_t kMixed = std::numeric_limits<std::size_t>::max();

    struct Site
    {
        Coordinates p;
        std::size_t id, component;
    };
    struct Node
    {
        Coordinates low, high;
        std::size_t first, last, right, component;
    };

    std::vector<Site> sites_;
    std::vector<Node> nodes_;
    std::vector<Edge> best_;
    std::vector<std::size_t> next_;

    template <std::integral T>
    static std::int32_t coordinate(T value)
    {
        static_assert(sizeof(T) <= sizeof(std::int64_t));
#ifndef SKIP_RUNTIME_CHECKS
        constexpr std::int64_t kLimit = 1'000'000'000;
        if (value > kLimit || static_cast<std::int64_t>(value) < -kLimit)
        {
            throw std::out_of_range("euclidean_mst_3d: coordinate out of range");
        }
#endif
        return static_cast<std::int32_t>(value);
    }

    static bool less(const Edge &a, const Edge &b)
    {
        return std::tie(a.distance_squared, a.from, a.to) < std::tie(b.distance_squared, b.from, b.to);
    }

    static std::uint64_t square(std::int64_t x)
    {
        return static_cast<std::uint64_t>(x * x);
    }

    static std::uint64_t distance(const Site &a, const Site &b)
    {
        return square(a.p[0] - b.p[0]) + square(a.p[1] - b.p[1]) + square(a.p[2] - b.p[2]);
    }

    static Edge edge(const Site &a, const Site &b, std::uint64_t dist)
    {
        return {std::min(a.id, b.id), std::max(a.id, b.id), dist};
    }

    bool monotone() const
    {
        // xはソート済み。yとzもそれぞれ単調なら、隣り合う点だけを結べばよい。
        for (int d = 1; d < 3; ++d)
        {
            const bool increasing = sites_.front().p[d] <= sites_.back().p[d];
            for (std::size_t i = 1; i < sites_.size(); ++i)
            {
                const auto a = sites_[i - 1].p[d], b = sites_[i].p[d];
                if (increasing ? a > b : a < b)
                {
                    return false;
                }
            }
        }
        return true;
    }

    void prim(std::vector<Edge> &tree)
    {
        const auto n = sites_.size();
        best_.assign(n, Edge{0, 0, std::numeric_limits<std::uint64_t>::max()});
        for (std::size_t i = 1; i < n; ++i)
        {
            const auto &a = sites_[i - 1];
            auto next = i;
            for (auto j = i; j < n; ++j)
            {
                const auto &b = sites_[j];
                const auto candidate = edge(a, b, distance(a, b));
                if (less(candidate, best_[j]))
                {
                    best_[j] = candidate;
                }
                if (less(best_[j], best_[next]))
                {
                    next = j;
                }
            }
            tree.push_back(best_[next]);
            std::swap(sites_[i], sites_[next]);
            std::swap(best_[i], best_[next]);
        }
    }

    static std::uint64_t box_distance(const Coordinates &low, const Coordinates &high, const Node &node)
    {
        std::uint64_t bound = 0;
        for (int d = 0; d < 3; ++d)
        {
            bound += square(std::max(0, std::max(node.low[d] - high[d], low[d] - node.high[d])));
        }
        return bound;
    }

    static std::uint64_t lower_bound_squared(const Coordinates &p, const Node &node)
    {
        return box_distance(p, p, node);
    }

    void partition(std::size_t first, std::size_t mid, std::size_t last, int axis)
    {
        // 分割の偏りが続く場合は、残りをソートして中央値を確定する。
        std::size_t budget = 3 * (last - first);
        auto lo = sites_.begin() + first, hi = sites_.begin() + last, cut = sites_.begin() + mid;
        while (hi - lo > 16 && static_cast<std::size_t>(hi - lo) <= budget)
        {
            budget -= hi - lo;
            const auto a = lo->p[axis], b = (hi - 1)->p[axis];
            const auto p = std::clamp((lo + (hi - lo) / 2)->p[axis], std::min(a, b), std::max(a, b));
            auto split = std::partition(lo, hi, [=](const Site &site) { return site.p[axis] < p; });
            if (cut < split)
            {
                hi = split;
            }
            else
            {
                lo = std::partition(split, hi, [=](const Site &site) { return site.p[axis] == p; });
                if (cut <= lo)
                {
                    return;
                }
            }
        }
        std::sort(lo, hi, [axis](const Site &a, const Site &b) { return a.p[axis] < b.p[axis]; });
    }

    std::size_t build(std::size_t first, std::size_t last, std::size_t leaf_size)
    {
        const std::size_t index = nodes_.size();
        Node box{sites_[first].p, sites_[first].p, first, last, 0, kMixed};
        for (auto i = first + 1; i < last; ++i)
        {
            for (int d = 0; d < 3; ++d)
            {
                box.low[d] = std::min(box.low[d], sites_[i].p[d]);
                box.high[d] = std::max(box.high[d], sites_[i].p[d]);
            }
        }
        nodes_.push_back(box);
        if (last - first > leaf_size)
        {
            int axis = 0;
            for (int d = 1; d < 3; ++d)
            {
                if (box.high[d] - box.low[d] > box.high[axis] - box.low[axis])
                {
                    axis = d;
                }
            }
            const auto mid = first + (last - first) / 2;
            partition(first, mid, last, axis);
            build(first, mid, leaf_size);
            const auto right = build(mid, last, leaf_size);
            nodes_[index].right = right;
        }
        return index;
    }

    void mark_components()
    {
        // 親よりも子の添字が大きいので、末尾から走査すれば子の情報がそろう。
        for (auto i = nodes_.size(); i-- > 0;)
        {
            auto &node = nodes_[i];
            if (node.right)
            {
                const auto left = nodes_[i + 1].component;
                node.component = left == nodes_[node.right].component ? left : kMixed;
            }
            else
            {
                node.component = sites_[node.first].component;
                for (auto j = node.first + 1; j < node.last; ++j)
                {
                    if (sites_[j].component != node.component)
                    {
                        node.component = kMixed;
                        break;
                    }
                }
            }
        }
    }

    void search(const Site &a, std::size_t index, const Edge &best)
    {
        const auto &node = nodes_[index];
        if (!node.right)
        {
            for (auto i = node.first; i < node.last; ++i)
            {
                const auto &b = sites_[i];
                if (a.component == b.component)
                {
                    continue;
                }
                const auto dist = distance(a, b);
                if (dist > best.distance_squared)
                {
                    continue;
                }
                const auto candidate = edge(a, b, dist);
                // 探索方向にかかわらず、両成分の上限と接続先を更新する。
                const auto from = a.component;
                const auto to = b.component;
                if (less(candidate, best_[to]))
                {
                    best_[to] = candidate;
                    next_[to] = from;
                }
                if (less(candidate, best_[from]))
                {
                    best_[from] = candidate;
                    next_[from] = to;
                }
            }
            return;
        }
        auto l = index + 1, r = node.right;
        auto dl = lower_bound_squared(a.p, nodes_[l]), dr = lower_bound_squared(a.p, nodes_[r]);
        if (dr < dl)
        {
            std::swap(l, r);
            std::swap(dl, dr);
        }
        if (dl <= best.distance_squared && nodes_[l].component != a.component)
        {
            search(a, l, best);
        }
        if (dr <= best.distance_squared && nodes_[r].component != a.component)
        {
            search(a, r, best);
        }
    }

    static std::uint64_t box_distance(const Node &a, const Node &b)
    {
        return box_distance(a.low, a.high, b);
    }

    static std::int32_t width(const Node &a)
    {
        return std::max({a.high[0] - a.low[0], a.high[1] - a.low[1], a.high[2] - a.low[2]});
    }

    // 少なくとも一方の部分木が、bestに対応する成分だけを含む。
    // 広い箱を分割して、狭い箱との距離の下限を高める。
    void search_pair(std::size_t i, std::size_t j, const Edge &best)
    {
        if (width(nodes_[i]) < width(nodes_[j]))
        {
            std::swap(i, j);
        }
        const auto &wide = nodes_[i], &other = nodes_[j];
        if (!wide.right)
        {
            for (auto k = wide.first; k < wide.last; ++k)
            {
                const auto &p = sites_[k];
                if (p.component != other.component && lower_bound_squared(p.p, other) <= best.distance_squared)
                {
                    search(p, j, best);
                }
            }
            return;
        }
        auto l = i + 1, r = wide.right;
        auto dl = box_distance(other, nodes_[l]), dr = box_distance(other, nodes_[r]);
        if (dr < dl)
        {
            std::swap(l, r);
            std::swap(dl, dr);
        }
        if (dl <= best.distance_squared && nodes_[l].component != other.component)
        {
            search_pair(l, j, best);
        }
        if (dr <= best.distance_squared && nodes_[r].component != other.component)
        {
            search_pair(r, j, best);
        }
    }

    using Path = std::array<std::size_t, std::numeric_limits<std::size_t>::digits>;

    // 成分が1つにそろった部分木はまとめて調べ、複数の成分が混ざる葉では各点から探す。
    void scan(std::size_t index, Path &siblings, std::size_t depth)
    {
        const auto &node = nodes_[index];
        if (node.right && node.component == kMixed)
        {
            siblings[depth] = node.right;
            scan(index + 1, siblings, depth + 1);
            siblings[depth] = index + 1;
            scan(node.right, siblings, depth + 1);
            return;
        }
        if (node.component != kMixed)
        {
            const auto &best = best_[node.component];
            for (auto d = depth; d-- > 0;)
            {
                const auto other = siblings[d];
                const auto &box = nodes_[other];
                if (box.component != node.component && box_distance(node, box) <= best.distance_squared)
                {
                    search_pair(index, other, best);
                }
            }
            return;
        }
        for (auto j = node.first; j < node.last; ++j)
        {
            const auto &a = sites_[j];
            const auto &best = best_[a.component];
            search(a, index, best);
            for (auto d = depth; d-- > 0;)
            {
                const auto other = siblings[d];
                const auto &box = nodes_[other];
                if (box.component != a.component && lower_bound_squared(a.p, box) <= best.distance_squared)
                {
                    search(a, other, best);
                }
            }
        }
    }

    void connect(std::size_t remaining, std::vector<Edge> &tree)
    {
        const std::size_t leaf_size = remaining <= 256 ? 12 : 24;
        nodes_.reserve(4 * (remaining / leaf_size) + 1);
        build(0, remaining, leaf_size);
        best_.resize(remaining);
        next_.resize(remaining);
        for (std::size_t i = 0; i < remaining; ++i)
        {
            sites_[i].component = i;
        }
        while (remaining > 1)
        {
            mark_components();
            for (const auto &a : sites_)
            {
                best_[a.component].distance_squared = std::numeric_limits<std::uint64_t>::max();
            }
            Path siblings;
            scan(0, siblings, 0);

            // 全順序で最小の辺を指す矢印の閉路は、同じ辺を互いに選ぶ2成分だけ。
            for (std::size_t i = 0; i < sites_.size(); ++i)
            {
                if (sites_[i].component != i)
                {
                    continue;
                }
                if (next_[next_[i]] == i)
                {
                    next_[i] = i;
                }
                else
                {
                    tree.push_back(best_[i]);
                    --remaining;
                }
            }
            for (auto &a : sites_)
            {
                auto root = a.component;
                while (next_[root] != root)
                {
                    root = next_[root];
                }
                while (next_[a.component] != root)
                {
                    const auto parent = next_[a.component];
                    next_[a.component] = root;
                    a.component = parent;
                }
                a.component = root;
            }
        }
    }

  public:
    template <class Points>
    std::vector<Edge> solve(const Points &points)
    {
        const std::size_t n = std::size(points);
        sites_.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto &p = points[i];
            sites_.push_back({{coordinate(p.x), coordinate(p.y), coordinate(p.z)}, i, 0});
        }
        if (n < 2)
        {
            return {};
        }
        std::vector<Edge> tree;
        tree.reserve(n - 1);
        if (n <= 32)
        {
            // 少数の点なら、並べ替えや木の構築をせずPrim法で直接選ぶ。
            prim(tree);
            std::sort(tree.begin(), tree.end(), less);
            return tree;
        }
        const auto before = [](const Site &a, const Site &b) { return std::tie(a.p, a.id) < std::tie(b.p, b.id); };
        if (!std::is_sorted(sites_.begin(), sites_.end(), before))
        {
            std::sort(sites_.begin(), sites_.end(), before);
        }
        std::size_t count = 1;
        for (std::size_t i = 1; i < n; ++i)
        {
            if (sites_[i].p == sites_[count - 1].p)
            {
                tree.push_back({sites_[count - 1].id, sites_[i].id, 0});
            }
            else
            {
                sites_[count++] = sites_[i];
            }
        }
        if (count > 1)
        {
            sites_.resize(count);
            if (monotone())
            {
                for (std::size_t i = 1; i < count; ++i)
                {
                    const auto &a = sites_[i - 1], &b = sites_[i];
                    tree.push_back(edge(a, b, distance(a, b)));
                }
            }
            else
            {
                connect(count, tree);
            }
        }
        if (!std::is_sorted(tree.begin(), tree.end(), less))
        {
            std::sort(tree.begin(), tree.end(), less);
        }
        return tree;
    }
};
} // namespace detail
#endif

#ifndef SIRKIT_EUCLIDEAN_MST_3D_DEFINED
#define SIRKIT_EUCLIDEAN_MST_3D_DEFINED
template <class Points>
[[nodiscard]] std::vector<EuclideanMst3DEdge> euclidean_mst_3d(const Points &points)
{
    return detail::EuclideanMst3DSearch{}.solve(points);
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif

#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<sirkit::EuclideanMstPoint3D> points(n);
    for (auto &p : points)
    {
        verify_in >> p.x >> p.y;
        p.z = 0;
    }
    for (const auto &edge : sirkit::euclidean_mst_3d(points))
    {
        verify_out << edge.from << ' ' << edge.to << '\n';
    }
}
