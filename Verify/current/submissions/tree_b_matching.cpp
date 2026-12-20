#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 7352fd60d66672f61b29f45acb86c2479816803b2e4cc93aae949cbf1fe75f2d
// Verify: https://atcoder.jp/contests/abc259/tasks/abc259_f
// Submission: https://atcoder.jp/contests/abc259/submissions/81561713

// Library: Graph/Tree_B_Matching.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（親辺を残す木DP）: https://atcoder.jp/contests/abc259/editorial/4296
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_b_matching.md
//
// API一覧
// maximum_weight_tree_b_matching(max_degree,edges): 各頂点の選択次数をmax_degree以下にして、辺重みの和を最大化。
// TreeBMatchingEdge{from,to,weight}: 頂点は0始まり、辺の重みは符号付き64ビット。
// TreeBMatchingResult{weight,edge_ids}: 最大値と、選んだ辺の入力添字。辺を選ばない解も許す。
// 非負の次数上限と無向木を渡す。空木・1頂点では重み0と空の辺列。最適値のint64_t超過はoverflow_error。
// 根を頂点0とし、利得の同点は辺番号の小さい順。返す列の順序は未規定。
// 親辺を使う場合の損失を葉から計算。非再帰。固定幅整数で最悪O(n+1)時間・領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_B_MATCHING_DEFINED
#define SIRKIT_TREE_B_MATCHING_DEFINED

struct TreeBMatchingEdge
{
    int from;
    int to;
    std::int64_t weight;
};

struct TreeBMatchingResult
{
    std::int64_t weight;
    std::vector<std::size_t> edge_ids;
};

namespace detail
{
inline void check_tree_b_matching_size(std::size_t n, std::size_t m)
{
    // 非空の木は m = n-1 が最大の頂点番号。辺番号と次数は unsigned に収まる。
    if (m != n - static_cast<std::size_t>(n != 0) || !std::in_range<int>(m))
    {
        throw std::invalid_argument("maximum_weight_tree_b_matching: invalid tree size");
    }
}

struct TreeBMatchingGain
{
    std::int64_t value;
    unsigned edge;
};

// 先頭 count 個が上位、count 番目がその中で最後の候補になるように分ける。
inline void tree_b_matching_select(std::span<TreeBMatchingGain> group, std::size_t count)
{
    const auto before = [](const auto &a, const auto &b)
    {
        return a.value != b.value ? a.value > b.value : a.edge < b.edge;
    };
    if (count == 1)
    {
        std::iter_swap(group.begin(), std::min_element(group.begin(), group.end(), before));
        return;
    }
    if (count == group.size())
    {
        std::iter_swap(group.end() - 1, std::max_element(group.begin(), group.end(), before));
        return;
    }

    // 共通の上位ビットを飛ばし、次の最大8ビットで境界を含む組だけを残す。
    // キーが同じなら次のキーへ。小さい組は最後にまとめて整列する。
    const auto narrow = [&](auto key)
    {
        while (group.size() > 16)
        {
            auto low = key(group.front()), high = low;
            for (const auto &item : group)
            {
                low = std::min(low, key(item));
                high = std::max(high, key(item));
            }
            if (low == high)
            {
                break;
            }
            const auto shift = std::max(0, static_cast<int>(std::bit_width(low ^ high)) - 8);
            const auto digit = [&](const auto &item) { return (key(item) >> shift) & 255u; };
            std::array<unsigned, 256> freq{};
            for (const auto &item : group)
            {
                ++freq[digit(item)];
            }
            unsigned d = 255;
            while (freq[d] < count)
            {
                count -= freq[d--];
            }
            const auto split = std::partition(group.begin(), group.end(), [&](const auto &item)
                                              { return digit(item) > d; });
            std::partition(split, group.end(), [&](const auto &item)
                           { return digit(item) == d; });
            group = group.subspan(static_cast<std::size_t>(split - group.begin()), freq[d]);
        }
    };
    narrow([](const auto &item) { return static_cast<std::uint64_t>(item.value); });
    narrow([](const auto &item) { return ~item.edge; });
    std::sort(group.begin(), group.end(), before);
}

struct TreeBMatchingNode
{
    // 残る辺の重み・番号・隣接点の XOR。葉なら親辺1本の情報が得られる。
    std::int64_t weight = 0;
    unsigned degree = 0;
    unsigned edge = 0;
    int neighbor = 0;
    // 正の利得を持つ子のリスト。葉を外した後は weight に利得、head に次の子を置く。
    int head = -1;
};
} // namespace detail

