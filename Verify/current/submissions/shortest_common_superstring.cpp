#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 7f72fedbe25c701d5565e18775ce73acb33509a8ef72320495d7a3674d966b55
// Verify: https://atcoder.jp/contests/abc343/tasks/abc343_g
// Submission: https://atcoder.jp/contests/abc343/submissions/81217770

// Library: String/Shortest_Common_Superstring.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（重なりと部分集合DP）: https://atcoder.jp/contests/abc343/editorial/9447
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/shortest_common_superstring.md
//
// API一覧
// shortest_common_superstring(words): 全ての語を連続部分文字列として含む最短の文字列を一つ返す。
// shortest_common_superstring_length(words): 同じ最短長をsize_tで返す。出力文字列の確保を省く。
// wordsはstring_viewの列。空の語・重複を含めて20語以下、合計UINT32_MAXバイト以下。
// Nは入力数、Sは合計長、Kは空・重複・他の語に含まれる語を除いた数。
// どちらもO(1+N+N*S+K^2*2^K)時間、O(1+S+N^2+K*2^K)領域。
// 対応するx86-64ではAVX2でDPを計算。SIRKIT_DISABLE_SIMDで専用経路を除外。
//
// [同梱のPrefix Function]
// prefix_function(text): 各接頭辞の真の接頭辞かつ接尾辞の最大長。O(n)時間・領域。
// find_occurrences(text,pattern): 一致の開始位置を昇順で返す。重複する出現も含む。
// 空のpatternは境界0からtext.size()までに一致。O(n+m)時間・O(m+k)領域、kは一致数。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <vector>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PREFIX_FUNCTION_DEFINED
#define SIRKIT_PREFIX_FUNCTION_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::size_t occurrence_boundary_count(std::size_t size, std::size_t capacity)
{
    if (size >= capacity)
    {
        throw std::length_error("find_occurrences: too many occurrences");
    }
    return size + 1;
}
} // namespace detail

inline std::vector<std::size_t> prefix_function(std::string_view text)
{
    std::vector<std::size_t> length(text.size());
    for (std::size_t i = 1; i < text.size(); ++i)
    {
        auto previous = length[i - 1];
        while (previous != 0 && text[i] != text[previous])
        {
            previous = length[previous - 1];
        }
        length[i] = previous + (text[i] == text[previous]);
    }
    return length;
}

inline std::vector<std::size_t> find_occurrences(std::string_view text, std::string_view pattern)
{
    std::vector<std::size_t> result;
    if (pattern.empty())
    {
        result.resize(detail::occurrence_boundary_count(text.size(), result.max_size()));
        std::iota(result.begin(), result.end(), std::size_t{0});
        return result;
    }

    const auto border = prefix_function(pattern);
    std::size_t matched = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        while (matched != 0 && text[i] != pattern[matched])
        {
            matched = border[matched - 1];
        }
        matched += text[i] == pattern[matched];
        if (matched == pattern.size())
        {
            result.push_back(i - (matched - 1));
            matched = border[matched - 1];
        }
    }
    return result;
}

#endif

#ifndef SIRKIT_SHORTEST_COMMON_SUPERSTRING_DEFINED
#define SIRKIT_SHORTEST_COMMON_SUPERSTRING_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::uint32_t superstring_add_length(std::uint32_t total, std::size_t length)
{
    if (length > std::numeric_limits<std::uint32_t>::max() - total)
    {
        throw std::length_error("shortest_common_superstring: total length exceeds UINT32_MAX");
    }
    return total + static_cast<std::uint32_t>(length);
}

struct SuperstringPattern
{
    std::string_view word, head;
    std::array<std::uint8_t, 256> shift;
    std::vector<std::size_t> border;

    explicit SuperstringPattern(std::string_view pattern)
        : word(pattern), head(pattern.substr(0, 32))
    {
        shift.fill(static_cast<std::uint8_t>(head.size() + 1));
        for (std::size_t i = 0; i < head.size(); ++i)
        {
            shift[static_cast<unsigned char>(head[i])] = static_cast<std::uint8_t>(head.size() - i);
        }
    }

