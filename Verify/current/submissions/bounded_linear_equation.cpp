#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ec1b3cc1cc969f96c559780c9fa33400f412498964d0fa058e646915ed1e2ae4
// Verify: https://atcoder.jp/contests/abc315/tasks/abc315_g
// Submission: https://atcoder.jp/contests/abc315/submissions/81729020

// Library: Math/Bounded_Linear_Equation.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（2 変数の整数解）: https://atcoder.jp/contests/abc315/editorial/7003
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/bounded_linear_equation.md
//
// API一覧
// BoundedLinearVariable{coefficient,count}: 係数と選択肢の数（ともに uint32_t）。値は 0 以上 count 未満。
// count_bounded_linear_solutions(x,y,target) / count_bounded_linear_solutions(x,y,z,target):
//   各変数に係数を掛けた総和が target になる整数の組数を返す。target と戻り値は uint64_t。
//   係数 0 も可。選択肢が 0 個の変数があれば答えは 0。答えが uint64_t を超えれば overflow_error。
//   最大係数を A として O(log(A+2)) 時間、O(1) 追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_BOUNDED_LINEAR_EQUATION_DEFINED
#define SIRKIT_BOUNDED_LINEAR_EQUATION_DEFINED

struct BoundedLinearVariable
{
    std::uint32_t coefficient;
    std::uint32_t count;
};

namespace detail::bounded_linear
{
using Word = std::uint64_t;
using Term = BoundedLinearVariable;

// 互いに素な正の 32 ビット整数。拡張 Euclid の係数の絶対値は m 以下。
// 1..m の代表を使うことで、m == 1 のときにも結果が正になる。
inline Word inverse(Word a, Word m)
{
    std::int64_t x = 1, y = 0;
    Word b = m;
    while (b)
    {
        const std::int64_t q = static_cast<std::int64_t>(a / b);
        a %= b;
        std::swap(a, b);
        x -= q * y;
        std::swap(x, y);
    }
    return static_cast<Word>(x > 0 ? x : x + static_cast<std::int64_t>(m));
}

// 0 <= i < n で floor((a*i+b)/m) を加算。和だけは 2^64 を法に計算する。
// 正規化した後は a,b < m かつ n,m は 32 ビット以内なので a*n+b は収まる。
inline Word floor_sum(Word n, Word m, Word a, Word b)
{
    Word result = 0;
    for (;;)
    {
        if (a >= m)
        {
            result += n * (n - 1) / 2 * (a / m);
            a %= m;
        }
        if (b >= m)
        {
            result += n * (b / m);
            b %= m;
        }
        const Word limit = a * n + b;
        if (limit < m)
        {
            return result;
        }
        n = limit / m;
        b = limit % m;
        std::swap(a, m);
    }
}

// D, D-step, ... の非負の項だけを対象に、px+qy=D の非負解を数える。
// p*u-q*k=1 より 1+floor(uD/q)-ceil(kD/p)。積を作る前に D を商と余りに分ける。
inline Word unbounded(Word p, Word q, Word u, Word k, Word d, Word step, Word last)
{
    last = std::min(last, d / step);
    d -= last * step;
    const Word n = last + 1;
    return n * (1 + u * (d / q) - k * (d / p)) + floor_sum(n, q, u * step, u * (d % q)) - floor_sum(n, p, k * step, k * (d % p) + (p - 1));
}

// 2 変数版と候補の少ない場合には床関数の和を作らず、解の整数パラメータの範囲を直接求める。

inline Word few(Term x, Term y, Term z, Word target)
{
    const Word a = x.coefficient, b = y.coefficient, c = z.coefficient;
    const Word g = std::gcd(a, b);
    const Word p = a / g, q = b / g, u = inverse(p, q);
    Word total = 0;
    for (Word i = 0; i < z.count && c * i <= target; ++i)
    {
        const Word remaining = target - c * i;
        if (remaining % g)
        {
            continue;
        }
        const Word n = remaining / g;
        // 0 <= left < q。x を q ずつ増やし、y を p ずつ減らす。
        const Word left = u * (n % q) % q;
        if (left >= x.count || p * left > n)
        {
            continue;
        }
        const Word right = (n - p * left) / q;
        const Word lo = right < y.count ? 0 : (right - y.count) / p + 1;
        const Word hi = std::min((x.count - 1 - left) / q, right / p);
        if (lo <= hi)
        {
            total += hi - lo + 1;
        }
    }
    return total;
}

inline Word positive(Term x, Term y, Term z, Word target)
{
    const Word a = x.coefficient, b = y.coefficient, c = z.coefficient;
    if (z.count <= 8 || target < c)
    {
        return few(x, y, z, target);
    }
    const Word g = std::gcd(a, b), common = std::gcd(g, c);
    if (target % common)
    {
        return 0;
    }
    const Word stride = g / common, step = c / common;
    // c*z == target (mod g) の最小の非負解。積は 32 ビット整数どうし。
    const Word first = stride == 1 ? 0 : inverse(step, stride) * ((target / common) % stride) % stride;
    if (first >= z.count || c * first > target)
    {
        return 0;
    }
    const Word last = (z.count - 1 - first) / stride;
    const Word d = (target - c * first) / g;
    const Word p = a / g, q = b / g, u = inverse(p, q), k = (u * p - 1) / q;
    const Word dx = p * x.count, dy = q * y.count;
    auto sum = [&](Word value)
    {
        return unbounded(p, q, u, k, value, step, last);
    };
    // 包除。dx+dy は 64 ビットを超え得るので逐次引く。
    Word answer = sum(d);
    if (d >= dy)
    {
        answer -= sum(d - dy);
    }
    if (d >= dx)
    {
        answer -= sum(d - dx);
        if (d - dx >= dy)
        {
            answer += sum(d - dx - dy);
        }
    }
    return answer;
}

} // namespace detail::bounded_linear

