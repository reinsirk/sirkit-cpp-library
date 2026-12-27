#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 1f83bcbfb2b6b37656ee265780cc39d3f7cbf6822699f740950522de83fc11ec
// Verify: https://atcoder.jp/contests/abc291/tasks/abc291_g
// Submission: https://atcoder.jp/contests/abc291/submissions/81714379

// Library: Math/Complex_DFT.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Cooley–Tukey法）: https://doi.org/10.2307/2003354
// 参考（Bluestein法）: https://doi.org/10.1109/TAU.1970.1162132
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/complex_dft.md
//
// API一覧
// ComplexDFT(n=0): 長さnの複素離散フーリエ変換を準備する。空列も素数長の列も扱える。
// size(), empty(): 長さと空判定を返す。各O(1)時間。
// forward(a): a[k]を元のa[j]とexp(-2πi jk/n)の積の総和で上書きする。j=0,...,n-1。
// inverse(a): 指数の符号を反転して変換し、各値をnで割る。aは長さnのstd::complex<double>の列。
// 構築・各変換はO(1+n log(n+1))時間。素因数が2,3,5に限られる長さなら構築はO(n+1)時間。
// 構築時にO(n+1)領域を確保し、変換時に再利用する。
// nと内部FFT長が配列の上限以下であること。丸め誤差がある。中間結果も有限な範囲で使う。
// コピーは独立し、移動元は空になる。コピー構築はO(n+1)時間・領域、移動構築はO(1)時間・追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COMPLEX_DFT_DEFINED
#define SIRKIT_COMPLEX_DFT_DEFINED

class ComplexDFT
{
    using Value = std::complex<double>;
    std::size_t n_ = 0;
    std::vector<Value> roots_, chirp_, kernel_, work_;

    static Value multiply(Value a, Value b)
    {
        return {a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real()};
    }

    static void radix_two(std::span<Value> a)
    {
        const auto half = a.size() / 2;
        for (std::size_t j = 0; j < half; ++j)
        {
            const auto x = a[j], y = a[j + half];
            a[j] = x + y;
            a[j + half] = x - y;
        }
    }

    // 順変換の出力と逆変換の入力はビット反転順。畳み込みの途中で並べ替える必要はない。
    template <bool Inverse>
    void fft(std::span<Value> a) const
    {
        const auto n = a.size();
        const bool odd = (std::countr_zero(n) & 1) != 0;
        if constexpr (!Inverse)
        {
            if (odd)
            {
                radix_two(a);
            }
        }
        for (auto width = Inverse ? std::size_t{4} : n >> static_cast<int>(odd);
             Inverse ? width <= n : width >= 4;
             width = Inverse ? width * 4 : width / 4)
        {
            const auto step = width / 4;
            for (std::size_t base = 0, block = 0; base < n; base += width, ++block)
            {
                auto w = roots_[2 * block], w2 = roots_[block];
                if constexpr (Inverse)
                {
                    w = std::conj(w);
                    w2 = std::conj(w2);
                }
                const auto w3 = multiply(w, w2);
                for (auto j = base; j < base + step; ++j)
                {
                    if constexpr (Inverse)
                    {
                        const auto u = a[j] + a[j + step];
                        const auto v = a[j] - a[j + step];
                        const auto p = a[j + 2 * step] + a[j + 3 * step];
                        const auto q = a[j + 2 * step] - a[j + 3 * step];
                        const Value rot(-q.imag(), q.real());
                        a[j] = u + p;
                        a[j + step] = multiply(v + rot, w);
                        a[j + 2 * step] = multiply(u - p, w2);
                        a[j + 3 * step] = multiply(v - rot, w3);
                    }
                    else
                    {
                        const auto x = a[j];
                        const auto y = multiply(a[j + step], w);
                        const auto z = multiply(a[j + 2 * step], w2);
                        const auto t = multiply(a[j + 3 * step], w3);
                        const auto diff = y - t;
                        const Value rot(diff.imag(), -diff.real());
                        a[j] = (x + z) + (y + t);
                        a[j + step] = (x + z) - (y + t);
                        a[j + 2 * step] = (x - z) + rot;
                        a[j + 3 * step] = (x - z) - rot;
                    }
                }
            }
        }
        if constexpr (Inverse)
        {
            if (odd)
            {
                radix_two(a);
            }
        }
    }

