#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: eb440bcbaf6707e5ee407f9385ce670415450f73d4ddb1a10cdd1edf8e7fa902
// Verify: https://atcoder.jp/contests/abc334/tasks/abc334_g
// Submission: https://atcoder.jp/contests/abc334/submissions/81729039

// Library: Graph/Vertex_Deletion_Components.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（頂点を除いた後の連結成分数）: https://atcoder.jp/contests/abc334/editorial/8980
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/vertex_deletion_components.md
//
// API一覧
// vertex_deletion_component_counts(n, edges) は各頂点を一つずつ除いた後の連結成分数を返す。
// VertexDeletionComponentCounts{original_count, after_deleting} の original_count は削除前の成分数。
// after_deleting[v] は v とその接続辺だけを除いた後のグラフ全体の成分数。
// vertex_deletion_components(n, edges) は分断される頂点対も含む VertexDeletionComponentsResult を返す。
// separated_pairs[v] は v 以外で削除前に連結、削除後に非連結となる頂点対の数（順序なし）。
// 頂点番号は [0,n)。無向辺を端点の組で渡す。自己辺・多重辺・孤立頂点も扱える。
// 頂点数 0 なら元の成分数は 0 で、結果の配列は空。辺数 m として O(n+m+1) 時間・領域。
// SKIP_RUNTIME_CHECKS の有無によらず、頂点数と端点の範囲を検査する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_VERTEX_DELETION_COMPONENTS_DEFINED
#define SIRKIT_VERTEX_DELETION_COMPONENTS_DEFINED

struct VertexDeletionComponentCounts
{
    int original_count;
    std::vector<int> after_deleting;
};

struct VertexDeletionComponentsResult
{
    int original_count;
    std::vector<int> after_deleting;
    std::vector<std::uint64_t> separated_pairs;
};

namespace detail
{
inline void vertex_deletion_add_others(VertexDeletionComponentsResult &result)
{
    if (result.original_count > 1)
    {
        for (auto &pieces : result.after_deleting)
        {
            pieces += result.original_count - 1;
        }
    }
}

// 最大次数 2 の各成分は道か閉路。自己辺は長さ 1、平行な 2 辺は長さ 2 の閉路とみなす。
template <bool CountPairs>
VertexDeletionComponentsResult vertex_deletion_paths(int n, std::span<const std::pair<int, int>> edges,
                                                     std::vector<std::size_t> &degree)
{
    std::vector<std::array<int, 2>> to(n, {-1, -1});
    for (const auto &[u, v] : edges)
    {
        to[u][--degree[u]] = v;
        to[v][--degree[v]] = u;
    }

    VertexDeletionComponentsResult result{0, std::vector<int>(n, -1), std::vector<std::uint64_t>(CountPairs ? n : 0)};
    // 端点と孤立点から道をたどる。2 周目に残るのは閉路だけ。
    for (int pass = 0; pass < 2; ++pass)
    {
        const bool cycle = pass == 1;
        for (int start = 0; start < n; ++start)
        {
            if (result.after_deleting[start] != -1 || (!cycle && to[start][1] != -1))
            {
                continue;
            }
            ++result.original_count;
            int vertex = start, last = -1, length = 0;
            do
            {
                const auto [a, b] = to[vertex];
                result.after_deleting[vertex] = cycle ? 1 : (a != -1) + (b != -1);
                if constexpr (CountPairs)
                {
                    degree[length++] = vertex; // 次数の配列を訪問順の記録に使う。
                }
                const int next = a == last ? b : a;
                last = vertex;
                vertex = next;
            } while (vertex != -1 && vertex != start);

            if (cycle)
            {
                result.after_deleting[start] = last != start; // 自己辺だけの成分は消える。
            }
            else if constexpr (CountPairs)
            {
                for (int i = 1; i + 1 < length; ++i)
                {
                    result.separated_pairs[degree[i]] = static_cast<std::uint64_t>(i) * (length - i - 1);
                }
            }
        }
    }
    vertex_deletion_add_others(result);
    return result;
}

template <bool CountPairs>
VertexDeletionComponentsResult vertex_deletion_report(int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("vertex_deletion_components: negative vertex count");
    }
    const int pair_slots = CountPairs ? n : 0;
    if (edges.empty())
    {
        return {n, std::vector<int>(n, n - 1), std::vector<std::uint64_t>(pair_slots)};
    }
    std::vector<std::size_t> offsets(static_cast<std::size_t>(n) + 1);
    std::size_t maximum_degree = 0;
    for (const auto &[u, v] : edges)
    {
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("vertex_deletion_components: edge endpoint");
        }
        const auto a = ++offsets[u];
        const auto b = ++offsets[v];
        maximum_degree = std::max(maximum_degree, std::max(a, b));
    }
    // 各辺が 2 頂点の成分を作り、残りは孤立点。
    if (maximum_degree == 1)
    {
        const int original = n - static_cast<int>(edges.size());
        std::vector<int> after(n);
        for (int v = 0; v < n; ++v)
        {
            after[v] = original - 1 + static_cast<int>(offsets[v]);
        }
        return {original, std::move(after), std::vector<std::uint64_t>(pair_slots)};
    }
    if (maximum_degree == 2)
    {
        return vertex_deletion_paths<CountPairs>(n, edges, offsets);
    }

    // 各頂点の区間の末尾から隣接先を埋めると、同じ配列に区間の先頭が残る。
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    auto adjacent = std::make_unique_for_overwrite<int[]>(offsets.back());
    for (std::size_t i = edges.size(); i > 0; --i)
    {
        const auto [u, v] = edges[i - 1];
        adjacent[--offsets[u]] = v;
        adjacent[--offsets[v]] = u;
    }

    // 先頭に未完了の親と low、末尾に分断される部分木の親と大きさを置く。
    struct Visit
    {
        int vertex;
        int value;
    };
    // 1 成分の頂点数は辺数 + 1 以下。処理を終えた子だけが末尾に記録を増やせる。
    const int capacity = static_cast<int>(std::min<std::size_t>(n, edges.size() + 1));
    auto stack = std::make_unique_for_overwrite<Visit[]>(capacity);
    auto cursor = std::make_unique_for_overwrite<std::size_t[]>(capacity);
    std::vector<int> entry(n);
    VertexDeletionComponentsResult result{0, std::vector<int>(n, 1), std::vector<std::uint64_t>(pair_slots)};
    int timer = 0;
    for (int root = 0; root < n; ++root)
    {
        if (entry[root] != 0)
        {
            continue;
        }
        ++result.original_count;
        result.after_deleting[root] = 0;
        if (offsets[root] == offsets[root + 1])
        {
            continue;
        }
        entry[root] = ++timer;
        int depth = 0, pending = capacity;
        int vertex = root, low = timer;
        auto next = offsets[root];
        const auto separate = [&](int u, int size)
        {
            ++result.after_deleting[u];
            if constexpr (CountPairs)
            {
                // 同じ親の記録が続く間は、その場で頂点対を数えて記録をまとめる。
                if (pending != capacity && stack[pending].vertex == u)
                {
                    auto &prev = stack[pending].value;
                    result.separated_pairs[u] += static_cast<std::uint64_t>(size) * prev;
                    prev += size;
                }
                else
                {
                    stack[--pending] = {u, size};
                }
            }
        };
        for (;;)
        {
            const auto end = offsets[vertex + 1];
            // 親へ戻る辺も含める。親より前の祖先に届くかだけが必要。
            while (next < end && entry[adjacent[next]] != 0)
            {
                low = std::min(low, entry[adjacent[next++]]);
            }
            if (next != end)
            {
                const int w = adjacent[next++];
                // 次数 1 なら親以外に進めない。
                if (offsets[w + 1] == offsets[w] + 1)
                {
                    entry[w] = ++timer;
                    separate(vertex, 1);
                    continue;
                }
                cursor[depth] = next;
                stack[depth++] = {vertex, low};
                vertex = w;
                low = entry[w] = ++timer;
                next = offsets[w];
                continue;
            }
            if (depth == 0)
            {
                break;
            }
            const auto parent = stack[--depth];
            if (low >= entry[parent.vertex])
            {
                // 部分木の頂点は DFS の訪問順で連続する。
                separate(parent.vertex, timer - entry[vertex] + 1);
            }
            vertex = parent.vertex;
            next = cursor[depth];
            low = std::min(low, parent.value);
        }
        if constexpr (CountPairs)
        {
            const int other = timer - entry[root];
            for (int i = pending; i < capacity; ++i)
            {
                const auto [u, size] = stack[i];
                // 同じ成分はもう探索しない。負の値で集計済みの部分木の合計を表す。
                entry[u] = std::min(0, entry[u]) - size;
                // 今回の部分木と、まだ数えていない側との組だけを足す。
                result.separated_pairs[u] += static_cast<std::uint64_t>(size) * (other + entry[u]);
            }
        }
    }
    vertex_deletion_add_others(result);
    return result;
}
} // namespace detail

