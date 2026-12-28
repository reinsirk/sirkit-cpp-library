#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 8b5de4574b88afe81b745d07baf83f8b9e951ba33554673abc82600bf98c8f4c
// Verify: https://atcoder.jp/contests/abc349/tasks/abc349_g
// Submission: https://atcoder.jp/contests/abc349/submissions/81729035

// Library: String/Inverse_Manacher.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（回文の対称性と復元）: https://atcoder.jp/contests/abc349/editorial/9782
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/inverse_manacher.md
//
// API一覧
// inverse_manacher(odd, even={}): 指定した最長回文の半径を持つ辞書順最小の非負整数列を返す。
// odd[i]は位置iを中心とする奇数回文の半径（中心を含む）、even[i]はi-1とiの間の偶数回文長の半分。
// 片方が空なら指定した偶奇だけを満たす。両方が空なら空列。復元できなければnullopt。
// 長さnがINT_MAX以上ならlength_error。両方が非空で長さが違えばinvalid_argument。
// SKIP_RUNTIME_CHECKSでは長さの一致だけを検査しない。O(n+1)時間、復元する列のほかはO(1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INVERSE_MANACHER_DEFINED
#define SIRKIT_INVERSE_MANACHER_DEFINED
namespace detail
{
inline int inverse_manacher_length(std::size_t size)
{
    if (size >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("inverse_manacher: sequence too long");
    }
    return static_cast<int>(size);
}
} // namespace detail

inline std::optional<std::vector<int>> inverse_manacher(
    std::span<const int> odd, std::span<const int> even = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!odd.empty() && !even.empty() && odd.size() != even.size())
    {
        throw std::invalid_argument("inverse_manacher: inconsistent lengths");
    }
#endif
    const int n = detail::inverse_manacher_length(std::max(odd.size(), even.size()));
    // [left,right) に収まる部分は、同じ回文の中で反転した中心と一致する。
    const auto matches = [](int left, int right, int i, int parity, std::span<const int> radii)
    {
        const int known = right - i;
        return known <= parity || std::min(radii[i], known) == std::min(radii[left + known - parity], known);
    };
    // まず偶奇別に検査する。ここで判明する矛盾には復元用の領域が要らない。
    const auto valid = [&](std::span<const int> radii, int parity)
    {
        int left = 0, right = 0;
        for (int i = 0; i < static_cast<int>(radii.size()); ++i)
        {
            const int r = radii[i];
            if (r < parity || r > std::min(i + parity, n - i) || !matches(left, right, i, parity, radii))
            {
                return false;
            }
            if (i + r > right)
            {
                left = i + parity - r;
                right = i + r;
            }
        }
        return true;
    };
    if (!valid(odd, 1) || !valid(even, 0))
    {
        return std::nullopt;
    }
    std::vector<int> result(n);
    // 確定した接頭辞の回文接尾辞を、直前の値ごとに最短のものだけ残す。
    // 長さは少なくとも 0,1,3,7,... と増えるので、禁止値数は bit_width(n) 以下。
    // 選ぶ最小の未使用値もこの上限以下で、unsigned のビット位置に収まる。
    unsigned blocked = 0;
    int left = 0, right = 0;
    const auto extend = [&](int i, int parity, std::span<const int> radii)
    {
        // 両方ある場合は、別の偶奇の回文に収まる場合も調べる。
        if (!odd.empty() && !even.empty() && !matches(left, right, i, parity, radii))
        {
            return false;
        }
        const int r = radii[i], end = i + r;
        if (end < right)
        {
            return true;
        }
        const int begin = i + parity - r;
        // [begin,end) のうち、まだ書いていない部分だけを反転して写す。
        if (end > right)
        {
            const int last = begin + (end - right);
            // 既に不一致の条件があるのは、書き込む先頭 right だけ。
            if ((blocked & (1U << result[last - 1])) != 0)
            {
                return false;
            }
            blocked = 0;
            std::reverse_copy(result.begin() + begin, result.begin() + last, result.begin() + right);
            left = begin;
            right = end;
        }
        if (begin > 0 && end < n)
        {
            // もう1組延ばすと回文ではなくなる。次に書く位置でこの値を禁じる。
            blocked |= 1U << result[begin - 1];
        }
        return true;
    };
    // 文字間、文字上の順で中心を訪ねる。位置 i を決める最後の機会は文字間の直後。
    for (int i = 0; i < n; ++i)
    {
        if (!even.empty() && !extend(i, 0, even))
        {
            return std::nullopt;
        }
        if (i == right)
        {
            result[i] = std::countr_one(blocked);
            blocked = 0;
            left = i;
            right = i + 1;
        }
        if (!odd.empty() && !extend(i, 1, odd))
        {
            return std::nullopt;
        }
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

#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<int> odd(n);
    for (int &r : odd)
    {
        verify_in >> r;
        ++r;
    }
    const auto result = sirkit::inverse_manacher(odd);
    if (!result)
    {
        verify_out << "No\n";
        return 0;
    }
    verify_out << "Yes\n";
    for (std::size_t i = 0; i < n; ++i)
    {
        verify_out << (*result)[i] + 1 << (i + 1 == n ? '\n' : ' ');
    }
}
