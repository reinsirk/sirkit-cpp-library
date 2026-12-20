#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ecf03486198d1daf5a38544d6fe971b5dbaaa1e43184fb6965a390ab25f628e5
// Verify: https://atcoder.jp/contests/abc329/tasks/abc329_e
// Submission: https://atcoder.jp/contests/abc329/submissions/81561765

// Library: String/Pattern_Stamping.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（上書き操作の定義）: https://atcoder.jp/contests/abc329/tasks/abc329_e
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pattern_stamping.md
//
// API一覧
// pattern_stamping_order(target,stamp): 全位置が未記入の列を、stampによる連続区間の上書きでtargetにする。
// 可能なときは0始まりの開始位置を操作順に返す。作れなければnullopt。空targetには空の操作列を返す。
// 文字の一致はバイト単位で、予約文字はない。操作数は|target|以下。
// n=|target|、m=|stamp|。m>nなら即座に判定。それ以外もO(n+1)時間・領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PATTERN_STAMPING_DEFINED
#define SIRKIT_PATTERN_STAMPING_DEFINED

namespace detail
{
// 各窓の先頭から stamp と一致する長さ。Reverse なら両方を末尾から読む。
// stamp 自身の Z 配列を使うので、区切り用の文字も連結文字列も要らない。
template <bool Reverse>
inline std::vector<std::size_t> stamping_matches(std::string_view target, std::string_view stamp)
{
    const auto n = target.size(), m = stamp.size();
    std::vector<std::size_t> match(n - m + 1), z(m);
    const auto at = [](std::string_view s, std::size_t i)
    {
        return s[Reverse ? s.size() - 1 - i : i];
    };
    const auto fill = [&](std::string_view text, std::vector<std::size_t> &out, std::size_t start)
    {
        std::size_t left = 0, right = 0;
        for (std::size_t i = start; i < out.size(); ++i)
        {
            auto &k = out[i];
            if (i < right)
            {
                k = std::min(z[i - left], right - i);
            }
            while (k < m && k < text.size() - i && at(text, i + k) == at(stamp, k))
            {
                ++k;
            }
            if (i + k > right)
            {
                left = i;
                right = i + k;
            }
        }
    };
    fill(stamp, z, 1);
    fill(target, match, 0);
    return match;
}

template <bool Reverse>
inline void stamping_sweep(std::string_view target, std::string_view stamp,
                           std::vector<unsigned char> &used, std::vector<std::size_t> &order)
{
    const auto n = target.size(), m = stamp.size(), windows = used.size();
    std::vector<std::size_t> suffix;
    std::uint64_t key = 0, word = 0;
    // 最後の 1 語分は文字をそのまま詰めて比較する。ハッシュ衝突はない。
    constexpr std::size_t width = sizeof(std::uint64_t);
    constexpr int bits = std::numeric_limits<unsigned char>::digits;
    constexpr std::uint64_t radix = std::uint64_t{1} + std::numeric_limits<unsigned char>::max();
    const auto first = m - std::min(m, width);
    for (std::size_t j = first; j < m; ++j)
    {
        key = key * radix + static_cast<unsigned char>(stamp[Reverse ? m - j - 1 : j]);
    }
    for (std::size_t j = first; j + 1 < m; ++j)
    {
        word = word * radix + static_cast<unsigned char>(target[Reverse ? n - j - 1 : j]);
    }

    std::size_t budget = n;
    std::size_t right = 0;
    for (std::size_t j = 0; j < windows; ++j)
    {
        // j は走査方向の開始位置、i は元の開始位置。先に選んだ窓が
        // 右端 right まで重なる場合、残った末尾 length 文字だけを調べる。
        const auto i = Reverse ? windows - 1 - j : j;
        const auto length = j + m - std::max(j, right);
        word = word * radix + static_cast<unsigned char>(target[Reverse ? i : i + m - 1]);
        if (Reverse && used[i])
        {
            right = j + m;
            continue;
        }
        const auto shift = (width - std::min(width, length)) * bits;
        if (((word ^ key) & (std::numeric_limits<std::uint64_t>::max() >> shift)) != 0)
        {
            continue;
        }
        if (length > width)
        {
            // 先頭側の直接比較は片道で合計 n 文字まで。以降は逆向きの
            // Z 配列から、窓の末尾が何文字一致するかを定数時間で引く。
            const std::size_t extra = length - width;
            if (extra > budget)
            {
                if (suffix.empty())
                {
                    suffix = stamping_matches<!Reverse>(target, stamp);
                }
                budget = 0;
                if (suffix[windows - 1 - j] < length)
                {
                    continue;
                }
            }
            else
            {
                budget -= extra;
                const auto start = Reverse ? width : m - length;
                if (target.substr(i + start, extra) != stamp.substr(start, extra))
                {
                    continue;
                }
            }
        }
        used[i] = 1;
        order.push_back(i);
        right = j + m;
    }
}

inline std::size_t stamping_bridge(std::string_view stamp, std::string_view gap)
{
    if (gap.size() <= 8)
    {
        return stamp.find(gap);
    }
    const auto matches = stamping_matches<false>(stamp, gap);
    for (std::size_t i = 0; i < matches.size(); ++i)
    {
        if (matches[i] == gap.size())
        {
            return i;
        }
    }
    return std::string_view::npos;
}
} // namespace detail

[[nodiscard]] inline std::optional<std::vector<std::size_t>> pattern_stamping_order(
    std::string_view target, std::string_view stamp)
{
    const std::size_t n = target.size(), m = stamp.size();
    if (n == 0)
    {
        return std::vector<std::size_t>{};
    }
    if (m == 0 || m > n)
    {
        return std::nullopt;
    }

    // 両端はそれぞれ先頭・末尾の窓でしか書き込めない。
    if (target.front() != stamp.front() || target.back() != stamp.back())
    {
        return std::nullopt;
    }
    const std::size_t windows = n - m + 1;
    std::vector<unsigned char> used(windows);
    std::vector<std::size_t> order;
    order.reserve(windows);
    detail::stamping_sweep<false>(target, stamp, used, order);
    if (!used.back())
    {
        return std::nullopt;
    }
    if (order.size() == windows)
    {
        std::ranges::reverse(order);
        return order;
    }
    detail::stamping_sweep<true>(target, stamp, used, order);
    if (!used.front())
    {
        return std::nullopt;
    }

    // 消した窓に挟まれた隙間は、stamp の部分文字列なら一度で消せる。
    std::size_t right = m;
    for (std::size_t i = 1; i < windows; ++i)
    {
        if (!used[i])
        {
            continue;
        }
        if (i > right)
        {
            if (i - right >= m)
            {
                return std::nullopt;
            }
            const auto gap = target.substr(right, i - right);
            const auto offset = detail::stamping_bridge(stamp, gap);
            if (offset == std::string_view::npos)
            {
                return std::nullopt;
            }
            order.push_back(right - offset);
        }
        right = i + m;
    }
    std::ranges::reverse(order);
    return order;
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

int main()
{
    std::size_t n{}, m{};
    std::string target, stamp;
    verify_in >> n >> m >> target >> stamp;
    verify_out << (sirkit::pattern_stamping_order(target, stamp) ? "Yes" : "No") << '\n';
}