[[nodiscard]] inline std::uint64_t count_bounded_linear_solutions(BoundedLinearVariable x, BoundedLinearVariable y, BoundedLinearVariable z, std::uint64_t target)
{
    using detail::bounded_linear::Word;
    if (!x.count || !y.count || !z.count)
    {
        return 0;
    }
    Word factor = 1;
    // 係数 0 の変数は独立に選べる。3 個とも 0 の場合だけ積が 64 ビットを超え得る。
    if (!x.coefficient && !y.coefficient && !z.coefficient)
    {
        if (target)
        {
            return 0;
        }
        Word pairs = Word(x.count) * y.count;
        if (pairs > std::numeric_limits<Word>::max() / z.count)
        {
            throw std::overflow_error("count_bounded_linear_solutions");
        }
        return pairs * z.count;
    }
    for (auto *v : {&x, &y, &z})
    {
        if (!v->coefficient)
        {
            factor *= v->count;
            *v = {1, 1};
        }
    }
    // 正の係数の変数を 1 つ残せば、他の 2 変数から値が一意に決まる。
    // 照会ごとに 3 変数目の候補数を小さくする。
    if (x.count < z.count)
    {
        std::swap(x, z);
    }
    if (y.count < z.count)
    {
        std::swap(y, z);
    }
    return factor * detail::bounded_linear::positive(x, y, z, target);
}

[[nodiscard]] inline std::uint64_t count_bounded_linear_solutions(BoundedLinearVariable x, BoundedLinearVariable y, std::uint64_t target)
{
    return count_bounded_linear_solutions(x, y, {1, 1}, target);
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
    std::uint32_t n{}, a{}, b{}, c{};
    std::uint64_t target{};
    verify_in >> n >> a >> b >> c >> target;
    const auto offset = std::uint64_t(a) + b + c;
    verify_out << (target < offset ? 0 : sirkit::count_bounded_linear_solutions({a, n}, {b, n}, {c, n}, target - offset)) << '\n';
}
