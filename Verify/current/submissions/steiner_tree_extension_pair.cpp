#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: d7d58992308a8ad1a7cbf01b9a9ce2c7e427fc49e5b26bbfa96945023339c49c
// Verify: https://atcoder.jp/contests/abc395/tasks/abc395_g
// Submission: https://atcoder.jp/contests/abc395/submissions/81728812

// Library: Graph/Steiner_Tree_Extension.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（部分集合DP）: https://doi.org/10.1002/net.3230010302
// 参考（端点の追加）: https://atcoder.jp/contests/abc364/editorial/10547
//                    https://atcoder.jp/contests/abc395/editorial/12307
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/steiner_tree_extension.md
//
// API一覧
// SteinerTreeEdge{from,to,weight}: 端点は[0,n)。非負のint64_t重みを持つ無向辺。自己辺・多重辺可。
// SteinerTreeExtension(n,edges,terminals): 固定した端点と追加の頂点を結ぶ木の最小費用を前計算する。
//   n頂点、m辺、固定端点は入力T個、重複を除きk個。入力配列は構築後に破棄できる。
//   F=3^k*n+2^k*(n+m)*log(n+m+1) として O(1+T+F)時間、O(1+2^k*n+m)領域。
// size(): 頂点数。O(1)。cost(v): 頂点vを追加した最小費用。O(1)。
// costs(): 各頂点を1個ずつ追加した最小費用を頂点番号順に返す。O(n+1)時間・領域。
// pair_costs(pairs): 各組の2頂点を追加した最小費用を入力順に返す。q組をr個の始点にまとめて処理。
//   O(1+n+q+r*F)時間、O(1+2^k*n+m+q)追加領域。端点は重複可。
// 費用はoptional<int64_t>。結べないときはnullopt、要求した解が上限を超えるとoverflow_error。
// SIRKIT_DISABLE_SIMDを定義するとAVX2向けの処理とCPU判定を除外できる。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_STEINER_TREE_EDGE_DEFINED
#define SIRKIT_STEINER_TREE_EDGE_DEFINED
struct SteinerTreeEdge
{
    int from;
    int to;
    std::int64_t weight;
};
#endif

#ifndef SIRKIT_STEINER_TREE_EXTENSION_DEFINED
#define SIRKIT_STEINER_TREE_EXTENSION_DEFINED
class SteinerTreeExtension
{
    using Cost = std::uint64_t;
    using Mask = std::size_t;
    using Answer = std::optional<std::int64_t>;
    static constexpr Cost kUnreachable = Cost{1} << std::numeric_limits<std::int64_t>::digits;

    struct Arc
    {
        int to;
        Cost weight;
    };

    struct Workspace
    {
        std::span<const Cost> distances;
        std::vector<int> queue, next;
        std::vector<unsigned char> pending;
        std::vector<std::pair<Cost, int>> heap;
    };

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    bool use_avx2_ = false;
#endif
    std::vector<unsigned char> fixed_;
    std::vector<int> component_;
    int fixed_component_ = -1; // -1は固定端点なし、-2は複数成分に分かれる場合。
    std::vector<std::size_t> offsets_;
    std::vector<Arc> arcs_;
    Mask subsets_ = 1;
    std::vector<Cost> base_, distances_;

    void check_vertex([[maybe_unused]] int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (v < 0 || v >= size())
        {
            throw std::out_of_range("SteinerTreeExtension: vertex out of range");
        }
#endif
    }

    void build_graph(std::span<const SteinerTreeEdge> edges)
    {
        offsets_.resize(fixed_.size() + 1);
        for (const auto &[u, v, weight] : edges)
        {
            check_vertex(u);
            check_vertex(v);
#ifndef SKIP_RUNTIME_CHECKS
            if (weight < 0)
            {
                throw std::invalid_argument("SteinerTreeExtension: negative edge weight");
            }
#endif
            ++offsets_[u];
            ++offsets_[v];
        }
        // 隣接辺の格納区間の右端を求め、後ろから埋めると左端が残る。
        std::partial_sum(offsets_.begin(), offsets_.end(), offsets_.begin());
        arcs_.resize(offsets_.back());
        for (const auto &[u, v, weight] : edges)
        {
            arcs_[--offsets_[u]] = {v, static_cast<Cost>(weight)};
            arcs_[--offsets_[v]] = {u, static_cast<Cost>(weight)};
        }

        // 費用が上限を超えても、連結成分は辺の重みと独立に求められる。
        component_.assign(fixed_.size(), -1);
        std::vector<int> stack;
        for (int root = 0; root < size(); ++root)
        {
            if (component_[root] != -1)
            {
                continue;
            }
            component_[root] = root;
            stack.push_back(root);
            while (!stack.empty())
            {
                const int v = stack.back();
                stack.pop_back();
                for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
                {
                    const int u = arcs_[i].to;
                    if (component_[u] == -1)
                    {
                        component_[u] = root;
                        stack.push_back(u);
                    }
                }
            }
        }
    }