    // 混合基数の各段で、周波数 k に上位の桁を加えて k+t*p (0<=t<R) に書き出す。
    // q は残りの入力数。各段の入出力を入れ替えると最後は自然順になる。
    template <std::size_t R>
    void mixed_stages(std::span<Value> &a, std::span<Value> &b, std::size_t &p) const
    {
        const auto step = n_ / R;
        const auto rotate = [](Value x)
        {
            return Value(x.imag(), -x.real());
        };
        for (; (n_ / p) % R == 0; p *= R)
        {
            const auto q = step / p;
            for (std::size_t k = 0; k < p; ++k)
            {
                const auto w = roots_[k * q];
                const auto w2 = multiply(w, w), w3 = multiply(w2, w), w4 = multiply(w2, w2);
                for (std::size_t j = 0; j < q; ++j)
                {
                    const auto in = R * k * q + j, out = k * q + j;
                    const auto x = a[in], y = multiply(a[in + q], w);
                    if constexpr (R == 2)
                    {
                        b[out] = x + y;
                        b[out + step] = x - y;
                    }
                    else if constexpr (R == 3)
                    {
                        const auto z = multiply(a[in + 2 * q], w2);
                        const auto sum = y + z, m = x - sum * 0.5;
                        const auto t = rotate(y - z) * (std::numbers::sqrt3 * 0.5);
                        b[out] = x + sum;
                        b[out + step] = m + t;
                        b[out + 2 * step] = m - t;
                    }
                    else if constexpr (R == 4)
                    {
                        const auto z = multiply(a[in + 2 * q], w2), u = multiply(a[in + 3 * q], w3);
                        const auto v = rotate(y - u);
                        b[out] = (x + z) + (y + u);
                        b[out + step] = (x - z) + v;
                        b[out + 2 * step] = (x + z) - (y + u);
                        b[out + 3 * step] = (x - z) - v;
                    }
                    else
                    {
                        // 5 点では根の共役関係を使い、添字 1 と 4、2 と 3 の和と差でまとめる。
                        const auto c = roots_[step], d = roots_[2 * step];
                        const auto z = multiply(a[in + 2 * q], w2), u = multiply(a[in + 3 * q], w3);
                        const auto v = multiply(a[in + 4 * q], w4);
                        const auto f = y + v, g = z + u, h = y - v, diff = z - u;
                        const auto m1 = x + f * c.real() + g * d.real(), m2 = x + f * d.real() + g * c.real();
                        const auto t1 = rotate(h * c.imag() + diff * d.imag()), t2 = rotate(h * d.imag() - diff * c.imag());
                        b[out] = x + f + g;
                        b[out + step] = m1 - t1;
                        b[out + 2 * step] = m2 - t2;
                        b[out + 3 * step] = m2 + t2;
                        b[out + 4 * step] = m1 + t1;
                    }
                }
            }
            std::swap(a, b);
        }
    }

    void mixed_transform(std::span<Value> a, bool inverse)
    {
        if (inverse)
        {
            for (auto &x : a)
            {
                x = std::conj(x);
            }
        }
        std::span<Value> in = a, out = work_;
        std::size_t p = 1;
        mixed_stages<5>(in, out, p);
        mixed_stages<3>(in, out, p);
        mixed_stages<4>(in, out, p);
        mixed_stages<2>(in, out, p);
        if (inverse)
        {
            const double scale = 1.0 / static_cast<double>(n_);
            for (std::size_t j = 0; j < n_; ++j)
            {
                a[j] = std::conj(in[j]) * scale;
            }
        }
        else if (in.data() != a.data())
        {
            std::copy(in.begin(), in.end(), a.begin());
        }
    }

    bool prepare_mixed()
    {
        auto rest = n_ >> std::countr_zero(n_);
        while (rest % 3 == 0)
        {
            rest /= 3;
        }
        while (rest % 5 == 0)
        {
            rest /= 5;
        }
        if (rest != 1)
        {
            return false;
        }
        // 混合基数では根を角度順に保持する。
        roots_.resize((n_ + 1) / 2);
        work_.resize(n_);
        roots_[0] = 1;
        for (std::size_t half = 1; half < roots_.size(); half *= 2)
        {
            const auto w = std::polar(1.0, -2 * std::numbers::pi * static_cast<double>(half) / static_cast<double>(n_));
            const auto count = std::min(half, roots_.size() - half);
            for (std::size_t j = 0; j < count; ++j)
            {
                roots_[half + j] = multiply(roots_[j], w);
            }
        }
        return true;
    }

    static void permute(std::span<Value> a)
    {
        for (std::size_t i = 1, j = 0; i < a.size(); ++i)
        {
            j ^= a.size() - (a.size() >> (std::countr_zero(i) + 1));
            if (i < j)
            {
                std::swap(a[i], a[j]);
            }
        }
    }