    std::size_t overlap(std::string_view text)
    {
        bool compared = false;
        for (std::size_t pos = 0; pos < text.size();)
        {
            if (text[pos] != word.front())
            {
                pos = text.find(word.front(), pos + 1);
                if (pos == std::string_view::npos)
                {
                    return 0;
                }
            }
            const auto suffix = text.substr(pos);
            if (suffix.size() <= head.size())
            {
                if (word.starts_with(suffix))
                {
                    return suffix.size();
                }
                ++pos;
                continue;
            }
            if (suffix.starts_with(head))
            {
                // 長い候補を何度も直接照合すると二乗時間になる。2回目以降は KMP に任せる。
                if (compared)
                {
                    return scan(suffix);
                }
                const auto common = std::min(suffix.size(), word.size());
                if (suffix.substr(0, common) == word.substr(0, common))
                {
                    return common;
                }
                compared = true;
            }
            // 照合窓の直後のバイトを手掛かりに、次の候補まで飛ばす。
            pos += shift[static_cast<unsigned char>(suffix[head.size()])];
        }
        return 0;
    }

    std::size_t scan(std::string_view text)
    {
        // 残りが語の長さ以下なら、完全一致でも部分的な重なりでも末尾のバイトが必要。
        if (text.size() <= word.size() && word.find(text.back()) == std::string_view::npos)
        {
            return 0;
        }
        if (border.empty())
        {
            border = prefix_function(word);
        }
        std::size_t matched = 0;
        for (const char byte : text)
        {
            if (byte == word[matched])
            {
                if (++matched == word.size())
                {
                    return matched;
                }
                continue;
            }
            while (matched != 0)
            {
                matched = border[matched - 1];
                if (byte == word[matched])
                {
                    ++matched;
                    break;
                }
            }
        }
        return matched;
    }
};

struct SuperstringGraph
{
    static constexpr std::size_t kLimit = 20;
    using Row = std::array<std::uint32_t, kLimit>;
    // overlap[next][last] は last の末尾と next の先頭が一致する最大長。
    std::array<Row, kLimit> overlap;
    std::uint32_t count = 0, minimum = 0, unit = 0;

    std::uint32_t weight(std::uint32_t next, std::uint32_t last) const
    {
        return (overlap[next][last] - minimum) / unit;
    }

    template <class Score>
    struct Component
    {
        using Matrix = std::array<std::array<Score, kLimit>, kLimit>;
        Row vertex;
        std::uint32_t count = 0, full = 0, active = 0;
        Score maximum = 0;
        bool shifted = false;
        std::unique_ptr<Score[]> table;

        Score *row(std::uint32_t mask) const
        {
            // 末尾の語が集合に含まれる列だけが有効。補集合と同じ行に詰める。
            return table.get() + std::min(mask, full ^ mask) * count;
        }

        Score base(std::uint32_t mask) const
        {
            if (shifted && mask != 0)
            {
                // 最大の辺を W とすると同じ行の差は 2W 以下。加算後も 5W 分あれば収まる。
                constexpr auto kMargin = (std::numeric_limits<Score>::max() / 5) * 2;
                return static_cast<Score>(row(mask)[std::countr_zero(mask)] - kMargin);
            }
            return 0;
        }

        void update_maximum()
        {
            const auto offset = base(active);
            Score best = 0;
            for (auto bits = active; bits != 0; bits &= bits - 1)
            {
                const auto last = std::countr_zero(bits);
                best = std::max(best, static_cast<Score>(row(active)[last] - offset));
            }
            maximum = static_cast<Score>(best + offset);
        }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        [[gnu::always_inline]]
#endif
        void fill(const Matrix &outgoing)
        {
            // 空集合から長さ1の状態を全て設定する。遷移先の集合は常に今の集合より大きい。
            for (std::uint32_t mask = 0; mask < full; ++mask)
            {
                const auto offset = base(mask);
                const auto *values = row(mask);
                std::array<Score, kLimit> extension{};
                for (auto bits = mask; bits != 0; bits &= bits - 1)
                {
                    const auto last = std::countr_zero(bits);
                    const auto current = static_cast<Score>(values[last] - offset);
                    // 全列をまとめて更新する。計算結果を使うのは未使用の語だけ。
                    for (std::size_t j = 0; j < kLimit; ++j)
                    {
                        const auto score = static_cast<Score>(current + outgoing[last][j]);
                        extension[j] = std::max(extension[j], score);
                    }
                }
                for (auto bits = full ^ mask; bits != 0; bits &= bits - 1)
                {
                    const auto next = std::countr_zero(bits);
                    row(mask | (std::uint32_t{1} << next))[next] = static_cast<Score>(extension[next] + offset);
                }
            }
        }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        [[gnu::target("avx2")]]
        void fill_avx2(const Matrix &outgoing)
        {
            fill(outgoing);
        }
#endif

