#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 1c447d5369002547dd219807484bc9079ec0a9aa679f654dffcb68cfb26c06ef
// Verify: https://atcoder.jp/contests/abc488/tasks/abc488_g
// Submission: https://atcoder.jp/contests/abc488/submissions/81725329

// Library: Math/Floor_Sum_Sqrt.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（床関数の和の相反関係）: https://atcoder.jp/contests/abc488/editorial/30231
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_sum_sqrt.md
//
// API一覧
// sum_floor_sqrt(n,a): i=1..n の floor(i√a) の和を返す。uint64_tを超えるとstd::overflow_error。
// sum_floor_sqrt_mod(n,a,modulus): 同じ和を正のmodulusで割った余り。0で割るとstd::invalid_argument。
// 引数は全てuint32_t。どちらもO(log(n+2))時間・O(1)追加領域。切り捨ては整数演算で確定する。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
namespace detail
{
#ifndef SIRKIT_FLOOR_SUM_SQRT_SCALED_DEFINED
#define SIRKIT_FLOOR_SUM_SQRT_SCALED_DEFINED

// floor(2^32 √a) は48ビットに収まる。
inline constexpr std::uint64_t FloorSumSqrtScaled(std::uint32_t a) noexcept
{
    if !consteval
    {
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        if constexpr (std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits >= 53)
        {
            // 真値を挟む両整数を表せるので、丸めで1大きくなった場合だけ戻す。
            const auto estimate = static_cast<std::uint64_t>(std::sqrt(static_cast<double>(a)) * 0x1p32);
            const auto square = static_cast<__uint128_t>(estimate) * estimate;
            return estimate - (square > (static_cast<__uint128_t>(a) << 64));
        }
#endif
    }
    std::uint64_t r = 0;
    for (std::uint64_t bit = 1U << 15; bit != 0; bit >>= 1)
    {
        const auto candidate = r + bit;
        if (candidate * candidate <= a)
        {
            r = candidate;
        }
    }
    auto remainder = a - r * r;
    if (remainder == 0)
    {
        return r << 32;
    }

    // √a の小数部を2進で32桁求める。次の桁が1なら (2s+1)^2 - (2s)^2 を引く。
    auto scaled = r;
    for (int i = 0; i < 32; ++i)
    {
        scaled *= 2;
        remainder *= 4;
        const auto difference = 2 * scaled + 1;
        if (remainder >= difference)
        {
            remainder -= difference;
            ++scaled;
        }
    }
    return scaled;
}
#endif

#ifndef SIRKIT_FLOOR_SUM_SQRT_PARTS_DEFINED
#define SIRKIT_FLOOR_SUM_SQRT_PARTS_DEFINED

// r = floor(√a) と、Σ floor(i(√a-r)) に分ける。後者は n(n-1)/2 以下。
inline constexpr std::pair<std::uint64_t, std::uint64_t> FloorSumSqrtParts(std::uint64_t n, std::uint32_t a) noexcept
{
    const auto scaled = FloorSumSqrtScaled(a);
    const auto r = static_cast<std::uint32_t>(scaled >> 32);
    const auto fraction = static_cast<std::uint32_t>(scaled);
    const auto delta = a - r * r;
    if (delta == 0)
    {
        return {r, 0};
    }

    // x = (√a-b)/c。各段で x を 1/x の小数部に置き換える。
    std::uint32_t b = r, c = 1;
    std::uint64_t sum = 0;
    bool add = true;
    while (n != 0)
    {
        // floor(n(√a-r)) は t-1 または t。n√a と nr+t の大小で決める。
        const auto t = ((n * fraction) >> 32) + 1;
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const auto threshold = static_cast<__uint128_t>(n * r + t);
        const bool take = threshold * threshold <= static_cast<__uint128_t>(n * n) * a;
#else
        // t^2 <= n(nΔ-2rt) と同値。1 <= t <= n なので t^2 も64ビットに収まる。
        const bool take = (t * t - 1) / n + 2 * r * t < n * delta;
#endif
        auto k = t - !take;
        // a = r²+1 なら 1/x = 2r+x なので b=r, c=1 のまま。
        std::uint32_t quotient = 2 * r;
        if (delta != 1)
        {
            k = ((r - b) * n + k) / c;
            c = (a - b * b) / c;
            quotient = (r + b) / c;
            b = quotient * c - b;
        }
        const auto term = n * k - k * (k + 1) / 2 * quotient;
        sum = add ? sum + term : sum - term;
        add = !add;
        n = k;
    }
    return {r, sum};
}
#endif
}

#ifndef SIRKIT_SUM_FLOOR_SQRT_DEFINED
#define SIRKIT_SUM_FLOOR_SQRT_DEFINED
[[nodiscard]] inline constexpr std::uint64_t sum_floor_sqrt(std::uint32_t n, std::uint32_t a)
{
    const auto [root, rest] = detail::FloorSumSqrtParts(n, a);
    const auto triangle = std::uint64_t{n} * (std::uint64_t{n} + 1) / 2;
    if (root != 0 && triangle > (std::numeric_limits<std::uint64_t>::max() - rest) / root)
    {
        throw std::overflow_error("sum_floor_sqrt: sum exceeds uint64_t");
    }
    return root * triangle + rest;
}
#endif

#ifndef SIRKIT_SUM_FLOOR_SQRT_MOD_DEFINED
#define SIRKIT_SUM_FLOOR_SQRT_MOD_DEFINED
[[nodiscard]] inline constexpr std::uint32_t sum_floor_sqrt_mod(std::uint32_t n, std::uint32_t a, std::uint32_t modulus)
{
    if (modulus == 0)
    {
        throw std::invalid_argument("sum_floor_sqrt_mod: zero modulus");
    }
    const auto [root, rest] = detail::FloorSumSqrtParts(n, a);
    const auto triangle = std::uint64_t{n} * (std::uint64_t{n} + 1) / 2;
    return static_cast<std::uint32_t>((root * (triangle % modulus) + rest) % modulus);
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

int main()
{
    int cases = 0;
    verify_in >> cases;
    while (cases-- > 0)
    {
        std::uint32_t n = 0, a = 0;
        verify_in >> n >> a;
        verify_out << sirkit::sum_floor_sqrt_mod(n, a, 998244353) << '\n';
    }
}
