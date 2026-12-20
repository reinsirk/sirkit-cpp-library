#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: f9b71483b1b0ecdda351c605e0fd735068817d47f8f7c2a45293a5f6f5231fad
// Verify: https://atcoder.jp/contests/abc279/tasks/abc279_d
// Submission: https://atcoder.jp/contests/abc279/submissions/81566876

// Library: Algorithm/Extremum_Search.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（極値探索）: https://info.atcoder.jp/entry/algorithm_lectures/extremum_search
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/extremum_search.md
//
// API一覧
// binary_local_minimum / interval_halving_local_minimum / fibonacci_local_minimum(n,f,less={}):
//   [0,n) で隣より悪くない添字を1つ返す。単峰なら最小点。
// ternary_unimodal_minimum(n,f,less={}): 単峰列の最小点。一般の列には使えない。
// cyclic_binary_local_minimum / cyclic_interval_halving_local_minimum /
// cyclic_fibonacci_local_minimum(n,f,less={}): 周期nの極小点を1つ返す。
// cyclic_local_extrema(n,f,less={}): 周期列の極小点・極大点。比較は2ceil(log2 n)回以下。
//   n>=1。添字はint64_t。各探索はO(log(n+1))回評価、補助領域O(1)。
// ternary_search / golden_section_search(l,r,f,iterations=80,less={}): 実数単峰関数の最小点を挟む。
//   有限なl<=r。最大で反復数の2倍 / 反復数+1回評価。lessを逆順にすると最大化。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <stdexcept>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EXTREMUM_SEARCH_DEFINED
#define SIRKIT_EXTREMUM_SEARCH_DEFINED

template<class F, class Less = std::less<>>
std::int64_t fibonacci_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    // Positions are one-based. Beyond n every probe loses without a call to f.
    std::uint64_t left = 1, right = 1;
    const auto size = static_cast<std::uint64_t>(n);
    while (left + right <= size)
    {
        right += left;
        left = right - left;
    }
    auto pos = left;
    auto best = f(static_cast<std::int64_t>(pos - 1));
    while (left != right)
    {
        const bool forward = right > left;
        const auto step = forward ? right - left : left - right;
        const auto probe = forward ? pos + step : pos - step;
        if (forward) right = step;
        else left = step;
        if (probe > size) continue;
        auto value = f(static_cast<std::int64_t>(probe - 1));
        if (less(value, best))
        {
            best = std::move(value);
            pos = probe;
            std::swap(left, right);
        }
    }
    return static_cast<std::int64_t>(pos - 1);
}

namespace detail {
template<class F, class Less>
std::int64_t extremum_binary(std::int64_t l, std::int64_t r, F &f, Less &less)
{
    while (l < r)
    {
        const auto m = l + (r - l) / 2;
        if (less(f(m + 1), f(m))) l = m + 1;
        else r = m;
    }
    return l;
}

template<class F, class Less>
std::uint64_t extremum_halve(std::uint64_t l, std::uint64_t p, std::uint64_t r, F &f, Less &less)
{
    auto best = f(p);
    while (p - l > 1 || r - p > 1)
    {
        const auto x = l + (p - l) / 2, y = r - (r - p) / 2;
        auto improve = [&](auto q, auto &opposite) {
            auto value = f(q);
            if (!less(value, best)) return false;
            best = std::move(value);
            opposite = p;
            p = q;
            return true;
        };
        if (x != l && improve(x, r)) continue;
        if (y != r && improve(y, l)) continue;
        l = x;
        r = y;
    }
    return p;
}

// Orient the first edge upward. The two halves of the final bracket
// contain opposite changes of slope, even when consecutive values tie.
template<bool Both, class F, class Less>
auto extremum_cycle(std::int64_t n, F &f, Less &less)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty cycle");
#endif
    using Index = std::int64_t;
    std::pair<Index, Index> result{};
    if (n > 1)
    {
        auto at = [&](Index i) { return f(i == n ? Index{0} : i); };
        const bool reverse = less(at(1), at(0));
        auto before = [&](const auto &a, const auto &b) {
            return reverse ? less(b, a) : less(a, b);
        };
        Index l = 0, r = n, m;
        // At both ends i the edge i -> i+1 is nondecreasing,
        // and at(l+1) >= at(r). Thus r-l cannot shrink below 2.
        while (true)
        {
            m = l + (r - l) / 2;
            const auto mid = at(m);
            if (!before(mid, at(m + 1))) break;
            if (before(mid, at(l + 1))) r = m;
            else l = m;
        }
        auto after = [&](const auto &a, const auto &b) { return before(b, a); };
        if (Both || !reverse) result.first = extremum_binary(m + 1, r, at, before);
        if (Both || reverse) result.second = extremum_binary(l + 1, m, at, after);
        if (result.first == n) result.first = 0;
        if (reverse) std::swap(result.first, result.second);
    }
    if constexpr (Both) return result;
    else return result.first;
}
} // namespace detail