[[nodiscard]] inline VertexDeletionComponentCounts vertex_deletion_component_counts(
    int n, std::span<const std::pair<int, int>> edges)
{
    auto report = detail::vertex_deletion_report<false>(n, edges);
    return {report.original_count, std::move(report.after_deleting)};
}

[[nodiscard]] inline VertexDeletionComponentsResult vertex_deletion_components(
    int n, std::span<const std::pair<int, int>> edges)
{
    return detail::vertex_deletion_report<true>(n, edges);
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


#include <cstdint>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace
{
constexpr std::uint64_t kMod = 998244353;

std::uint64_t power(std::uint64_t base, std::uint64_t exponent)
{
    std::uint64_t result = 1;
    for (; exponent != 0; exponent >>= 1)
    {
        if (exponent & 1U)
        {
            result = result * base % kMod;
        }
        base = base * base % kMod;
    }
    return result;
}
} // namespace

int main()
{
    int h{}, w{};
    verify_in >> h >> w;
    std::vector<std::pair<int, int>> edges;
    std::vector<int> above(w, -1);
    int n = 0;
    for (int row = 0; row < h; ++row)
    {
        std::string grid;
        verify_in >> grid;
        int left = -1;
        for (int col = 0; col < w; ++col)
        {
            int current = -1;
            if (grid[col] == '#')
            {
                current = n++;
                if (left != -1)
                {
                    edges.emplace_back(left, current);
                }
                if (above[col] != -1)
                {
                    edges.emplace_back(above[col], current);
                }
            }
            left = above[col] = current;
        }
    }
    const auto report = sirkit::vertex_deletion_component_counts(n, edges);
    const auto total = std::accumulate(report.after_deleting.begin(), report.after_deleting.end(), std::uint64_t{0});
    verify_out << total % kMod * power(n, kMod - 2) % kMod << '\n';
}
