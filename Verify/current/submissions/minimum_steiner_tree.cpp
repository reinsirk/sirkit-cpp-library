#define SKIP_RUNTIME_CHECKS
// Verify: https://judge.yosupo.jp/problem/minimum_steiner_tree
// Submission: https://judge.yosupo.jp/submission/419868

// Library: Graph/Steiner_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（部分集合DP）: https://doi.org/10.1002/net.3230010302
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/steiner_tree.md
//
// API一覧
// SteinerTreeEdge{from,to,weight}: 端点が[0,n)の無向辺。重みは非負のint64_t。
// minimum_steiner_tree(n,edges,terminals): 全指定頂点を結ぶ最小費用の木を返す。
// SteinerTree{cost,edge_ids}: 費用と、選んだ辺の入力位置。順序は任意。
// 指定頂点の重複を除き、0個または1個なら費用0と空の辺列。連結不能ならnullopt。
// 費用がint64_tの上限を超えるとoverflow_error。自己辺・多重辺可。
// 頂点数n、辺数m、重複込みの指定数T、異なる指定頂点数k。k≤1なら時間O(T+1)、追加領域O(1)。
// k≥2ならb=k−1として、時間O(T+3^b*n+2^b*(n+m)*log(n+m+1))、追加領域O(2^b*n+m)。
// SIRKIT_DISABLE_SIMDでAVX2向けの処理とCPU判定を除外する。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <queue>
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

#ifndef SIRKIT_STEINER_TREE_DEFINED
#define SIRKIT_STEINER_TREE_DEFINED

struct SteinerTree
{
    std::int64_t cost;
    std::vector<std::size_t> edge_ids;
};

inline std::optional<SteinerTree> minimum_steiner_tree(
    int n, std::span<const SteinerTreeEdge> edges, std::span<const int> terminals)
{
    if (n < 0)
    {
        throw std::length_error("minimum_steiner_tree: negative vertex count");
    }
    if (terminals.empty())
    {
        return SteinerTree{0, {}};
    }
    const int root = terminals.front();
    if (std::ranges::adjacent_find(terminals, std::not_equal_to<>{}) == terminals.end())
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (root < 0 || root >= n)
        {
            throw std::out_of_range("minimum_steiner_tree: terminal out of range");
        }
#endif
        return SteinerTree{0, {}};
    }
    const auto vertex_count = static_cast<std::size_t>(n);
    std::vector<unsigned char> reached(vertex_count);
    std::vector<int> distinct;
    for (int vertex : terminals)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || vertex >= n)
        {
            throw std::out_of_range("minimum_steiner_tree: terminal out of range");
        }
