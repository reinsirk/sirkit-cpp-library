#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 7b8af4aaba026d207bc389aeffecec5d64cf4aff076a536d282c5ce79252080f
// Verify: https://yukicoder.me/problems/no/3189
// Submission: https://yukicoder.me/submissions/1207368

// Library: Graph/Tree_Nearest_Marked.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_nearest_marked.md
//
// API一覧
// TreeNearestMarked(graph): 頂点0..n-1の単純無向木。最初はマークなし。O(1+n)時間・領域。
// set_marked(v,marked=true): マークの有無を設定。toggle(v): 反転して新しい状態を返す。各最悪O(log(n+1))。
// nearest(v): 距離が最小のマーク済み頂点と辺数距離を返す。距離が等しければ最小の頂点番号。
// 戻り値はoptional<Result>、Result{vertex,distance}。マークがなければnullopt。最悪O(log(n+1))。
// marked(v)/size(): マークの有無/頂点数。各O(1)。
// コピーした木のマークは独立。コピーはO(1+n)、ムーブ構築はO(1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_UNWEIGHTED_GRAPH_DEFINED
#define SIRKIT_UNWEIGHTED_GRAPH_DEFINED
using Graph = std::vector<std::vector<int>>;
#endif

#ifndef SIRKIT_TREE_NEAREST_MARKED_DEFINED
#define SIRKIT_TREE_NEAREST_MARKED_DEFINED

namespace detail
{
inline void check_tree_nearest_marked_size(std::size_t n)
{
    // 頂点番号と距離は 31 ビット、葉と内部節点を合わせた番号は 32 ビット。
    if (n > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
    {
        throw std::length_error("TreeNearestMarked: vertex count");
    }
}
} // namespace detail

class TreeNearestMarked
{
    using Key = std::int64_t;
    using Id = std::uint32_t;
    static constexpr auto kUnmarked = std::numeric_limits<Key>::max();
    static constexpr auto kRoot = std::numeric_limits<Id>::max();

    // マーク頂点の深さを d、その重鎖への合流点の深さを h とする。
    // 上位 32 ビットで top は d、bottom は d-2h を比較。下位は同距離の頂点番号。
    struct Minima
    {
        Key top = kUnmarked;
        Key bottom = kUnmarked;
        bool operator==(const Minima &) const = default;
    };

    enum class Position : std::uint8_t
    {
        head,
        interior,
        tail
    };

    struct Leaf
    {
        Id link = kRoot;
        int depth = 0;
        // link は更新の開始位置、point は鎖内の現在位置、chain は鎖全体。
        Id point = kRoot;
        Id chain = kRoot;
        int up = -1; // 重鎖の先頭の親
        int batch = -1;
        Position position = Position::interior;
        std::uint8_t bit = 0;
        bool marked = false;
        bool siblings = false;
    };

    struct Join
    {
        Id link = kRoot;
        // 同じ位置にぶら下がる部分木同士ならその位置の深さ。重鎖方向の結合なら -1。
        int depth;
        Minima child[2];
    };

    struct Vertex
    {
        int parent = -2, size = 1, heavy = -1;
        Id cluster = 0;
        int next = -1;
    };

    struct Batch
    {
        std::uint64_t mask;
        Id start;
    };
    std::vector<Batch> batches_;
    std::vector<int> ids_;
    std::vector<Leaf> leaves_;
    std::vector<Join> joins_;
    Minima root_;

    static constexpr Key pack(int d) noexcept
    {
        return static_cast<Key>(d) << 32;
    }

    static std::vector<int> traversal(const Graph &graph, std::vector<Vertex> &tree, std::vector<Leaf> &leaves)
    {
        std::vector<int> order;
        order.reserve(graph.size());
        // 分岐数の多い頂点を根にすると、近傍の照会が少ない鎖で済む。
        const auto start = static_cast<int>(std::max_element(graph.begin(), graph.end(), [](const auto &a, const auto &b)
                                                             {
                                                                 return a.size() < b.size();
                                                             }) -
                                            graph.begin());
        order.push_back(start);
        tree[start].parent = -1;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto v = order[i];
#ifndef SKIP_RUNTIME_CHECKS
            bool parent_seen = v == start;
#endif
            for (auto u : graph[v])
            {
#ifndef SKIP_RUNTIME_CHECKS
                if (static_cast<std::size_t>(u) >= graph.size())
                {
                    throw std::invalid_argument("TreeNearestMarked: invalid endpoint");
                }
#endif
                if (u == tree[v].parent)
                {
#ifndef SKIP_RUNTIME_CHECKS
                    if (parent_seen)
                    {
                        throw std::invalid_argument("TreeNearestMarked: parallel edges");
                    }
                    parent_seen = true;
#endif
                    continue;
                }
#ifndef SKIP_RUNTIME_CHECKS
                if (tree[u].parent != -2)
                {
                    throw std::invalid_argument("TreeNearestMarked: not a tree");
                }
#endif
                tree[u].parent = v;
                leaves[u].depth = leaves[v].depth + 1;
                order.push_back(u);
            }
#ifndef SKIP_RUNTIME_CHECKS
            if (!parent_seen)
            {
                throw std::invalid_argument("TreeNearestMarked: missing reverse edge");
            }
#endif
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (order.size() != graph.size())
        {
            throw std::invalid_argument("TreeNearestMarked: disconnected");
        }
#endif
        return order;
    }

