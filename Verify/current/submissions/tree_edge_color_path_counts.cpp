#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 056b811dc0d3bec5fe883160f9633475a7c468859d8826ef7dd99a157525b6da
// Verify: https://yukicoder.me/problems/no/1002
// Submission: https://yukicoder.me/submissions/1207365

// Library: Graph/Tree_Edge_Color_Path_Counts.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_edge_color_path_counts.md
//
// API一覧
// tree_edge_color_path_counts(n,edges): 木のパスに現れる辺色が1種類、2種類の頂点対数をそれぞれ返す。
//   TreeColorEdge{from,to,color}。頂点は0始まり、色は任意のint64_t。
// TreeEdgeColorPathCounts{one_color,two_colors}: 異なる2頂点を順序なしで数える。
//   同色でつながる辺をまとめ、成分ごとに集計。O(n+1)時間、O(n+1)領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_EDGE_COLOR_PATH_COUNTS_DEFINED
#define SIRKIT_TREE_EDGE_COLOR_PATH_COUNTS_DEFINED

struct TreeColorEdge
{
    int from;
    int to;
    std::int64_t color;
};

struct TreeEdgeColorPathCounts
{
    std::uint64_t one_color{};
    std::uint64_t two_colors{};
};

namespace detail
{
struct TwoColorComponent
{
    int color, parent, top; // 根に最も近い頂点 top で親成分につながる。
    int first = 0, next = 0; // 子成分のリスト
    int weight = 0, reach = 0;
    int pending = 0, link = 0; // 同じ top を持つ他の成分から届いた集計待ちの枝
};

inline std::vector<int> tree_edge_color_ids(std::span<const TreeColorEdge> edges)
{
    // ID 0 は仮想の親用。色域が狭ければ最小値を引くだけで 1..m に収まる。
    const auto [lo, hi] = std::ranges::minmax_element(edges, {}, &TreeColorEdge::color);
    if (static_cast<std::uint64_t>(hi->color) - static_cast<std::uint64_t>(lo->color) < edges.size())
    {
        std::vector<int> label;
        label.reserve(edges.size());
        for (const auto &e : edges)
        {
            label.push_back(1 + static_cast<int>(e.color - lo->color));
        }
        return label;
    }

    // 色の一致だけが必要なので、負の色も符号なしのビット列として基数整列する。
    const int m = static_cast<int>(edges.size());
    std::vector<int> order(m), scratch(m);
    int count[8][256]{};
    for (int i = 0; i < m; ++i)
    {
        order[i] = i;
        auto key = static_cast<std::uint64_t>(edges[i].color);
        for (auto &row : count)
        {
            ++row[key & 255];
            key >>= 8;
        }
    }
    for (unsigned shift = 0; shift < 64; shift += 8)
    {
        auto &row = count[shift / 8];
        const auto digit = [&](int i)
        {
            return (static_cast<std::uint64_t>(edges[i].color) >> shift) & 255;
        };
        if (row[digit(0)] == m)
        {
            continue;
        }
        int cursor = 0;
        for (auto &x : row)
        {
            const int old = x;
            x = cursor;
            cursor += old;
        }
        for (const int i : order)
        {
            scratch[row[digit(i)]++] = i;
        }
        order.swap(scratch);
    }
    int classes = 0;
    for (int i = 0; i < m; ++i)
    {
        if (i == 0 || edges[order[i]].color != edges[order[i - 1]].color)
        {
            ++classes;
        }
        scratch[order[i]] = classes;
    }
    return scratch;
}

inline std::vector<TwoColorComponent> tree_color_components(int n, std::span<const TreeColorEdge> edges)
{
    std::vector<unsigned> start(n + 1u);
    for (const auto &[u, v, color] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(u) >= static_cast<unsigned>(n) || static_cast<unsigned>(v) >= static_cast<unsigned>(n))
        {
            throw std::out_of_range("tree_edge_color_path_counts: invalid vertex");
        }
#endif
        ++start[u];
        ++start[v];
    }
    for (int i = 1; i < n; ++i)
    {
        start[i] += start[i - 1];
    }
    start[n] = start[n - 1];
    std::vector<int> adjacency(2 * edges.size());
    for (int i = 0; i < n - 1; ++i)
    {
        adjacency[--start[edges[i].from]] = i;
        adjacency[--start[edges[i].to]] = i;
    }
    const auto label = tree_edge_color_ids(edges);

