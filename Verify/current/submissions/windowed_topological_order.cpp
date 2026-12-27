#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 76555e10e2028f16460f2e6a2d3f03cc2a7a82821eea7a3221c1e8ff8c6e67a8
// Verify: https://atcoder.jp/contests/abc304/tasks/abc304_h
// Submission: https://atcoder.jp/contests/abc304/submissions/81728839

// Library: Graph/Windowed_Topological_Order.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（辺に沿った順位制約の伝播）: https://atcoder.jp/contests/abc304/editorial/6500
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/windowed_topological_order.md
//
// API一覧
// Graph: 0始まりの無重み有向グラフ。graph[u]はuからの行先の列。
// windowed_topological_order(graph,windows): 各頂点vの順位をwindows[v]=[l,r)内に収める。
// n頂点、m辺、0<=l<=r<=n。閉路や空区間を含め、順序を作れなければnullopt。
// WindowedTopologicalOrder{order,position}: order[i]は順位iの頂点、position[v]は頂点vの順位。
// 空グラフの解は空の2列。償却O(1+m+n α(n+1))時間、O(n+1)追加領域。再帰なし。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_UNWEIGHTED_GRAPH_DEFINED
#define SIRKIT_UNWEIGHTED_GRAPH_DEFINED
using Graph = std::vector<std::vector<int>>;
#endif

#ifndef SIRKIT_WINDOWED_TOPOLOGICAL_ORDER_DEFINED
#define SIRKIT_WINDOWED_TOPOLOGICAL_ORDER_DEFINED

struct WindowedTopologicalOrder
{
    std::vector<int> order;
    std::vector<int> position;
};

namespace detail
{
inline int CheckedWindowedOrderSize(std::size_t n)
{
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("windowed_topological_order: too many vertices");
    }
    return static_cast<int>(n);
}
} // namespace detail

