#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 32e369a861db7a02d54a9154b0bd248d9f6ce7615430886bbaa5a867af7d2cdf
// Verify: https://atcoder.jp/contests/abc369/tasks/abc369_g
// Submission: https://atcoder.jp/contests/abc369/submissions/81728834

// Library: Graph/Tree_Path_Coverage.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（根からのパスが覆う辺の重み）: https://atcoder.jp/contests/abc369/editorial/10843
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_path_coverage.md
//
// API一覧
// TreePathCoverageEdge{from,to,weight=1}: 0始まりの無向辺。重みは非負のint64_t。
// maximum_tree_path_coverage(n,edges,root=0,rewards={}): 根から選んだ各頂点までのパスの和集合を最適化。
// 辺の重みを1度ずつ数え、選んだ頂点だけの利得を加える。利得は長さnのint64_t列。省略時は全て0。
// TreePathCoverage{scores,order}: scores[k]は異なるk頂点を選ぶ最大値。orderの先頭k頂点がこれを達成。
// 根も選べる。n=0なら根を0とする。最大値がint64_tを超えるか下回るとoverflow_error。
// 64ビット固定でO(n+1)時間・領域。再帰なし。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_PATH_COVERAGE_DEFINED
#define SIRKIT_TREE_PATH_COVERAGE_DEFINED

struct TreePathCoverageEdge
{
    int from, to;
    std::int64_t weight = 1;
};

struct TreePathCoverage
{
    std::vector<std::int64_t> scores;
    std::vector<int> order;
};

[[nodiscard]] inline TreePathCoverage maximum_tree_path_coverage(int n, std::span<const TreePathCoverageEdge> edges,
                                                                 int root = 0, std::span<const std::int64_t> rewards = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0 || edges.size() != static_cast<std::size_t>(n == 0 ? 0 : n - 1) || (!rewards.empty() && rewards.size() != static_cast<std::size_t>(n)))
    {
        throw std::invalid_argument("maximum_tree_path_coverage: inconsistent sizes");
    }
    if (root < 0 || root >= std::max(n, 1))
    {
        throw std::out_of_range("maximum_tree_path_coverage: invalid root");
    }
#endif
    if (n == 0)
    {
        return {{0}, {}};
    }

    using Value = std::int64_t;
    constexpr auto kMin = std::numeric_limits<Value>::min();
    constexpr auto kMax = std::numeric_limits<Value>::max();
    std::vector<Value> gain(n);
    std::copy(rewards.begin(), rewards.end(), gain.begin());
    const auto better = [&](int x, int y)
    {
        return gain[x] == gain[y] ? x < y : gain[x] > gain[y];
    };

    // 葉を処理するキューは、後で答えの順列に使い回す。
    std::vector<int> order(n);
    int leaves;
    {
        // 葉から順に除く。残りの次数が1なら、隣接する頂点番号と辺の重みをXORから取り出せる。
        struct Node
        {
            int degree, neighbor_xor, best;
            Value weight_xor;
        };
        std::vector<Node> nodes(n);
        for (int i = 0; i < n - 1; ++i)
        {
            const auto [u, v, w] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("maximum_tree_path_coverage: invalid endpoint");
            }
            if (u == v || w < 0)
            {
                throw std::invalid_argument("maximum_tree_path_coverage: loop or negative weight");
            }
#endif
            ++nodes[u].degree;
            ++nodes[v].degree;
            nodes[u].neighbor_xor ^= v;
            nodes[u].weight_xor ^= w;
            nodes[v].neighbor_xor ^= u;
            nodes[v].weight_xor ^= w;
        }
        int tail = 0;
        for (int v = 0; v < n; ++v)
        {
            nodes[v].best = v;
            if (nodes[v].degree == 1 && v != root)
            {
                order[tail++] = v;
            }
        }
        leaves = tail;
        for (int head = 0; head < tail; ++head)
        {
            const int v = order[head];
            const auto [degree, parent, best, w] = nodes[v];
#ifndef SKIP_RUNTIME_CHECKS
            if (degree != 1)
            {
                throw std::invalid_argument("maximum_tree_path_coverage: disconnected");
            }
#endif
            // 部分木から最初の1個を選ぶときだけ、親辺の分も得られる。
            if (gain[best] > kMax - w)
            {
                throw std::overflow_error("maximum_tree_path_coverage: gain overflow");
            }
            gain[best] += w;
            auto &next = nodes[parent];
            if (better(best, next.best))
            {
                next.best = best;
            }
            next.neighbor_xor ^= v;
            next.weight_xor ^= w;
            if (--next.degree == 1 && parent != root)
            {
                order[tail++] = parent;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (tail != n - 1)
        {
            throw std::invalid_argument("maximum_tree_path_coverage: cycle");
        }
#endif
    }

    // 同じ利得なら頂点番号の小さい順。部分木で代表を決めた順序と合わせる。
    std::iota(order.begin(), order.end(), 0);
    constexpr int kSmall = 128;
    if (n <= kSmall)
    {
        std::sort(order.begin(), order.end(), better);
    }
    else if (rewards.empty() && leaves <= kSmall)
    {
        // 正の増分を持つ頂点は、互いに異なる葉を1つずつ割り当てられる。
        // 正の分だけを並べ、残りは頂点番号の順に埋める。
        int active = 0;
        for (int v = 0; v < n; ++v)
        {
            if (gain[v] != 0)
            {
                order[active++] = v;
            }
        }
        std::sort(order.begin(), order.begin() + active, better);
        for (int v = 0; v < n; ++v)
        {
            if (gain[v] == 0)
            {
                order[active++] = v;
            }
        }
    }
    else
    {
        // 符号ビット以外の反転で符号付き降順を符号なし昇順に変える。
        const auto key = [&](int v)
        {
            return static_cast<std::uint64_t>(gain[v]) ^ kMax;
        };
        std::uint64_t different = 0;
        for (int v = 1; v < n; ++v)
        {
            different |= key(v) ^ key(0);
        }
        std::vector<int> scratch(n);
        for (unsigned shift = 0; different != 0; shift += 8, different >>= 8)
        {
            if ((different & 255) == 0)
            {
                continue;
            }
            std::array<int, 256> counts{};
            const auto digit = [&](int v)
            {
                return (key(v) >> shift) & 255;
            };
            for (int v = 0; v < n; ++v)
            {
                ++counts[digit(v)];
            }
            int offset = 0;
            for (int &count : counts)
            {
                const int frequency = count;
                count = offset;
                offset += frequency;
            }
            for (int v : order)
            {
                scratch[counts[digit(v)]++] = v;
            }
            order.swap(scratch);
        }
    }
    std::vector<Value> scores;
    scores.reserve(static_cast<std::size_t>(n) + 1);
    scores.push_back(0);
    for (int v : order)
    {
        const auto sum = scores.back(), add = gain[v];
        if (add >= 0 ? sum > kMax - add : sum < kMin - add)
        {
            throw std::overflow_error("maximum_tree_path_coverage: score overflow");
        }
        scores.push_back(sum + add);
    }
    return {std::move(scores), std::move(order)};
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
    int n{};
    verify_in >> n;
    std::vector<sirkit::TreePathCoverageEdge> edges(n - 1);
    for (auto &[u, v, w] : edges)
    {
        verify_in >> u >> v >> w;
        --u;
        --v;
    }
    const auto result = sirkit::maximum_tree_path_coverage(n, edges);
    for (int k = 1; k <= n; ++k)
    {
        verify_out << 2 * result.scores[k] << '\n';
    }
}