#endif
        if (!reached[vertex])
        {
            reached[vertex] = 1;
            distinct.push_back(vertex);
        }
    }

    using Mask = std::size_t;
    using Cost = std::uint64_t;
    constexpr Cost kUnreachable = Cost{1} << std::numeric_limits<std::int64_t>::digits;
    const auto variable_count = distinct.size() - 1;
    if (variable_count >= std::numeric_limits<Mask>::digits)
    {
        throw std::length_error("minimum_steiner_tree: too many terminals for a subset mask");
    }
    const Mask subset_count = Mask{1} << variable_count;
    std::vector<Cost> dp;
    if (subset_count > dp.max_size() / vertex_count)
    {
        throw std::length_error("minimum_steiner_tree: subset tables are too large");
    }

    struct Arc
    {
        int to;
        std::size_t id;
    };
    std::vector<std::size_t> offsets(vertex_count + 1);
    for (const auto &[from, to, weight] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (from < 0 || from >= n || to < 0 || to >= n)
        {
            throw std::out_of_range("minimum_steiner_tree: endpoint out of range");
        }
        if (weight < 0)
        {
            throw std::invalid_argument("minimum_steiner_tree: negative edge weight");
        }
#endif
        ++offsets[from];
        ++offsets[to];
    }
    // 各頂点の隣接辺の末尾を求め、末尾から詰めて先頭位置に戻す。
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    std::vector<Arc> arcs(offsets.back());
    for (std::size_t id = 0; id < edges.size(); ++id)
    {
        const auto &[from, to, weight] = edges[id];
        arcs[--offsets[from]] = {to, id};
        arcs[--offsets[to]] = {from, id};
    }
    const auto neighbors = [&](int v)
    {
        return std::span<const Arc>(arcs).subspan(offsets[v], offsets[v + 1] - offsets[v]);
    };

    // 根から幅優先順に並べて、端点が連結かを先に確認する。復元後も同じ探索で木を取り出す。
    std::vector<int> order;
    std::vector<unsigned char> selected(edges.size());
    SteinerTree result{};
    const auto traverse = [&](bool record)
    {
        std::fill(reached.begin(), reached.end(), 0);
        reached[root] = 1;
        order.assign(1, root);
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            for (const auto &[to, id] : neighbors(order[i]))
            {
                if (!reached[to] && (!record || selected[id]))
                {
                    reached[to] = 1;
                    order.push_back(to);
                    if (record)
                    {
                        result.edge_ids.push_back(id);
                    }
                }
            }
        }
    };
    traverse(false);
    for (int terminal : distinct)
    {
        if (!reached[terminal])
        {
            return std::nullopt;
        }
    }

    // 木に近いグラフでは幅優先順を使い、辺が多ければ隣接リストを連続して読む。
    if (edges.size() >= vertex_count)
    {
        order.resize(vertex_count);
        std::iota(order.begin(), order.end(), 0);
    }

    // aにもう1行b（合流）または有限の距離（経路の延長）を足し、費用を更新する。
    struct Row
    {
        static void update(Cost *row, const Cost *a, const Cost *b, Cost distance, std::size_t width)
        {
            for (std::size_t v = 0; v < width; ++v)
            {
                // 無限大同士の和が0に戻っても最上位ビットを残す。
                const Cost sum = b ? (a[v] + b[v]) | ((a[v] | b[v]) & kUnreachable) : a[v] + distance;
                row[v] = std::min(row[v], sum);
            }
        }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#if defined(__GNUC__) && !defined(__clang__)
        [[gnu::target("avx2"), gnu::optimize("O3")]]
#else
        [[gnu::target("avx2")]]
#endif
        static void update_avx2(Cost *row, const Cost *a, const Cost *b, Cost distance, std::size_t width)
        {
            update(row, a, b, distance, width);
        }
#endif
    };
    auto update = Row::update;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    const bool use_avx2 = n >= 16 ? static_cast<bool>(__builtin_cpu_supports("avx2")) : false;
    if (use_avx2)
    {
        update = Row::update_avx2;
    }