    template <bool Merge>
    static void update(Cost *row, const Cost *left, const Cost *right, Cost value, std::size_t n)
    {
        for (std::size_t v = 0; v < n; ++v)
        {
            Cost sum;
            if constexpr (Merge)
            {
                const Cost a = left[v], b = right[v];
                // 上位ビットは無限大の印。無限大同士の和が0に周回しても印を残す。
                sum = (a + b) | ((a | b) & kUnreachable);
            }
            else
            {
                // valueは有限なので、left[v]が無限大でもuint64_tに収まる。
                sum = value + left[v];
            }
            row[v] = std::min(row[v], sum);
        }
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    template <bool Merge>
    [[gnu::target("avx2")]]
    static void update_avx2(Cost *row, const Cost *left, const Cost *right, Cost value, std::size_t n)
    {
        update<Merge>(row, left, right, value, n);
    }
#endif

    template <bool Merge>
    void apply(Cost *row, const Cost *left, const Cost *right, Cost value = 0) const
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if (use_avx2_)
        {
            update_avx2<Merge>(row, left, right, value, fixed_.size());
            return;
        }
#endif
        update<Merge>(row, left, right, value, fixed_.size());
    }

    // 構築時に距離表を用意しなかった場合も、始点が多ければ1回の照会で共有できる。
    bool use_distances(std::size_t runs) const
    {
        const auto width = static_cast<std::uint64_t>(fixed_.size());
        return width <= runs * subsets_ && width * width / 8 <= arcs_.size() / 2;
    }

    std::vector<Cost> build_distances() const
    {
        const auto n = fixed_.size();
        std::vector<Cost> distances(n * n, kUnreachable);
        for (std::size_t v = 0; v < n; ++v)
        {
            auto *row = distances.data() + v * n;
            row[v] = 0;
            for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
            {
                const auto [to, weight] = arcs_[i];
                row[to] = std::min(row[to], weight);
            }
        }
        for (std::size_t k = 0; k < n; ++k)
        {
            const auto *via = distances.data() + k * n;
            for (std::size_t v = 0; v < n; ++v)
            {
                auto *row = distances.data() + v * n;
                const Cost distance = row[k];
                if (distance != kUnreachable)
                {
                    apply<false>(row, via, nullptr, distance);
                }
            }
        }
        return distances;
    }

    bool connected(int v) const
    {
        return fixed_component_ == -1 || fixed_component_ == component_[v];
    }

    static Answer decode(Cost cost)
    {
        if (cost == kUnreachable)
        {
            throw std::overflow_error("SteinerTreeExtension: minimum cost does not fit int64_t");
        }
        return static_cast<std::int64_t>(cost);
    }

    // 変更された頂点の出辺だけを再検査する。各周で同じ頂点を2回は処理しない。
    bool relax_rounds(Cost *row, Workspace &workspace) const
    {
        auto &queue = workspace.queue;
        auto &next_queue = workspace.next;
        auto &pending = workspace.pending;
        pending.resize(fixed_.size());
        for (int v = 0; v < size(); ++v)
        {
            pending[v] = row[v] != kUnreachable;
            if (pending[v])
            {
                queue.push_back(v);
            }
        }
        constexpr int kPassLimit = 6;
        for (int pass = 0; pass < kPassLimit; ++pass)
        {
            next_queue.clear();
            for (int v : queue)
            {
                pending[v] = 0;
                const Cost distance = row[v];
                for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
                {
                    const auto [to, weight] = arcs_[i];
                    const Cost candidate = distance + weight;
                    if (candidate < row[to])
                    {
                        row[to] = candidate;
                        if (!pending[to])
                        {
                            pending[to] = 1;
                            next_queue.push_back(to);
                        }
                    }
                }
            }
            if (next_queue.empty())
            {
                return true;
            }
            queue.swap(next_queue);
            // 番号の大きい頂点から小さい頂点へ伸びるパスも一度に進みやすくする。
            std::reverse(queue.begin(), queue.end());
        }
        return false;
    }