        void build(const SuperstringGraph &graph, std::uint32_t upper)
        {
            full = active = (std::uint32_t{1} << count) - 1;
            shifted = upper > std::numeric_limits<Score>::max();
            table = std::make_unique_for_overwrite<Score[]>(((full + 1) / 2) * count);
            Matrix outgoing{};
            for (std::uint32_t i = 0; i < count; ++i)
            {
                for (std::uint32_t j = 0; j < count; ++j)
                {
                    outgoing[i][j] = static_cast<Score>(graph.weight(vertex[j], vertex[i]));
                }
            }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
            if (count >= 8 && __builtin_cpu_supports("avx2"))
            {
                fill_avx2(outgoing);
            }
            else
#endif
            {
                fill(outgoing);
            }
            update_maximum();
        }
    };

    template <class Score>
    void solve(Row &order, std::uint32_t upper) const
    {
        std::array<Component<Score>, kLimit> groups;
        Row owner, position;
        const auto full = (std::uint32_t{1} << count) - 1;
        auto remaining = full;
        // 正の重みがどちら向きにもない成分間では、重なりの得点を独立に最大化できる。
        for (std::uint32_t id = 0; remaining != 0; ++id)
        {
            auto &part = groups[id];
            auto queue = remaining & -remaining;
            remaining ^= queue;
            while (queue != 0)
            {
                const auto i = std::countr_zero(queue);
                queue &= queue - 1;
                owner[i] = id;
                position[i] = part.count;
                part.vertex[part.count++] = i;
                for (auto bits = remaining; bits != 0; bits &= bits - 1)
                {
                    const auto j = std::countr_zero(bits);
                    if (overlap[i][j] > minimum || overlap[j][i] > minimum)
                    {
                        queue |= std::uint32_t{1} << j;
                        remaining ^= std::uint32_t{1} << j;
                    }
                }
            }
            part.build(*this, upper);
        }
        std::uint32_t next = 0;
        remaining = full;
        for (std::uint32_t index = 0; index < count; ++index)
        {
            // 他の連結成分の最適値は同じ。末尾を固定した成分の増減だけを比較する。
            std::int64_t best = -1;
            std::uint32_t last = 0;
            for (auto bits = remaining; bits != 0; bits &= bits - 1)
            {
                const auto i = std::countr_zero(bits);
                const auto &part = groups[owner[i]];
                const auto value = part.row(part.active)[position[i]];
                const auto deficit = static_cast<Score>(part.maximum - value);
                const auto bonus = index == 0 ? 0 : weight(next, i);
                const auto gain = std::int64_t{bonus} - deficit;
                if (gain > best)
                {
                    best = gain;
                    last = i;
                }
            }
            order[index] = next = last;
            remaining ^= std::uint32_t{1} << last;
            auto &part = groups[owner[last]];
            part.active ^= std::uint32_t{1} << position[last];
            part.update_maximum();
        }
    }