    struct Enter
    {
        int v, incoming;
    };
    std::vector<Enter> order;
    order.reserve(n);
    order.push_back({0, -1});
    std::vector<int> last(n), owner(n, -1);
    owner[0] = 0;
    std::vector<TwoColorComponent> groups;
    groups.reserve(n);
    groups.push_back({0, 0, -1});

    // 親辺の属する成分を owner に記録する。頂点 v で始まる成分は連続して並ぶ。
    for (std::size_t t = 0; t < order.size(); ++t)
    {
        const auto [v, incoming] = order[t];
        const int a = owner[v];
        const int begin = static_cast<int>(groups.size());
        for (unsigned pos = start[v]; pos < start[v + 1]; ++pos)
        {
            const int edge = adjacency[pos];
            if (edge == incoming)
            {
                continue;
            }
            const int u = edges[edge].from ^ edges[edge].to ^ v;
#ifndef SKIP_RUNTIME_CHECKS
            if (owner[u] != -1)
            {
                throw std::invalid_argument("tree_edge_color_path_counts: not a tree");
            }
#endif
            order.push_back({u, edge});
            const int c = label[edge];
            if (c == groups[a].color)
            {
                owner[u] = a;
            }
            else
            {
                if (last[c] < begin)
                {
                    last[c] = static_cast<int>(groups.size());
                    groups.push_back({c, a, v, 0, groups[a].first});
                    groups[a].first = last[c];
                }
                owner[u] = last[c];
            }
            ++groups[owner[u]].weight;
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (order.size() != static_cast<std::size_t>(n))
    {
        throw std::invalid_argument("tree_edge_color_path_counts: disconnected");
    }
#endif
    return groups;
}
} // namespace detail

[[nodiscard]] inline TreeEdgeColorPathCounts tree_edge_color_path_counts(
    int n, std::span<const TreeColorEdge> edges)
{
    if (n < 0 || edges.size() != static_cast<std::size_t>(n == 0 ? 0 : n - 1))
    {
        throw std::length_error("tree_edge_color_path_counts: inconsistent tree size");
    }

    if (n < 2)
    {
        return {};
    }
    auto groups = detail::tree_color_components(n, edges);
    std::vector<int> sibling(n), sum(n);
    TreeEdgeColorPathCounts result;
    // top ごとに子から親へ。sibling は [begin,end) の番号だけが有効。
    for (int end = static_cast<int>(groups.size()); end > 1;)
    {
        int begin = end;
        while (groups[begin - 1].top == groups[end - 1].top)
        {
            --begin;
            sibling[groups[begin].color] = begin;
        }

        std::uint64_t previous = 0;
        for (int i = begin; i < end; ++i)
        {
            auto &a = groups[i];
            const std::uint64_t w = a.weight;
            result.one_color += w * (w + 1) / 2;
            // 同じ top に接する成分どうしは、親成分の辺を通らない。
            result.two_colors += previous * w;
            previous += w;
            for (int j = a.first; j != 0; j = groups[j].next)
            {
                auto &b = groups[j];
                // A に片端がある組と、A の異なる頂点に接する同色の枝どうし。
                result.two_colors += (w + sum[b.color]) * b.reach;
                sum[b.color] += b.reach;

                // A の枝が兄弟 K の色で始まるなら、その届く範囲と K を組にできる。
                const int k = sibling[b.color];
                // B は既に処理済みなので、最後に記録した同色の番号は必ず begin 以上。
                if (k < end)
                {
                    result.two_colors += static_cast<std::uint64_t>(b.reach) * groups[k].weight;
                    if (i < k)
                    {
                        // 両側とも枝に延ばす組は、後で K を処理するときに数える。
                        b.link = groups[k].pending;
                        groups[k].pending = j;
                    }
                }
            }
            // 親から A に入り、親の色と A の色だけで届く辺数。
            a.reach = a.weight + sum[groups[a.parent].color];
            for (int j = a.pending; j != 0; j = groups[j].link)
            {
                const auto &source = groups[groups[j].parent];
                result.two_colors += static_cast<std::uint64_t>(groups[j].reach) * sum[source.color];
            }
            for (int j = a.first; j != 0; j = groups[j].next)
            {
                sum[groups[j].color] = 0;
            }
        }
        end = begin;
    }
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
    int n{}, colors{};
    verify_in >> n >> colors;
    std::vector<sirkit::TreeColorEdge> edges(n - 1);
    for (auto &[u, v, color] : edges)
    {
        verify_in >> u >> v >> color;
        --u;
        --v;
    }
    verify_out << sirkit::tree_edge_color_path_counts(n, edges).two_colors << '\n';
}