inline TreeBMatchingResult maximum_weight_tree_b_matching(
    std::span<const int> max_degree, std::span<const TreeBMatchingEdge> edges)
{
    const auto n = max_degree.size();
    detail::check_tree_b_matching_size(n, edges.size());
    if (n == 0)
    {
        return {0, {}};
    }
    std::vector<detail::TreeBMatchingNode> nodes(n);
    unsigned largest_degree = 0;
    for (unsigned i = 0; i < edges.size(); ++i)
    {
        const auto &[u, v, w] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || static_cast<std::size_t>(u) >= n || v < 0 || static_cast<std::size_t>(v) >= n)
        {
            throw std::out_of_range("maximum_weight_tree_b_matching: vertex out of range");
        }
#endif
        largest_degree = std::max(largest_degree, ++nodes[u].degree);
        largest_degree = std::max(largest_degree, ++nodes[v].degree);
        nodes[u].edge ^= i;
        nodes[v].edge ^= i;
        nodes[u].neighbor ^= v;
        nodes[v].neighbor ^= u;
        nodes[u].weight ^= w;
        nodes[v].weight ^= w;
    }

    // blocked_by[e] は e を外す条件になる親辺。always は決して選ばれない番兵。
    constexpr unsigned kSkip = std::numeric_limits<unsigned>::max();
    const auto always = static_cast<unsigned>(edges.size());
    std::vector<unsigned> blocked_by(n, kSkip);
    std::vector<detail::TreeBMatchingGain> gains;
    gains.reserve(largest_degree);
    const auto solve = [&](const detail::TreeBMatchingNode &node, int cap) -> std::int64_t
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (cap < 0)
        {
            throw std::invalid_argument("maximum_weight_tree_b_matching: negative degree limit");
        }
#endif
        if (cap == 0 || node.head == -1)
        {
            return 0;
        }
        const auto &first = nodes[node.head];
        if (first.head == -1)
        {
            blocked_by[first.edge] = cap == 1 ? node.edge : always;
            return cap == 1 ? first.weight : 0;
        }

        gains.clear();
        for (auto i = node.head; i != -1; i = nodes[i].head)
        {
            gains.push_back({nodes[i].weight, nodes[i].edge});
        }
        const auto limit = static_cast<std::size_t>(cap);
        auto unconditional = gains.size();
        std::int64_t penalty = 0;
        if (gains.size() >= limit)
        {
            detail::tree_b_matching_select(gains, limit);
            // 親辺を使うと、採用候補のうち最後の1本だけを諦める。
            unconditional = limit - 1;
            blocked_by[gains[unconditional].edge] = node.edge;
            penalty = gains[unconditional].value;
        }
        for (std::size_t i = 0; i < unconditional; ++i)
        {
            blocked_by[gains[i].edge] = always;
        }
        return penalty;
    };

    std::vector<unsigned> order;
    order.reserve(edges.size());
    for (std::size_t start = 1; start < n; ++start)
    {
        auto v = static_cast<int>(start);
        while (v != 0 && nodes[v].degree == 1)
        {
            auto &leaf = nodes[v];
            const auto u = leaf.neighbor;
            auto &parent = nodes[u];
            leaf.degree = 0;
            order.push_back(leaf.edge);
            --parent.degree;
            parent.edge ^= leaf.edge;
            parent.neighbor ^= v;
            parent.weight ^= leaf.weight;

            const auto penalty = solve(leaf, max_degree[v]);
            if (max_degree[v] != 0 && leaf.weight > penalty)
            {
                leaf.weight -= penalty;
                leaf.head = parent.head;
                parent.head = v;
            }
            v = u;
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (order.size() != edges.size())
    {
        throw std::invalid_argument("maximum_weight_tree_b_matching: graph is not a tree");
    }
#endif
    nodes[0].edge = always;
    solve(nodes[0], max_degree[0]);

    // 葉を外した順の逆に見れば、親辺の採否は確定している。
    TreeBMatchingResult result{0, {}};
    result.edge_ids.reserve(edges.size());
    for (auto it = order.rbegin(); it != order.rend(); ++it)
    {
        const auto id = *it;
        if (blocked_by[id] == kSkip)
        {
            continue;
        }
        if (blocked_by[blocked_by[id]] != kSkip)
        {
            blocked_by[id] = kSkip;
            continue;
        }
        // 正の利得を持つ辺だけを選ぶため、和は単調に増える。
        const auto w = edges[id].weight;
        if (w > std::numeric_limits<std::int64_t>::max() - result.weight)
        {
            throw std::overflow_error("maximum_weight_tree_b_matching: optimal weight does not fit int64_t");
        }
        result.weight += w;
        result.edge_ids.push_back(id);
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
    int n;
    verify_in >> n;
    std::vector<int> cap(n);
    for (int &value : cap)
    {
        verify_in >> value;
    }
    std::vector<TreeBMatchingEdge> edges(n - 1);
    for (auto &[from, to, weight] : edges)
    {
        verify_in >> from >> to >> weight;
        --from;
        --to;
    }
    verify_out << maximum_weight_tree_b_matching(cap, edges).weight << '\n';
}