template<class F, class Less = std::less<>>
std::int64_t binary_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    return detail::extremum_binary(0, n - 1, f, less);
}

template<class F, class Less = std::less<>>
std::int64_t interval_halving_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    auto at = [&](std::uint64_t i) { return f(static_cast<std::int64_t>(i - 1)); };
    const auto r = static_cast<std::uint64_t>(n) + 1;
    return detail::extremum_halve(0, r / 2, r, at, less) - 1;
}

template<class F, class Less = std::less<>>
std::int64_t ternary_unimodal_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty sequence");
#endif
    std::int64_t l = 0, r = n - 1;
    while (r - l >= 3)
    {
        const auto step = (r - l) / 3;
        if (less(f(r - step), f(l + step))) l += step;
        else r -= step;
    }
    return detail::extremum_binary(l, r, f, less);
}

template<class F, class Less = std::less<>>
std::int64_t cyclic_interval_halving_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty cycle");
#endif
    const auto size = static_cast<std::uint64_t>(n);
    auto at = [&](std::uint64_t i) { return f(static_cast<std::int64_t>(i < size ? i : i - size)); };
    const auto p = detail::extremum_halve(0, size, 2 * size, at, less);
    return p < size ? p : p - size;
}

template<class F, class Less = std::less<>>
std::int64_t cyclic_fibonacci_local_minimum(std::int64_t n, F &&f, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0) throw std::invalid_argument("empty cycle");
#endif
    const auto size = static_cast<std::uint64_t>(n);
    // Store F[k] and F[k-1]. The virtual longer side F[k+1] may not fit.
    std::uint64_t side = 1, step = 0, p = size;
    while (side < size)
    {
        side += step;
        step = side - step;
    }
    auto best = f(std::int64_t{0});
    bool forward = true;
    while (step)
    {
        bool moved = false;
        if (step < (forward ? 2 * size - p : p))
        {
            const auto q = forward ? p + step : p - step;
            auto value = f(static_cast<std::int64_t>(q < size ? q : q - size));
            if (less(value, best))
            {
                best = std::move(value);
                p = q;
                moved = true;
            }
        }
        if (!moved) forward = !forward;
        const auto next = side - step;
        side = step;
        step = next;
    }
    return static_cast<std::int64_t>(p < size ? p : p - size);
}

template<class F, class Less = std::less<>>
std::int64_t cyclic_binary_local_minimum(std::int64_t n, F &&f, Less less = {})
{
    return detail::extremum_cycle<false>(n, f, less);
}

template<class F, class Less = std::less<>>
std::pair<std::int64_t, std::int64_t> cyclic_local_extrema(
    std::int64_t n, F &&f, Less less = {})
{
    return detail::extremum_cycle<true>(n, f, less);
}

template<class Real, class F, class Less = std::less<>>
std::pair<Real, Real> ternary_search(Real l, Real r, F &&f, int iterations = 80, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!std::isfinite(l) || !std::isfinite(r) || l > r || iterations < 0)
        throw std::invalid_argument("invalid ternary search");
#endif
    for (int i = 0; i < iterations; ++i)
    {
        const Real x = std::lerp(l, r, Real{1} / 3), y = std::lerp(r, l, Real{1} / 3);
        if (!(x < y) || std::min(x - l, r - y) <= 0) break;
        if (less(f(y), f(x))) l = x;
        else r = y;
    }
    return {l, r};
}

template<class Real, class F, class Less = std::less<>>
std::pair<Real, Real> golden_section_search(Real l, Real r, F &&f, int iterations = 80, Less less = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!std::isfinite(l) || !std::isfinite(r) || l > r || iterations < 0)
        throw std::invalid_argument("invalid golden section search");
#endif
    if (iterations == 0 || l == r) return {l, r};
    constexpr Real ratio = std::numbers::phi_v<Real> - 1;
    Real x = std::lerp(r, l, ratio), y = std::lerp(l, r, ratio);
    if (!(x < y)) return {l, r};
    auto a = f(x), b = f(y);
    while (true)
    {
        if (less(b, a))
        {
            l = x;
            x = y;
            if (--iterations == 0) break;
            y = std::lerp(l, r, ratio);
            if (!(x < y)) break;
            a = std::move(b);
            b = f(y);
        }
        else
        {
            r = y;
            y = x;
            if (--iterations == 0) break;
            x = std::lerp(r, l, ratio);
            if (!(x < y)) break;
            b = std::move(a);
            a = f(x);
        }
    }
    return {l, r};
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


#include <cmath>
#include <cstdint>

int main()
{
    std::int64_t a{}, b{};
    verify_in >> a >> b;
    auto time = [&](std::int64_t i) {
        return a / std::sqrt(1.0L + i) + static_cast<long double>(b) * i;
    };
    const auto i = sirkit::fibonacci_local_minimum(a / b + 1, time);
    verify_out.fixed(12) << time(i) << '\n';
}