    template <bool Inverse>
    void transform(std::span<Value> a)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (a.size() != n_)
        {
            throw std::invalid_argument("ComplexDFT: length mismatch");
        }
#endif
        if (n_ <= 1)
        {
            return;
        }
        if (work_.empty())
        {
            if constexpr (Inverse)
            {
                permute(a);
                fft<true>(a);
                const double scale = 1.0 / static_cast<double>(n_);
                for (auto &x : a)
                {
                    x *= scale;
                }
            }
            else
            {
                fft<false>(a);
                permute(a);
            }
            return;
        }
        if (chirp_.empty())
        {
            mixed_transform(a, Inverse);
            return;
        }
        for (std::size_t j = 0; j < n_; ++j)
        {
            work_[j] = multiply(Inverse ? std::conj(a[j]) : a[j], chirp_[j]);
        }
        std::fill(work_.begin() + static_cast<std::ptrdiff_t>(n_), work_.end(), Value{});
        fft<false>(work_);
        for (std::size_t j = 0; j < work_.size(); ++j)
        {
            work_[j] = multiply(work_[j], kernel_[j]);
        }
        fft<true>(work_);
        const double scale = 1.0 / static_cast<double>(n_);
        for (std::size_t j = 0; j < n_; ++j)
        {
            const auto x = multiply(work_[j], chirp_[j]);
            a[j] = Inverse ? std::conj(x) * scale : x;
        }
    }

    void swap(ComplexDFT &other) noexcept
    {
        std::swap(n_, other.n_);
        roots_.swap(other.roots_);
        chirp_.swap(other.chirp_);
        kernel_.swap(other.kernel_);
        work_.swap(other.work_);
    }

public:
    explicit ComplexDFT(std::size_t n = 0) : n_(n)
    {
        if (n <= 1)
        {
            return;
        }
        if (n > roots_.max_size())
        {
            throw std::length_error("ComplexDFT: length");
        }
        if (!std::has_single_bit(n) && prepare_mixed())
        {
            return;
        }
        // ±(n-1) の係数は等しく、同じ添字に置けるので 2n-2 点あれば足りる。
        const auto m = std::has_single_bit(n) ? n : std::bit_ceil(2 * n - 2);
        if (m > roots_.max_size())
        {
            throw std::length_error("ComplexDFT: convolution length");
        }
        roots_.resize(m / 2);
        // 根をビット反転順に並べる。同じブロック内では回転因子が共通になる。
        roots_[0] = 1;
        for (std::size_t half = 1; half < roots_.size(); half *= 2)
        {
            const double angle = -std::numbers::pi / static_cast<double>(2 * half);
            const Value factor = half == 1 ? Value(0, -1) : Value(std::cos(angle), std::sin(angle));
            for (std::size_t j = 0; j < half; ++j)
            {
                roots_[half + j] = multiply(roots_[j], factor);
            }
        }
        if (m == n)
        {
            return;
        }
        chirp_.resize(n);
        const double unit = -std::numbers::pi / static_cast<double>(n);
        // j^2 を 2n で割った余りだけを逐次更新し、大きな角度での精度低下を避ける。
        for (std::size_t j = 0, square = 0; j <= n / 2; ++j)
        {
            const double angle = unit * static_cast<double>(square);
            chirp_[j] = {std::cos(angle), std::sin(angle)};
            square += 2 * j + 1;
            if (square >= 2 * n)
            {
                square -= 2 * n;
            }
        }
        for (auto j = n / 2 + 1; j < n; ++j)
        {
            chirp_[j] = (n & 1) ? -chirp_[n - j] : chirp_[n - j];
        }

        work_.resize(m);
        kernel_.resize(m);
        const double scale = 1.0 / static_cast<double>(m);
        kernel_[0] = scale;
        for (std::size_t j = 1; j < n; ++j)
        {
            kernel_[j] = kernel_[m - j] = std::conj(chirp_[j]) * scale;
        }
        fft<false>(kernel_);
    }

    ComplexDFT(const ComplexDFT &) = default;

    ComplexDFT(ComplexDFT &&other) noexcept
    {
        swap(other);
    }

    ComplexDFT &operator=(ComplexDFT other) noexcept
    {
        swap(other);
        return *this;
    }

    std::size_t size() const noexcept
    {
        return n_;
    }

    bool empty() const noexcept
    {
        return n_ == 0;
    }

    void forward(std::span<Value> data)
    {
        transform<false>(data);
    }

    void inverse(std::span<Value> data)
    {
        transform<true>(data);
    }
};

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

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<int> a(n), b(n);
    for (auto &x : a)
    {
        verify_in >> x;
    }
    for (auto &x : b)
    {
        verify_in >> x;
    }

    sirkit::ComplexDFT plan(n);
    std::vector<std::complex<double>> data(n), total(n);
    for (int mask = 1; mask <= 16; mask *= 2)
    {
        // OR が 0 になるのは両方のビットが 0 のとき。b を逆順に並べて巡回畳み込みを使う。
        for (std::size_t j = 0; j < n; ++j)
        {
            data[j] = {(a[j] & mask) ? 0.0 : 1.0, (b[n - 1 - j] & mask) ? 0.0 : 1.0};
        }
        plan.forward(data);
        // 自分自身との畳み込みの虚部には実部と虚部の積が 2 回ずつ現れる。
        for (std::size_t k = 0; k < n; ++k)
        {
            total[k] += static_cast<double>(mask) * data[k] * data[k];
        }
    }
    plan.inverse(total);
    int answer = 0;
    for (const auto x : total)
    {
        answer = std::max(answer, 31 * static_cast<int>(n) - static_cast<int>(std::round(x.imag() / 2)));
    }
    verify_out << answer << '\n';
}