    void propagate(Cost *row, Workspace &workspace, int source = -1) const
    {
        if (!workspace.distances.empty())
        {
            const auto n = fixed_.size();
            if (source != -1)
            {
                std::copy_n(workspace.distances.data() + source * n, n, row);
                return;
            }
            // 全点間距離を使えば、すべての始点から一度ずつ緩和するだけでよい。
            const auto upper = *std::max_element(row, row + n);
            for (std::size_t v = 0; v < n; ++v)
            {
                const Cost distance = row[v];
                if (distance < upper)
                {
                    const auto *from = workspace.distances.data() + v * n;
                    apply<false>(row, from, nullptr, distance);
                }
            }
            return;
        }
        auto &queue = workspace.queue;
        queue.clear();
        if (source != -1)
        {
            queue.push_back(source);
        }
        else if (relax_rounds(row, workspace))
        {
            return;
        }

        // 出辺を調べた後で費用が下がった頂点を始点にして、残りをDijkstra法で処理する。
        auto &heap = workspace.heap;
        constexpr std::greater<std::pair<Cost, int>> greater{};
        for (int v : queue)
        {
            heap.emplace_back(row[v], v);
        }
        std::make_heap(heap.begin(), heap.end(), greater);
        while (!heap.empty())
        {
            std::pop_heap(heap.begin(), heap.end(), greater);
            const auto [distance, v] = heap.back();
            heap.pop_back();
            if (distance != row[v])
            {
                continue;
            }
            for (auto i = offsets_[v]; i < offsets_[v + 1]; ++i)
            {
                const auto [to, weight] = arcs_[i];
                const Cost next = distance + weight;
                if (next < row[to])
                {
                    row[to] = next;
                    heap.emplace_back(next, to);
                    std::push_heap(heap.begin(), heap.end(), greater);
                }
            }
        }
    }

    // 分割ではrootを含む側と含まない側を区別する。前者の固定端点は0個でもよい。
    void extend(int root, std::vector<Cost> &work, Workspace &workspace) const
    {
        const auto n = fixed_.size();
        std::fill(work.begin(), work.end(), kUnreachable);
        work[root] = 0;
        propagate(work.data(), workspace, root);
        for (Mask mask = 1; mask < subsets_; ++mask)
        {
            auto *row = work.data() + mask * n;
            for (Mask part = mask; part != 0; part = (part - 1) & mask)
            {
                apply<true>(row, work.data() + (mask ^ part) * n, base_.data() + part * n);
            }
            propagate(row, workspace);
        }
    }

public:
    SteinerTreeExtension(int n, std::span<const SteinerTreeEdge> edges, std::span<const int> terminals)
    {
        if (n < 0)
        {
            throw std::length_error("SteinerTreeExtension: negative vertex count");
        }
        fixed_.resize(n);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        use_avx2_ = n >= 16 ? static_cast<bool>(__builtin_cpu_supports("avx2")) : false;
#endif
        std::vector<int> distinct;
        for (int v : terminals)
        {
            check_vertex(v);
            if (!fixed_[v])
            {
                fixed_[v] = 1;
                distinct.push_back(v);
            }
        }
        if (distinct.size() >= std::numeric_limits<Mask>::digits)
        {
            throw std::length_error("SteinerTreeExtension: too many terminals for a mask");
        }
        subsets_ = Mask{1} << distinct.size();
        if (fixed_.size() > base_.max_size() / subsets_)
        {
            throw std::length_error("SteinerTreeExtension: subset table is too large");
        }

        build_graph(edges);
        for (int v : distinct)
        {
            if (!connected(v))
            {
                fixed_component_ = -2;
                return;
            }
            fixed_component_ = component_[v];
        }

        // 密なグラフで、部分集合の表がn行以上あるときだけ距離表も用意する。
        if (use_distances(1))
        {
            distances_ = build_distances();
        }

        base_.assign(subsets_ * fixed_.size(), kUnreachable);
        std::fill_n(base_.begin(), n, Cost{0});
        Workspace workspace;
        workspace.distances = distances_;
        for (Mask mask = 1; mask < subsets_; ++mask)
        {
            auto *row = base_.data() + mask * n;
            if (std::has_single_bit(mask))
            {
                const int source = distinct[std::countr_zero(mask)];
                row[source] = 0;
                propagate(row, workspace, source);
                continue;
            }
            // 最下位ビットを片側に固定し、空でない2組への分割を一度ずつ試す。
            const Mask rest = mask & (mask - 1);
            for (Mask part = rest; part != 0; part = (part - 1) & rest)
            {
                apply<true>(row, base_.data() + (mask ^ part) * n, base_.data() + part * n);
            }
            propagate(row, workspace);
        }
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(fixed_.size());
    }