    // 部分木を結合した二分木。葉は元の頂点番号、内部節点の番号は n から開始。
    // 親へのリンクは 2 × 親の配列添字 + 左右の別。
    Id &link(Id id)
    {
        return id < leaves_.size() ? leaves_[id].link : joins_[id - leaves_.size()].link;
    }

    Id join(Id left, Id right, int depth)
    {
        const Id id = static_cast<Id>(joins_.size());
        link(left) = id * 2;
        link(right) = id * 2 + 1;
        joins_.push_back({kRoot, depth, {}});
        return static_cast<Id>(leaves_.size()) + id;
    }

    // 幅の累積値から各区間の中点を 2 倍した座標を作る。
    // 隣の座標との XOR のビット長が小さい境界から先に結合する。
    struct Builder
    {
        TreeNearestMarked &owner;
        std::vector<std::pair<int, Id>> stack;
        Id last = 0, previous = 0, width = 0;

        void merge(int depth)
        {
            last = owner.join(stack.back().second, last, depth);
            stack.pop_back();
        }

        void append(Id id, int size, int depth)
        {
            const Id point = width * 2 + static_cast<Id>(size);
            if (width != 0)
            {
                int rank = std::bit_width(point ^ previous);
                while (!stack.empty() && stack.back().first < rank)
                {
                    merge(depth);
                }
                stack.emplace_back(rank, last);
            }
            width += size;
            previous = point;
            last = id;
        }

        Id finish(int depth)
        {
            while (!stack.empty())
            {
                merge(depth);
            }
            width = 0;
            return last;
        }
    };

    void collect_leaves(int v, const std::vector<Vertex> &tree, Builder &builder)
    {
        for (int i = tree[v].next; i >= 0;)
        {
            const Id first = i;
            const Id start = static_cast<Id>(ids_.size());
            int count = 0;
            do
            {
                auto &leaf = leaves_[i];
                leaf.batch = static_cast<int>(batches_.size());
                leaf.up = v;
                leaf.bit = static_cast<std::uint8_t>(count++);
                ids_.push_back(i);
                i = tree[i].next;
            } while (i >= 0 && count < 64);
            builder.append(first, count, leaves_[v].depth);
            batches_.push_back({0, start});
        }
    }

    void collect_chain(int v, std::vector<Vertex> &tree, Builder &builder)
    {
        // 位置を表す節点が自分自身なら軽い子はいない。連続する部分をまとめる。
        auto straight = [&](int u)
        {
            return tree[u].cluster == static_cast<Id>(u);
        };
        for (int u = v; u >= 0;)
        {
            const auto &piece = tree[u];
            // 残りが 2 頂点なら通常の結合も 1 回で済む。
            if (piece.size >= 3 && straight(u) && straight(piece.heavy))
            {
                const Id start = static_cast<Id>(ids_.size());
                int count = 0;
                do
                {
                    auto &leaf = leaves_[u];
                    leaf.batch = static_cast<int>(batches_.size());
                    leaf.bit = static_cast<std::uint8_t>(count++);
                    leaf.point = piece.cluster;
                    ids_.push_back(u);
                    u = tree[u].heavy;
                } while (u >= 0 && straight(u) && count < 64);
                builder.append(piece.cluster, count, -1);
                batches_.push_back({0, start});
            }
            else
            {
                const int below = piece.heavy < 0 ? 0 : tree[piece.heavy].size;
                builder.append(piece.cluster, piece.size - below, -1);
                u = piece.heavy;
            }
        }
        tree[v].cluster = builder.finish(-1);
        for (int u = v; u >= 0; u = tree[u].heavy)
        {
            auto &leaf = leaves_[u];
            leaf.up = tree[v].parent;
            leaf.chain = tree[v].cluster;
            leaf.position = (u == v ? Position::head : tree[u].heavy < 0 ? Position::tail
                                                                         : Position::interior);
        }
    }

