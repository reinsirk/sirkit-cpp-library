#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 23c65c5582da130c92f1c076612ef3c9dafbfd8c9adbc1ca921a3ed520ec8bae
// Verify: https://atcoder.jp/contests/agc005/tasks/agc005_b
// Submission: https://atcoder.jp/contests/agc005/submissions/81516820

// Library: Algorithm/Subarray_Extrema.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subarray_extrema.md
// 参考（Verify問題）: https://atcoder.jp/contests/agc005/tasks/agc005_b
//
// API一覧
// subarray_extremum_spans(values,before=less): 各位置iが極値を代表する最大範囲[left,right)。同値なら左端を代表にする。
// この範囲内でiを含むすべての部分列がiに対応する。列は長さ付きランダムアクセスRange。
// subarray_extremum_sums_by_length<Sum>(values,before=less): 長さkの全連続部分列の極値の和を添字k-1に返す。
// beforeは狭義弱順序。lessなら最小、greaterなら最大。Sum{}は0、各要素から変換でき、加減算が有効なこと。
// 比較・加減算がO(1)なら各O(n)時間、O(n)領域。空列なら空列。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <functional>
#include <ranges>
#include <stdexcept>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBARRAY_EXTREMA_DEFINED
#define SIRKIT_SUBARRAY_EXTREMA_DEFINED
struct SubarrayExtremumSpan
{
    std::size_t left = 0, right = 0;
};

namespace detail
{
template <class Range>
concept SubarrayExtremumRange = std::ranges::random_access_range<const Range> && std::ranges::sized_range<const Range>;
}

template <detail::SubarrayExtremumRange Range, class Compare = std::less<>>
std::vector<SubarrayExtremumSpan> subarray_extremum_spans(const Range &values, const Compare &before = {})
{
    const auto size = static_cast<std::size_t>(std::ranges::size(values));
    const auto first = std::ranges::begin(values);
    using Distance = std::ranges::range_difference_t<const Range>;
    std::vector<SubarrayExtremumSpan> spans;
    spans.reserve(size);
    // 各左端はスタックで一つ下の位置+1（底なら0）。直前の左端は変数に残す。
    std::size_t left = 0;
    for (std::size_t i = 0; i < size; ++i)
    {
        if (i == 0 || !before(first[static_cast<Distance>(i)], first[static_cast<Distance>(i - 1)]))
        {
            left = i;
            spans.push_back({left, size});
            continue;
        }
        spans.back().right = i;
        while (left != 0)
        {
            if (!before(first[static_cast<Distance>(i)], first[static_cast<Distance>(left - 1)]))
            {
                break;
            }
            // 連続した4候補の一番下より新しい値が優先されれば、残り3個も同時に外せる。
            const bool consecutive = left >= 4 && spans[left - 1].left == left - 1 &&
                                     spans[left - 2].left == left - 2 && spans[left - 3].left == left - 3;
            const bool remove_four = consecutive &&
                before(first[static_cast<Distance>(i)], first[static_cast<Distance>(left - 4)]);
            if (remove_four)
            {
                spans[left - 1].right = spans[left - 2].right = i;
                spans[left - 3].right = spans[left - 4].right = i;
                left = spans[left - 4].left;
                continue;
            }
            auto &span = spans[left - 1];
            span.right = i;
            left = span.left;
        }
        spans.push_back({left, size});
    }
    return spans;
}

template <class Sum, detail::SubarrayExtremumRange Range, class Compare = std::less<>>
std::vector<Sum> subarray_extremum_sums_by_length(const Range &values, const Compare &before = {})
{
    const auto size = static_cast<std::size_t>(std::ranges::size(values));
    if (size == 0)
    {
        return {};
    }
    std::vector<Sum> result;
    if (size > result.max_size() - 2)
    {
        throw std::length_error("subarray_extremum_sums_by_length: result exceeds table capacity");
    }
    result.resize(size + 2);
    const auto spans = subarray_extremum_spans(values, before);
    const auto first = std::ranges::begin(values);
    using Distance = std::ranges::range_difference_t<const Range>;
    // 左右の端の選び方は長さに対して台形になる。傾きの変化点だけ加算する。
    for (std::size_t i = 0; i < size; ++i)
    {
        const auto value = static_cast<Sum>(first[static_cast<Distance>(i)]);
        const auto left = i - spans[i].left + 1;
        const auto right = spans[i].right - i;
        result[0] += value;
        result[left] -= value;
        result[right] -= value;
        result[left + right] += value;
    }
    Sum slope{}, value{};
    for (std::size_t i = 0; i < size; ++i)
    {
        slope += result[i];
        value += slope;
        result[i] = value;
    }
    result.resize(size);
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

#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<std::uint64_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    const auto sums = sirkit::subarray_extremum_sums_by_length<std::uint64_t>(values);
    verify_out << std::accumulate(sums.begin(), sums.end(), std::uint64_t{0}) << '\n';
}