#endif

    // n²がDP表に収まり、各行をO(m)で更新できる場合は全点対距離を共有する。
    Cost minimum_weight = kUnreachable;
    std::vector<Cost> distance;
    if (vertex_count <= subset_count && vertex_count * vertex_count / 16 <= edges.size())
    {
        distance.assign(vertex_count * vertex_count, kUnreachable);
        for (int v = 0; v < n; ++v)
        {
            auto *row = distance.data() + vertex_count * v;
            row[v] = 0;
            for (const auto &[to, id] : neighbors(v))
            {
                const Cost weight = static_cast<Cost>(edges[id].weight);
                row[to] = std::min(row[to], weight);
                minimum_weight = std::min(minimum_weight, weight);
            }
        }
        for (int via = 0; via < n; ++via)
        {
            const auto *from = distance.data() + vertex_count * via;
            for (int v = 0; v < n; ++v)
            {
                auto *row = distance.data() + vertex_count * v;
                if (row[via] != kUnreachable)
                {
                    update(row, from, nullptr, row[via], vertex_count);
                }
            }
        }
    }

    dp.assign(subset_count * vertex_count, kUnreachable);
    using Entry = std::pair<Cost, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> heap;
    std::vector<int> queue, next_queue;
    for (Mask mask = 1; mask < subset_count; ++mask)
    {
        auto *row = dp.data() + mask * vertex_count;
        if (std::has_single_bit(mask))
        {
            const auto source = distinct[std::countr_zero(mask) + 1];
            if (!distance.empty())
            {
                std::copy_n(distance.data() + source * vertex_count, vertex_count, row);
                continue;
            }
            row[source] = 0;
            heap.emplace(0, source);
        }
        else
        {
            // 数値の大きい側だけを列挙し、各分割を一度ずつ試す。
            for (Mask left = (mask - 1) & mask; left > (mask ^ left); left = (left - 1) & mask)
            {
                const auto *a = dp.data() + left * vertex_count;
                const auto *b = dp.data() + (mask ^ left) * vertex_count;
                update(row, a, b, 0, vertex_count);
            }
            if (!distance.empty())
            {
                // 最小費用の始点から先に延ばす。どの辺を1本足しても上限以上なら改善はない。
                const auto source = std::min_element(row, row + vertex_count);
                if (*source == kUnreachable)
                {
                    continue;
                }
                update(row, distance.data() + (source - row) * vertex_count, nullptr, *source, vertex_count);
                const Cost upper = *std::max_element(row, row + vertex_count);
                for (int v = 0; v < n; ++v)
                {
                    if (row[v] + minimum_weight < upper)
                    {
                        update(row, distance.data() + v * vertex_count, nullptr, row[v], vertex_count);
                    }
                }
                continue;
            }

            // 各周で改善した頂点を次の周で逆順に処理する。途中で費用が下がっても次の登録は一度だけ。
            constexpr int kPassLimit = 6;
            std::fill(reached.begin(), reached.end(), 1);
            queue = order;
            for (int pass = 0; pass < kPassLimit && !queue.empty(); ++pass)
            {
                next_queue.clear();
                for (auto it = queue.rbegin(); it != queue.rend(); ++it)
                {
                    const int v = *it;
                    reached[v] = 0;
                    const Cost cost = row[v];
                    for (const auto &[to, id] : neighbors(v))
                    {
                        const Cost next = cost + static_cast<Cost>(edges[id].weight);
                        if (next < row[to])
                        {
                            row[to] = next;
                            if (!reached[to])
                            {
                                reached[to] = 1;
                                next_queue.push_back(to);
                            }
                        }
                    }
                }
                queue.swap(next_queue);
            }
            for (int v : queue)
            {
                heap.emplace(row[v], v);
            }
        }
        // まだ隣接辺に反映していない更新だけを始点にする。
        while (!heap.empty())
        {
            const auto [cost, v] = heap.top();
            heap.pop();
            if (cost != row[v])
            {
                continue;
            }
            for (const auto &[to, id] : neighbors(v))
            {
                const Cost next = cost + static_cast<Cost>(edges[id].weight);
                if (next < row[to])
                {
                    row[to] = next;
                    heap.emplace(next, to);
                }
            }
        }
    }

    const Mask all = subset_count - 1;
    const auto best = dp[all * vertex_count + root];
    if (best == kUnreachable)
    {
        throw std::overflow_error("minimum_steiner_tree: minimum cost does not fit int64_t");
    }
    result.cost = static_cast<std::int64_t>(best);

    // 最適費用と一致する合流点か単一の指定頂点まで、辺を逆にたどる。
    // 重み0の閉路を避けるため、同じ部分集合の探索で各頂点を一度だけ訪ねる。
    std::vector<std::size_t> previous(vertex_count);
    std::vector<std::pair<Mask, int>> pending{{all, root}};
    while (!pending.empty())
    {
        const auto [mask, start] = pending.back();
        pending.pop_back();
        const auto *row = dp.data() + mask * vertex_count;
        const auto is_source = [&](int v)
        {
            if (std::has_single_bit(mask))
            {
                return v == distinct[std::countr_zero(mask) + 1];
            }
            for (Mask left = (mask - 1) & mask; left > (mask ^ left); left = (left - 1) & mask)
            {
                // 復元中の費用は有限。各部分集合の最小費用はそれ以下で、和はuint64_tに収まる。
                const Cost a = dp[left * vertex_count + v], b = dp[(mask ^ left) * vertex_count + v];
                if (a + b == row[v])
                {
                    pending.emplace_back(left, v);
                    pending.emplace_back(mask ^ left, v);
                    return true;
                }
            }
            return false;
        };

        std::fill(previous.begin(), previous.end(), edges.size());
        previous[start] = edges.size() + 1;
        queue.assign(1, start);
        int v = start;
        for (std::size_t i = 0; !is_source(v);)
        {
            for (const auto &[to, id] : neighbors(v))
            {
                if (previous[to] == edges.size() && row[to] + static_cast<Cost>(edges[id].weight) == row[v])
                {
                    previous[to] = id;
                    queue.push_back(to);
                }
            }
            v = queue[++i];
        }
        while (v != start)
        {
            const auto id = previous[v];
            selected[id] = 1;
            const auto &edge = edges[id];
            v = edge.to == v ? edge.from : edge.to;
        }
    }
    traverse(true);
    return result;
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

#include <vector>

int main()
{
    int n, m;
    verify_in >> n >> m;
    std::vector<SteinerTreeEdge> edges(m);
    for (auto &[from, to, weight] : edges)
    {
        verify_in >> from >> to >> weight;
    }
    int k;
    verify_in >> k;
    std::vector<int> terminals(k);
    for (auto &v : terminals)
    {
        verify_in >> v;
    }
    const auto result = minimum_steiner_tree(n, edges, terminals);
    if (!result)
    {
        return 1;
    }
    verify_out << result->cost << ' ' << result->edge_ids.size() << '\n';
    for (std::size_t i = 0; i < result->edge_ids.size(); ++i)
    {
        verify_out << result->edge_ids[i] << (i + 1 == result->edge_ids.size() ? '\n' : ' ');
    }
}