    void build(const Graph &graph)
    {
        std::vector<Vertex> tree(size());
        auto order = traversal(graph, tree, leaves_);
        Builder builder{*this, {}};
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int v = *it;
            auto &node = tree[v];
            if (node.parent >= 0)
            {
                auto &parent = tree[node.parent];
                parent.size += node.size;
                if (parent.heavy < 0 || tree[parent.heavy].size < node.size)
                {
                    parent.heavy = v;
                }
            }
        }
        // 同じ親を持つ軽い葉を頂点番号順につなぐ。マーク済みの最小番号だけが外部に必要。
        for (int i = static_cast<int>(size()) - 1; i >= 0; --i)
        {
            int p = tree[i].parent;
            if (tree[i].size == 1 && p >= 0 && tree[p].heavy != i)
            {
                tree[i].next = std::exchange(tree[p].next, i);
                leaves_[i].siblings = true;
            }
        }
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int v = *it;
            auto &node = tree[v];
            if (leaves_[v].siblings)
            {
                continue;
            }
            const int depth = leaves_[v].depth;
            builder.append(v, 1, depth);
            for (int u : graph[v])
            {
                if (u != node.parent && u != node.heavy && tree[u].size > 1)
                {
                    builder.append(tree[u].cluster, tree[u].size, depth);
                }
            }
            collect_leaves(v, tree, builder);
            node.cluster = builder.finish(depth);
            leaves_[v].point = node.cluster;
            if (node.parent < 0 || tree[node.parent].heavy != v)
            {
                collect_chain(v, tree, builder);
            }
        }
        for (auto &leaf : leaves_)
        {
            if (leaf.siblings)
            {
                continue;
            }
            leaf.point = link(leaf.point);
            leaf.chain = link(leaf.chain);
        }
    }

    void check_vertex(int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(v) >= size())
        {
            throw std::out_of_range("TreeNearestMarked: vertex");
        }
#else
        static_cast<void>(v);
#endif
    }

    Key first(const Batch &batch, std::uint64_t bits) const noexcept
    {
        const int v = ids_[batch.start + std::countr_zero(bits)];
        return pack(leaves_[v].depth) + v;
    }

    Key last(const Batch &batch, std::uint64_t bits) const noexcept
    {
        const int v = ids_[batch.start + (63 - std::countl_zero(bits))];
        return v - pack(leaves_[v].depth);
    }

    void write_marked(int v, bool marked) noexcept
    {
        if (leaves_[v].marked == marked)
        {
            return;
        }
        leaves_[v].marked = marked;
        Minima value;
        auto id = v;
        if (leaves_[v].batch >= 0)
        {
            auto &batch = batches_[leaves_[v].batch];
            const auto bit = std::uint64_t{1} << leaves_[v].bit;
            batch.mask ^= bit;
            // 兄弟なら最初の 1、鎖なら最初と最後の 1 だけが外部から見える。
            const auto earlier = batch.mask & (bit - 1);
            const auto later = batch.mask & ~(bit | (bit - 1));
            if (earlier != 0 && (leaves_[v].siblings || later != 0))
            {
                return;
            }
            id = ids_[batch.start];
            if (batch.mask != 0)
            {
                value.top = first(batch, batch.mask);
                const auto d = pack(leaves_[v].depth);
                value.bottom = leaves_[v].siblings ? value.top - d - d : last(batch, batch.mask);
            }
        }
        else if (marked)
        {
            const auto d = pack(leaves_[v].depth);
            value = {d + v, v - d};
        }
        for (auto link = leaves_[id].link; link != kRoot;)
        {
            auto &node = joins_[link / 2];
            auto &cur = node.child[link % 2];
            if (cur == value)
            {
                return;
            }
            cur = value;
            const auto &other = node.child[1 - link % 2];
            value.top = std::min(value.top, other.top);
            if (node.depth < 0)
            {
                value.bottom = std::min(value.bottom, other.bottom);
            }
            else if (value.top != kUnmarked)
            {
                const auto height = pack(node.depth);
                value.bottom = value.top - height - height;
            }
            link = node.link;
        }
        root_ = value;
    }