    void arrange(const Row &retained, Row &order)
    {
        // 残った語の元の添字は昇順。左から詰めれば未読の列を上書きしない。
        minimum = count == 1 ? 0 : std::numeric_limits<std::uint32_t>::max();
        for (std::uint32_t i = 0; i < count; ++i)
        {
            for (std::uint32_t j = 0; j < count; ++j)
            {
                if (i != j)
                {
                    overlap[i][j] = overlap[i][retained[j]];
                    minimum = std::min(minimum, overlap[i][j]);
                }
            }
        }

        // どの順序も同じ本数の辺を使う。一律に最小値を引いてから最大公約数で割る。
        std::uint32_t upper = 0, greatest = 0;
        for (std::uint32_t i = 0; i < count; ++i)
        {
            overlap[i][i] = minimum;
            std::uint32_t maximum = 0;
            for (std::uint32_t j = 0; j < count; ++j)
            {
                const auto value = overlap[i][j] - minimum;
                unit = std::gcd(unit, value);
                maximum = std::max(maximum, value);
            }
            upper += maximum;
            greatest = std::max(greatest, maximum);
        }
        if (unit == 0)
        {
            std::iota(order.begin(), order.begin() + count, 0);
            return;
        }
        // 各語へ入る辺は高々1本。最大の辺の和は入力の合計長を超えない。
        upper /= unit;
        greatest /= unit;
        constexpr auto kMaxByteScore = std::numeric_limits<std::uint8_t>::max();
        constexpr auto kMaxShortScore = std::numeric_limits<std::uint16_t>::max();
        if (upper <= kMaxByteScore || greatest <= kMaxByteScore / 5)
        {
            solve<std::uint8_t>(order, upper);
        }
        else if (upper <= kMaxShortScore || greatest <= kMaxShortScore / 5)
        {
            solve<std::uint16_t>(order, upper);
        }
        else
        {
            solve<std::uint32_t>(order, upper);
        }
    }
};

inline std::size_t superstring_solve(std::span<const std::string_view> words, std::string *result)
{
    if (words.size() > SuperstringGraph::kLimit)
    {
        throw std::length_error("shortest_common_superstring: too many words");
    }
    std::uint32_t total_length = 0;
    std::array<std::string_view, SuperstringGraph::kLimit> candidates;
    std::uint32_t count = 0;
    for (const auto word : words)
    {
        total_length = superstring_add_length(total_length, word.size());
        const auto end = candidates.begin() + count;
        if (!word.empty() && std::find(candidates.begin(), end, word) == end)
        {
            candidates[count++] = word;
        }
    }
    if (count == 0)
    {
        return 0;
    }

    SuperstringGraph graph;
    SuperstringGraph::Row retained;
    std::size_t length = 0;
    for (std::uint32_t second = 0; second < count; ++second)
    {
        const auto word = candidates[second];
        SuperstringPattern pattern(word);
        bool contained = false;
        for (std::uint32_t first = 0; first < count; ++first)
        {
            if (first == second)
            {
                continue;
            }
            const auto common = pattern.overlap(candidates[first]);
            if (common == word.size())
            {
                contained = true;
                break;
            }
            graph.overlap[graph.count][first] = static_cast<std::uint32_t>(common);
        }
        if (!contained)
        {
            retained[graph.count++] = second;
            length += word.size();
        }
    }

    SuperstringGraph::Row order;
    graph.arrange(retained, order);
    const auto k = graph.count;
    for (auto index = k - 1; index != 0; --index)
    {
        length -= graph.overlap[order[index - 1]][order[index]];
    }
    if (result != nullptr)
    {
        result->reserve(length);
        *result += candidates[retained[order[k - 1]]];
        for (auto index = k - 1; index != 0; --index)
        {
            const auto next = order[index - 1];
            *result += candidates[retained[next]].substr(graph.overlap[next][order[index]]);
        }
    }
    return length;
}
} // namespace detail

inline std::string shortest_common_superstring(std::span<const std::string_view> words)
{
    std::string result;
    detail::superstring_solve(words, &result);
    return result;
}

inline std::size_t shortest_common_superstring_length(std::span<const std::string_view> words)
{
    return detail::superstring_solve(words, nullptr);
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
#include <string>
#include <string_view>
#include <vector>

int main()
{
    std::size_t n = 0;
    verify_in >> n;
    std::vector<std::string> words(n);
    std::vector<std::string_view> views;
    views.reserve(n);
    for (auto &word : words)
    {
        verify_in >> word;
        views.push_back(word);
    }
    verify_out << sirkit::shortest_common_superstring_length(views) << '\n';
}
