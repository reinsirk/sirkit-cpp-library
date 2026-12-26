#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 5f209331fe871daacd8d3fb81226878efa163750b436226138274d5afb100bbc
// Verify: https://atcoder.jp/contests/abc104/tasks/abc104_d
// Submission: https://atcoder.jp/contests/abc104/submissions/81668308

// Library: Math/ModInt.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/modint.md
// API一覧
// StaticModInt<M> は固定法 M > 0。ModInt998244353 と ModInt1000000007 はその別名。
// DynamicModInt<Id> は Id ごとに法を共有する。ModInt は DynamicModInt<-1>。
// set_mod(m) は動的な法を設定する。初期値は 998244353。変更前の値は再利用しない。
// mod() は法、val() は標準剰余を返す。raw(v) は 0 <= v < mod() の値から作る。
// 整数からの変換、単項 +/-、加減乗算、++、--、等値比較は O(1)。
// pow(n) は非負整数乗で O(log(n+2))。inv() と除算は法と互いに素な値に対し O(log(m+1))。
// PrimeField との互換用に固定法では modulus と value() も使える。
// SKIP_RUNTIME_CHECKS で法・raw・指数・逆元の実行時検査を省略する。
#include <concepts>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace sirkit
{
#ifndef SIRKIT_MOD_INT_BASE_DEFINED
#define SIRKIT_MOD_INT_BASE_DEFINED
namespace detail
{
template <std::uint32_t M>
struct ModIntModulus
{
    static constexpr std::uint32_t modulus = M;
};

template <>
struct ModIntModulus<0>
{
};

// M == 0 は実行時に法を指定する型にだけ使う。
template <std::uint32_t M, int Id>
class ModIntBase : public ModIntModulus<M>
{
    inline static int current_modulus_ = 998244353;
    using Value = std::conditional_t<(M > std::numeric_limits<int>::max()), std::uint32_t, int>;
    std::uint32_t value_ = 0;

public:
    static constexpr Value mod()
    {
        if constexpr (M == 0)
            return current_modulus_;
        else
            return M;
    }

    static void set_mod(int m) requires(M == 0)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (m <= 0)
            throw std::invalid_argument("ModInt: nonpositive modulus");
#endif
        current_modulus_ = m;
    }

    constexpr ModIntBase() = default;

    template <std::integral I>
    constexpr ModIntBase(I x)
    {
        if constexpr (std::signed_integral<I>)
        {
            const auto r = x % static_cast<std::int64_t>(mod());
            value_ = static_cast<std::uint32_t>(r < 0 ? r + mod() : r);
        }
        else
            value_ = static_cast<std::uint32_t>(x % static_cast<std::uint32_t>(mod()));
    }

    static constexpr ModIntBase raw(Value v)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::uint32_t>(v) >= static_cast<std::uint32_t>(mod()))
            throw std::out_of_range("ModInt: raw value outside [0, mod())");
#endif
        ModIntBase result;
        result.value_ = static_cast<std::uint32_t>(v);
        return result;
    }

    constexpr Value val() const { return static_cast<Value>(value_); }
    constexpr std::uint32_t value() const requires(M != 0) { return value_; }

    constexpr ModIntBase &operator+=(ModIntBase rhs)
    {
        const auto sum = std::uint64_t{value_} + rhs.value_;
        const auto m = static_cast<std::uint32_t>(mod());
        value_ = static_cast<std::uint32_t>(sum < m ? sum : sum - m);
        return *this;
    }

    constexpr ModIntBase &operator-=(ModIntBase rhs)
    {
        if (value_ < rhs.value_)
            value_ = static_cast<std::uint32_t>(mod()) - (rhs.value_ - value_);
        else
            value_ -= rhs.value_;
        return *this;
    }

    constexpr ModIntBase &operator*=(ModIntBase rhs)
    {
        value_ = static_cast<std::uint32_t>(std::uint64_t{value_} * rhs.value_ % mod());
        return *this;
    }

    constexpr ModIntBase &operator/=(ModIntBase rhs) { return *this *= rhs.inv(); }
    constexpr ModIntBase operator+() const { return *this; }
    constexpr ModIntBase operator-() const { return ModIntBase{} - *this; }
    constexpr ModIntBase &operator++() { return *this += 1; }
    constexpr ModIntBase &operator--() { return *this -= 1; }
    constexpr ModIntBase operator++(int)
    {
        const auto old = *this;
        ++*this;
        return old;
    }
    constexpr ModIntBase operator--(int)
    {
        const auto old = *this;
        --*this;
        return old;
    }

    template <std::integral I>
    constexpr ModIntBase pow(I n) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (std::signed_integral<I>)
            if (n < 0)
                throw std::invalid_argument("ModInt: negative exponent");
#endif
        auto exponent = n;
        ModIntBase result = 1, base = *this;
        while (exponent != 0)
        {
            if (exponent & 1)
                result *= base;
            base *= base;
            exponent >>= 1;
        }
        return result;
    }

    constexpr ModIntBase inv() const
    {
        // a, b と元の値に掛ける係数 x, y を並行して更新する。
        std::int64_t a = mod(), b = value_, x = 0, y = 1;
        while (b != 0)
        {
            const auto q = a / b;
            const auto r = a - q * b;
            const auto next = x - q * y;
            a = b;
            b = r;
            x = y;
            y = next;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (a != 1)
            throw std::domain_error("ModInt: inverse does not exist");
#endif
        return ModIntBase(x);
    }

    friend constexpr ModIntBase operator+(ModIntBase a, ModIntBase b) { return a += b; }
    friend constexpr ModIntBase operator-(ModIntBase a, ModIntBase b) { return a -= b; }
    friend constexpr ModIntBase operator*(ModIntBase a, ModIntBase b) { return a *= b; }
    friend constexpr ModIntBase operator/(ModIntBase a, ModIntBase b) { return a /= b; }
    friend constexpr bool operator==(ModIntBase a, ModIntBase b) { return a.value_ == b.value_; }
};
} // namespace detail
#endif

#ifndef SIRKIT_MOD_INT_DEFINED
#define SIRKIT_MOD_INT_DEFINED
template <std::uint32_t M>
    requires(M > 0)
using StaticModInt = detail::ModIntBase<M, 0>;

template <int Id = -1>
using DynamicModInt = detail::ModIntBase<0, Id>;

using ModInt998244353 = StaticModInt<998244353>;
using ModInt1000000007 = StaticModInt<1000000007>;
using ModInt = DynamicModInt<>;
#endif
} // namespace sirkit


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

#include <string>

int main()
{
    std::string s;
    verify_in >> s;
    sirkit::ModInt1000000007 ways = 1, a = 0, ab = 0, abc = 0;
    for (char c : s)
    {
        const int copies = c == '?' ? 3 : 1;
        abc = abc * copies + (c == 'C' || c == '?' ? ab : 0);
        ab = ab * copies + (c == 'B' || c == '?' ? a : 0);
        a = a * copies + (c == 'A' || c == '?' ? ways : 0);
        ways *= copies;
    }
    verify_out << abc.val() << '\n';
}