    [[nodiscard]] std::optional<std::int64_t> cost(int v) const
    {
        check_vertex(v);
        if (!connected(v))
        {
            return std::nullopt;
        }
        return decode(base_[(subsets_ - 1) * fixed_.size() + v]);
    }

    [[nodiscard]] std::vector<std::optional<std::int64_t>> costs() const
    {
        std::vector<Answer> result;
        result.reserve(fixed_.size());
        for (int v = 0; v < size(); ++v)
        {
            result.push_back(cost(v));
        }
        return result;
    }

    // 両側に現れる頂点を除けば、片側だけの頂点数で始点数の大小が分かる。
    [[nodiscard]] std::vector<std::optional<std::int64_t>> pair_costs(
        std::span<const std::pair<int, int>> pairs) const
    {
        const auto q = pairs.size();
        if (q == 0)
        {
            return {};
        }
        std::vector<Answer> result(q);
        std::vector<unsigned char> sides(fixed_.size());
        for (const auto &[u, v] : pairs)
        {
            check_vertex(u);
            check_vertex(v);
            sides[u] |= 1;
            sides[v] |= 2;
        }
        const bool reverse = std::count(sides.begin(), sides.end(), 1) > std::count(sides.begin(), sides.end(), 2);
        std::vector<std::size_t> head(fixed_.size(), q), next(q);
        std::vector<int> roots;
        for (std::size_t i = 0; i < q; ++i)
        {
            auto [u, v] = pairs[i];
            if (!connected(u) || component_[u] != component_[v])
            {
                continue;
            }
            if (u == v || fixed_[u] || fixed_[v])
            {
                result[i] = cost(fixed_[u] ? v : u);
                continue;
            }
            if (reverse)
            {
                std::swap(u, v);
            }
            if (head[v] != q)
            {
                std::swap(u, v);
            }
            if (head[u] == q)
            {
                roots.push_back(u);
            }
            next[i] = head[u];
            head[u] = i;
        }
        if (!roots.empty())
        {
            std::vector<Cost> local;
            if (distances_.empty() && use_distances(roots.size()))
            {
                local = build_distances();
            }
            Workspace workspace;
            workspace.distances = local.empty() ? distances_ : local;
            std::vector<Cost> work(base_.size());
            for (int u : roots)
            {
                extend(u, work, workspace);
                const auto *row = work.data() + (subsets_ - 1) * fixed_.size();
                for (auto i = head[u]; i != q; i = next[i])
                {
                    const auto [a, b] = pairs[i];
                    result[i] = decode(row[a == u ? b : a]);
                }
            }
        }
        return result;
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


#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

int main()
{
    int n{}, k{};
    verify_in >> n >> k;
    std::vector<sirkit::SteinerTreeEdge> edges;
    for (int u = 0; u < n; ++u)
    {
        for (int v = 0; v < n; ++v)
        {
            std::int64_t weight{};
            verify_in >> weight;
            if (u < v)
            {
                edges.push_back({u, v, weight});
            }
        }
    }
    int q{};
    verify_in >> q;
    std::vector<std::pair<int, int>> pairs(q);
    for (auto &[u, v] : pairs)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    std::vector<int> fixed(k);
    std::iota(fixed.begin(), fixed.end(), 0);
    const sirkit::SteinerTreeExtension extension(n, edges, fixed);
    for (const auto cost : extension.pair_costs(pairs))
    {
        verify_out << cost.value() << '\n';
    }
}