public:
    struct Result
    {
        int vertex;
        int distance;
        friend constexpr bool operator==(const Result &a, const Result &b) noexcept
        {
            return a.vertex == b.vertex && a.distance == b.distance;
        }
    };

    explicit TreeNearestMarked(const Graph &graph)
    {
        const auto n = graph.size();
        detail::check_tree_nearest_marked_size(n);
        if (n == 0)
        {
            return;
        }
        leaves_.resize(n);
        joins_.reserve(n - 1);
        build(graph);
    }

    TreeNearestMarked(const TreeNearestMarked &) = default;
    TreeNearestMarked(TreeNearestMarked &&) noexcept = default;
    TreeNearestMarked &operator=(TreeNearestMarked other) noexcept
    {
        ids_.swap(other.ids_);
        batches_.swap(other.batches_);
        leaves_.swap(other.leaves_);
        joins_.swap(other.joins_);
        std::swap(root_, other.root_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return leaves_.size();
    }
    [[nodiscard]] bool marked(int v) const
    {
        check_vertex(v);
        return leaves_[v].marked;
    }
    void set_marked(int v, bool marked = true)
    {
        check_vertex(v);
        write_marked(v, marked);
    }
    bool toggle(int v)
    {
        check_vertex(v);
        const bool marked = !leaves_[v].marked;
        write_marked(v, marked);
        return marked;
    }

    [[nodiscard]] std::optional<Result> nearest(int v) const
    {
        check_vertex(v);
        if (leaves_[v].marked)
        {
            return Result{v, 0};
        }
        // best は距離から照会頂点の深さを引いた値と頂点番号の組。
        // 自身が未マークの葉なら、まず親まで上がってよい。
        auto best = kUnmarked;
        for (int i = leaves_[v].siblings ? leaves_[v].up : v; i >= 0; i = leaves_[i].up)
        {
            const auto &leaf = leaves_[i];
            const auto h = pack(leaf.depth);
            // ここから外側の頂点への経路はこの位置を通る。等距離なら番号も比較する。
            if (best < -h)
            {
                break;
            }
            const auto &chain = leaf.chain == kRoot ? root_ : joins_[leaf.chain / 2].child[leaf.chain % 2];
            if (chain.top == kUnmarked)
            {
                continue;
            }
            if (leaf.position == Position::head)
            {
                best = std::min(best, chain.top - h - h);
                continue;
            }
            if (leaf.position == Position::tail)
            {
                best = std::min(best, chain.bottom);
                continue;
            }
            // 同じマークが両端で最良なら、中間の全位置でも最良。
            // top - bottom の差は 2 倍した合流点の深さで、符号なし 64 ビットで計算。
            if (static_cast<Id>(chain.top) == static_cast<Id>(chain.bottom))
            {
                const auto j = (static_cast<std::uint64_t>(chain.top) - static_cast<std::uint64_t>(chain.bottom)) / 2;
                const auto depth = std::min(static_cast<Key>(j), h);
                best = std::min(best, chain.top - depth - depth);
                continue;
            }
            auto link = leaf.point;
            auto top = kUnmarked;
            if (leaf.batch >= 0)
            {
                const auto &batch = batches_[leaf.batch];
                const auto before = batch.mask & ((std::uint64_t{1} << leaf.bit) - 1);
                const auto after = batch.mask ^ before;
                if (before != 0)
                {
                    best = std::min(best, last(batch, before));
                }
                if (after != 0)
                {
                    top = first(batch, after);
                }
                if (before != 0 && after != 0)
                {
                    best = std::min(best, top - h - h);
                    break;
                }
            }
            else
            {
                top = joins_[link / 2].child[link % 2].top;
            }
            // 自分より前の位置では bottom、後の位置では top を採用。
            while (link != leaf.chain)
            {
                const auto &node = joins_[link / 2];
                if (link % 2 == 1)
                {
                    best = std::min(best, node.child[0].bottom);
                }
                else
                {
                    top = std::min(top, node.child[1].top);
                }
                link = node.link;
            }
            if (top != kUnmarked)
            {
                best = std::min(best, top - h - h);
            }
        }
        if (best == kUnmarked)
        {
            return std::nullopt;
        }
        best += pack(leaves_[v].depth);
        return Result{static_cast<int>(static_cast<Id>(best)), static_cast<int>(best >> 32)};
    }
};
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


int main()
{
    int n{};
    verify_in >> n;
    sirkit::Graph graph(n);
    for (int i = 1; i < n; ++i)
    {
        int u{}, v{};
        verify_in >> u >> v;
        --u;
        --v;
        graph[u].push_back(v);
        graph[v].push_back(u);
    }
    sirkit::TreeNearestMarked tree(graph);
    int queries{};
    verify_in >> queries;
    for (int q = 0; q < queries; ++q)
    {
        int type{}, v{};
        verify_in >> type >> v;
        --v;
        if (type == 1)
        {
            tree.toggle(v);
        }
        else
        {
            verify_out << tree.nearest(v)->distance << '\n';
        }
    }
}
