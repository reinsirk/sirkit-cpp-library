#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: e2f2967c13c24cee95565d9ddb7c27abcfafc2d176f025dcbe879eaa976c2c0c
// Verify: https://atcoder.jp/contests/abc434/tasks/abc434_f
// Submission: https://atcoder.jp/contests/abc434/submissions/81752546

// Library: String/Lexicographic_Concatenation.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/lexicographic_concatenation.md
// 参考（並べ替えの原理）: https://info.atcoder.jp/entry/algorithm_lectures/lex_min_string_concatenation
//
// API一覧
// lexicographic_concatenation_order(words): 連結結果が辞書順最小になる0始まりの添字の並びを返す。
// second_lexicographic_concatenation(words): 全順列の連結結果を重複も含めて数え、辞書順で2番目を返す。
// 2語未満なら長さを検査せずnulloptを返す。wordsはstring_viewの列。空文字列も扱い、符号なしバイト順で比べる。
// n語、総長LでO(n+L+1)時間、戻り値を除きO(n+1)領域。通常版では読み取る総長がINT_MAX-2を超えるとlength_error。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_LEXICOGRAPHIC_CONCATENATION_DEFINED
#define SIRKIT_LEXICOGRAPHIC_CONCATENATION_DEFINED

namespace detail
{
inline std::size_t ExtendConcatenationLength(std::size_t length, std::size_t word)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr auto kLimit = static_cast<std::size_t>(std::numeric_limits<int>::max()) - 2;
    if (word > kLimit - length)
    {
        throw std::length_error("lexicographic_concatenation_order: input too long");
    }
#endif
    return length + word;
}

struct ConcatenationOrder
{
    std::vector<std::size_t> indices;
    std::size_t length = 0;
    bool tied = false;
};

// 総長が同じ2列を、空でない語どうしの境界まで順に比べる。
template <std::size_t N>
inline std::strong_ordering CompareConcatenations(std::array<std::string_view, N> left, std::array<std::string_view, N> right)
{
    for (std::size_t i = 0, j = 0; i < N;)
    {
        const auto length = std::min(left[i].size(), right[j].size());
        const auto different = left[i].substr(0, length) <=> right[j].substr(0, length);
        if (different != 0)
        {
            return different;
        }
        left[i].remove_prefix(length);
        right[j].remove_prefix(length);
        i += left[i].empty();
        j += right[j].empty();
    }
    return std::strong_ordering::equal;
}

// 空文字列は先頭に集める。短い方を a とし、先頭の a が一致すれば
// 残る b と「b の残り + a」を、b の切れ目で2回に分けて比べる。
inline std::strong_ordering ComparePeriodicWords(std::string_view a, std::string_view b)
{
    if (a.empty() || b.empty())
    {
        return b.empty() <=> a.empty();
    }
    const bool swapped = a.size() > b.size();
    if (swapped)
    {
        std::swap(a, b);
    }
    auto comparison = a <=> b.substr(0, a.size());
    if (comparison == 0 && a.size() != b.size())
    {
        const auto rest = b.size() - a.size();
        comparison = b.substr(0, rest) <=> b.substr(a.size());
        if (comparison == 0)
        {
            comparison = b.substr(rest) <=> a;
        }
    }
    return swapped ? 0 <=> comparison : comparison;
}

// 元の語の範囲で連続して読める共通部分を、1回に最大64バイト飛ばす。
inline std::size_t SkipCommonWordPrefix(std::span<const std::string_view> words,
                                        std::span<const std::size_t> ids, std::size_t depth)
{
    constexpr std::size_t kLookahead = 64;
    const auto first = words[ids.front()];
    if (depth >= first.size())
    {
        return depth;
    }
    const auto x = first.substr(depth, kLookahead);
    auto length = x.size();
    for (const auto id : ids.subspan(1))
    {
        const auto y = words[id];
        if (depth >= y.size())
        {
            return depth;
        }
        length = std::min(length, y.size() - depth);
        if (x.substr(0, length) != y.substr(depth, length))
        {
            const auto first_difference = std::mismatch(x.begin(), x.begin() + length, y.begin() + depth);
            length = static_cast<std::size_t>(first_difference.first - x.begin());
            if (length == 0)
            {
                break;
            }
        }
    }
    return depth + length;
}

inline unsigned char PeriodicByte(std::string_view word, std::size_t depth)
{
    if (depth >= word.size())
    {
        depth -= word.size();
        if (depth >= word.size())
        {
            depth %= word.size();
        }
    }
    return static_cast<unsigned char>(word[depth]);
}