[[nodiscard]] inline std::optional<WindowedTopologicalOrder> windowed_topological_order(
    const Graph &graph, std::span<const std::pair<int, int>> windows)
{
    const int n = detail::CheckedWindowedOrderSize(graph.size());
#ifndef SKIP_RUNTIME_CHECKS
    if (windows.size() != graph.size())
    {
        throw std::invalid_argument("windowed_topological_order: wrong number of windows");
    }
#endif
    std::vector<std::pair<int, int>> bounds(windows.begin(), windows.end());
    std::vector<int> order;
    order.reserve(graph.size());
    const auto is_empty_window = [&](const std::pair<int, int> &window)
    {
        const auto [left, right] = window;
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > n)
        {
            throw std::out_of_range("windowed_topological_order: invalid window");
        }
#endif
        return left == right;
    };
    // 出辺のない先頭の頂点は、入次数が0なら下限を伝える処理も不要。
    int first_outgoing = 0;
    bool empty_prefix_window = false;
    while (first_outgoing < n && graph[first_outgoing].empty())
    {
        empty_prefix_window |= is_empty_window(bounds[first_outgoing]);
        ++first_outgoing;
    }
    if (first_outgoing == n)
    {
        if (empty_prefix_window)
        {
            return std::nullopt;
        }
        order.resize(graph.size());
        std::iota(order.begin(), order.end(), 0);
    }
    else
    {
        std::vector<std::size_t> indegree(n);
        for (int u = first_outgoing; u < n; ++u)
        {
            // 下限を伝える過程でも空区間を検出するので、ここでは引数だけを検査する。
            (void)is_empty_window(bounds[u]);
            for (const int v : graph[u])
            {
#ifndef SKIP_RUNTIME_CHECKS
                if (v < 0 || v >= n)
                {
                    throw std::out_of_range("windowed_topological_order: invalid vertex");
                }
#endif
                ++indegree[v];
            }
        }
        if (empty_prefix_window)
        {
            return std::nullopt;
        }
        for (int u = 0; u < first_outgoing; ++u)
        {
            if (indegree[u] == 0)
            {
                order.push_back(u);
            }
        }
        const auto isolated = order.size();
        for (int u = first_outgoing; u < n; ++u)
        {
            if (indegree[u] == 0)
            {
                order.push_back(u);
            }
        }
        // 下限をトポロジカル順に伝える。+1する前に下限がn未満であることを確かめる。
        for (std::size_t i = isolated; i < order.size(); ++i)
        {
            const int u = order[i];
            if (bounds[u].first >= bounds[u].second)
            {
                return std::nullopt;
            }
            const int next = bounds[u].first + 1;
            for (const int v : graph[u])
            {
                bounds[v].first = std::max(bounds[v].first, next);
                if (--indegree[v] == 0)
                {
                    order.push_back(v);
                }
            }
        }
        if (order.size() != graph.size())
        {
            return std::nullopt;
        }
    }

    // 既に得たトポロジカル順がそのまま使える場合は、順位を復元して終える。
    std::vector<int> position(n);
    int prefix = 0;
    for (; prefix < n; ++prefix)
    {
        const auto [left, right] = bounds[order[prefix]];
        if (left > prefix || right <= prefix)
        {
            break;
        }
    }
    if (prefix == n)
    {
        for (int i = 0; i < n; ++i)
        {
            position[order[i]] = i;
        }
        return WindowedTopologicalOrder{std::move(order), std::move(position)};
    }

    // 下限の同じ頂点が続く箇所はまとめて数え、同じ場所への書き込みを減らす。
    for (int v = 0; v < n;)
    {
        const int begin = v++;
        const int left = bounds[begin].first;
        while (v < n && bounds[v].first == left)
        {
            ++v;
        }
        position[left] += v - begin;
    }
    // 先頭i個の順位に割り当てられる頂点がi個より少なければ解はない。
    int spare = 0;
    bool distinct = true;
    for (const int count : position)
    {
        spare += count - 1;
        if (spare < 0)
        {
            return std::nullopt;
        }
        distinct &= count == 1;
    }
    if (distinct)
    {
        // 下限がすべて異なるなら、下限自体が条件を満たす順列になる。
        for (int v = 0; v < n; ++v)
        {
            position[v] = bounds[v].first;
            order[position[v]] = v;
        }
        return WindowedTopologicalOrder{std::move(order), std::move(position)};
    }

    // 各辺で下限が狭義単調増加なので、上限を逆順に狭めても区間は空にならない。
    if (first_outgoing < n)
    {
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int u = *it;
            for (const int v : graph[u])
            {
                bounds[u].second = std::min(bounds[u].second, bounds[v].second - 1);
            }
        }
    }

    // 上限の小さい順に処理し、同じ上限では頂点番号の小さいものを先に置く。
    // orderは各順位を最後の候補とする頂点のリストの先頭、positionは次の頂点を表す。
    std::fill(order.begin(), order.end(), -1);
    for (int v = n; v-- > 0;)
    {
        position[v] = std::exchange(order[bounds[v].second - 1], v);
    }

    using Word = std::uint64_t;
    struct Block
    {
        Word free = ~Word{0};
        int parent = -1;
        int right = 0;
    };
    // 順位nは常に空きの番兵。空きのなくなったブロックを右隣とまとめる。
    // 根のrightは、同じ成分の中で唯一空きが残る最も右のブロック。
    const int count = n / 64 + 1;
    std::vector<Block> blocks(count);
    for (int i = 0; i < count; ++i)
    {
        blocks[i].right = i;
    }
    const auto root = [&](int x)
    {
        while (blocks[x].parent >= 0)
        {
            const int parent = blocks[x].parent;
            if (blocks[parent].parent < 0)
            {
                return parent;
            }
            blocks[x].parent = blocks[parent].parent;
            x = blocks[x].parent;
        }
        return x;
    };
    for (int last = 0; last < n; ++last)
    {
        for (int v = order[last]; v != -1;)
        {
            const int first = bounds[v].first;
            int block = first / 64;
            Word bits = blocks[block].free & (~Word{0} << (first % 64));
            if (bits == 0)
            {
                block = blocks[root(block + 1)].right;
                bits = blocks[block].free;
            }
            const int bit = std::countr_zero(bits);
            const int rank = block * 64 + bit;
            if (rank > last)
            {
                return std::nullopt;
            }
            blocks[block].free ^= Word{1} << bit;
            if (blocks[block].free == 0)
            {
                int a = root(block), b = root(block + 1);
                const int right = blocks[b].right;
                if (blocks[a].parent > blocks[b].parent)
                {
                    std::swap(a, b);
                }
                blocks[a].parent += blocks[b].parent;
                blocks[b].parent = a;
                blocks[a].right = right;
            }
            // rank<=lastなので、まだ読んでいないリストの先頭は上書きしない。
            order[rank] = v;
            v = std::exchange(position[v], rank);
        }
    }
    return WindowedTopologicalOrder{std::move(order), std::move(position)};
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

#include <utility>
#include <vector>

int main()
{
    int n = 0, m = 0;
    verify_in >> n >> m;
    sirkit::Graph graph(n);
    for (int i = 0; i < m; ++i)
    {
        int from = 0, to = 0;
        verify_in >> from >> to;
        graph[from - 1].push_back(to - 1);
    }
    std::vector<std::pair<int, int>> windows(n);
    for (auto &[left, right] : windows)
    {
        verify_in >> left >> right;
        --left;
    }
    const auto result = sirkit::windowed_topological_order(graph, windows);
    if (!result)
    {
        verify_out << "No\n";
        return 0;
    }
    verify_out << "Yes\n";
    for (int v = 0; v < n; ++v)
    {
        verify_out << result->position[v] + 1 << (v + 1 == n ? '\n' : ' ');
    }
}