// 周期列を先頭から1バイトずつ基数ソートする。同じ組で元の長さの2倍以上を
// 読んだ語どうしは以降も一致する。循環リストにつなぎ、代表だけを次の処理に残す。
inline void SortPeriodicWords(std::span<const std::string_view> words, std::span<std::size_t> order, bool uniform)
{
    struct Bucket
    {
        std::size_t first, end, depth;
    };
    constexpr std::size_t kSmall = 16;
    const auto less = [&](std::size_t a, std::size_t b)
    {
        return ComparePeriodicWords(words[a], words[b]) < 0;
    };
    if (order.size() > kSmall)
    {
        const auto begin = std::partition(order.begin(), order.end(), [&](std::size_t i)
                                          {
                                              return words[i].empty();
                                          });
        order = order.subspan(static_cast<std::size_t>(begin - order.begin()));
    }
    if (order.size() <= kSmall)
    {
        std::sort(order.begin(), order.end(), less);
        return;
    }
    const auto none = words.size();
    std::vector<Bucket> work{{0, order.size(), 0}};
    std::vector<std::size_t> scratch(order.size()), next;
    std::vector<unsigned char> digits(order.size());
    std::array<std::size_t, 256> count{}, pos{};
    while (!work.empty())
    {
        const auto [first, end, depth] = work.back();
        work.pop_back();
        if (uniform && depth == words.front().size())
        {
            continue;
        }
        if (end - first <= kSmall)
        {
            std::sort(order.begin() + first, order.begin() + end, less);
            continue;
        }
        count.fill(0);
        auto representative = none, active = first;
        for (auto i = first; i < end; ++i)
        {
            const auto id = order[i];
            const auto word = words[id];
            if (word.size() <= depth / 2)
            {
                if (representative != none)
                {
                    if (next.empty())
                    {
                        next.resize(words.size());
                        std::iota(next.begin(), next.end(), std::size_t{0});
                    }
                    std::swap(next[representative], next[id]);
                    continue;
                }
                representative = id;
            }
            order[active] = id;
            const auto digit = PeriodicByte(word, depth);
            digits[active++] = digit;
            ++count[digit];
        }
        std::fill(order.begin() + active, order.begin() + end, none);
        if (count[digits[first]] == active - first)
        {
            const auto shared = SkipCommonWordPrefix(words, order.subspan(first, active - first), depth + 1);
            work.push_back({first, active, shared});
            continue;
        }

        auto position = first;
        for (std::size_t label = 0; label < count.size(); ++label)
        {
            pos[label] = position;
            position += count[label];
            if (count[label] > 1)
            {
                work.push_back({pos[label], position, depth + 1});
            }
        }
        for (auto i = first; i < active; ++i)
        {
            scratch[pos[digits[i]]++] = order[i];
        }
        std::copy(scratch.begin() + first, scratch.begin() + active, order.begin() + first);
    }

    if (!next.empty())
    {
        scratch.clear();
        for (const auto id : order)
        {
            if (id == none)
            {
                continue;
            }
            auto i = id;
            do
            {
                scratch.push_back(i);
                i = next[i];
            } while (i != id);
        }
        std::copy(scratch.begin(), scratch.end(), order.begin());
    }
}

inline ConcatenationOrder BuildConcatenationOrder(std::span<const std::string_view> words, bool check_ties)
{
    ConcatenationOrder result;
    result.indices.resize(words.size());
    std::iota(result.indices.begin(), result.indices.end(), std::size_t{0});
    bool uniform = true;
    for (const auto word : words)
    {
        result.length = ExtendConcatenationLength(result.length, word.size());
        result.tied |= word.empty();
        uniform &= word.size() == words.front().size();
    }
    bool rises = false, falls = false;
    for (std::size_t i = 1; i < words.size(); ++i)
    {
        const auto cmp = ComparePeriodicWords(words[i - 1], words[i]);
        result.tied |= cmp == 0;
        rises |= cmp < 0;
        falls |= cmp > 0;
        if (rises && falls)
        {
            break;
        }
    }
    if (!rises || !falls)
    {
        if (falls)
        {
            std::reverse(result.indices.begin(), result.indices.end());
        }
        return result;
    }
    SortPeriodicWords(words, result.indices, uniform);
    if (check_ties && !result.tied)
    {
        result.tied = std::adjacent_find(result.indices.begin(), result.indices.end(),
                                         [&](std::size_t a, std::size_t b)
                                         {
                                             return ComparePeriodicWords(words[a], words[b]) == 0;
                                         }) != result.indices.end();
    }
    return result;
}

inline std::optional<std::string> ConcatenateInOrder(std::span<const std::string_view> words, std::span<const std::size_t> order, std::size_t length)
{
    std::optional<std::string> result{std::in_place};
    result->resize_and_overwrite(length, [&](char *dest, std::size_t) noexcept
                                 {
                                     for (const auto i : order)
                                     {
                                         const auto word = words[i];
                                         dest = std::copy(word.begin(), word.end(), dest);
                                     }
                                     return length;
                                 });
    return result;
}
}

[[nodiscard]] inline std::vector<std::size_t> lexicographic_concatenation_order(
    std::span<const std::string_view> words)
{
    return detail::BuildConcatenationOrder(words, false).indices;
}

[[nodiscard]] inline std::optional<std::string> second_lexicographic_concatenation(
    std::span<const std::string_view> words)
{
    if (words.size() < 2)
    {
        return std::nullopt;
    }
    if (words.size() == 2)
    {
        const auto size = detail::ExtendConcatenationLength(detail::ExtendConcatenationLength(0, words[0].size()), words[1].size());
        const std::size_t first = detail::ComparePeriodicWords(words[0], words[1]) < 0;
        return detail::ConcatenateInOrder(words, std::array{first, 1 - first}, size);
    }
    auto [indices, length, tied] = detail::BuildConcatenationOrder(words, true);
    const auto n = indices.size();
    if (!tied)
    {
        // 最後の組と重ならない隣接交換は、最後の組の交換より早く最小値と異なる。
        // 重複がなければ、末尾3語の2通りの隣接交換だけを比べる。
        const auto a = words[indices[n - 3]], b = words[indices[n - 2]], c = words[indices[n - 1]];
        const bool last = detail::CompareConcatenations(std::array{a, c, b}, std::array{b, a, c}) < 0;
        std::swap(indices[n - 2], indices[last ? n - 1 : n - 3]);
    }
    return detail::ConcatenateInOrder(words, indices, length);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <string>
#include <string_view>
#include <vector>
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
    int tests = 0;
    verify_in >> tests;
    while (tests--)
    {
        int n = 0;
        verify_in >> n;
        std::vector<std::string> words(n);
        std::vector<std::string_view> views;
        views.reserve(n);
        for (auto &word : words)
        {
            verify_in >> word;
            views.push_back(word);
        }
        verify_out << *second_lexicographic_concatenation(views) << '\n';
    }
}
