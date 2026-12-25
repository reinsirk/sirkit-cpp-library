#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: deb2d1a7048185374d80620f66ba7ecb96714959df9f88e6b2f5041b62110b05
// Verify: https://yukicoder.me/problems/no/275
// Submission: https://yukicoder.me/submissions/1207891

// Library: Algorithm/Radix_Select.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/radix_select.md
//
// API一覧
// radix_select(values,rank): 昇順で0始まりのrank番目の値をoptionalで返す。重複を含み、範囲外はnullopt。
// valuesはbool以外の64ビット以下の整数を連続して格納する配列。入力は変更しない。
// 固定幅の整数で最悪O(n+1)時間、O(n+1)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIX_SELECT_DEFINED
#define SIRKIT_RADIX_SELECT_DEFINED
namespace detail {
// Try the rank of the merge of two monotone streams. The streams can be
// adjacent halves or parity classes. Sample checks only reject predictions.
template <class T>
std::optional<T> radix_merge_candidate(std::span<const T> a, std::size_t rank, std::size_t step)
{
    const auto n = a.size(), m = n / 2 + n % 2;
    const auto offset = step == 1 ? m : 1;
    const bool reverse_x = a[0] > a[step * (m - 1)];
    const bool reverse_y = a[offset] > a[offset + step * (n - m - 1)];
    auto x = [&](std::size_t i) { return a[step * (reverse_x ? m - 1 - i : i)]; };
    auto y = [&](std::size_t i) { return a[offset + step * (reverse_y ? n - m - 1 - i : i)]; };
    for (std::size_t i = 0; i < 4; ++i)
    {
        const auto dx = (m - 1) / 4, dy = (n - m - 1) / 4;
        if (x(i * dx) > x((i + 1) * dx) || y(i * dy) > y((i + 1) * dy))
            return std::nullopt;
    }
    // Partition the first rank items between the two streams. Bounds hold
    // even for unsorted data. The caller verifies the candidate in one scan.
    std::size_t lo = rank > n - m ? rank - (n - m) : 0;
    std::size_t hi = std::min(m, rank);
    while (lo < hi)
    {
        const auto mid = lo + (hi - lo) / 2;
        if (x(mid) < y(rank - mid - 1)) lo = mid + 1;
        else hi = mid;
    }
    if (lo == m) return y(rank - lo);
    if (rank - lo == n - m) return x(lo);
    return std::min(x(lo), y(rank - lo));
}

// Keep two candidates per lane, including equal keys. Independent lanes
// allow vectorization without a target-specific instruction set.
template <bool Largest, class T>
T radix_second(std::span<const T> values)
{
    constexpr auto sentinel = Largest ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max();
    const auto better = [](T a, T b) { return Largest ? std::max(a, b) : std::min(a, b); };
    const auto worse = [](T a, T b) { return Largest ? std::min(a, b) : std::max(a, b); };
    constexpr std::size_t lanes = 16;
    std::array<T, lanes> first, second;
    first.fill(sentinel);
    second.fill(sentinel);
    std::size_t i = 0;
    for (; i + lanes <= values.size(); i += lanes)
        for (std::size_t j = 0; j < lanes; ++j)
        {
            const T x = values[i + j];
            second[j] = better(second[j], worse(x, first[j]));
            first[j] = better(x, first[j]);
        }
    T a = sentinel, b = sentinel;
    auto take = [&](T x) {
        b = better(b, worse(a, x));
        a = better(a, x);
    };
    for (T x : first) take(x);
    for (T x : second) b = better(b, x);
    for (; i < values.size(); ++i) take(values[i]);
    return b;
}

template <class T>
std::optional<T> radix_verified_candidate(std::span<const T> values, std::size_t rank)
{
    const auto n = values.size();
    if (rank == 0)
    {
        T low = values.front();
        for (T x : values) low = std::min(low, x);
        return low;
    }
    if (rank == n - 1)
    {
        T high = values.front();
        for (T x : values) high = std::max(high, x);
        return high;
    }
    const T a = values.front(), b = values[n / 2], c = values.back();
    if (a == b && b == c && std::ranges::all_of(values, [=](T x) { return x == a; }))
        return a;
    if (rank == 1) return radix_second<false>(values);
    if (rank == n - 2) return radix_second<true>(values);
    T pivot = values[a > c ? n - 1 - rank : rank];
    if (!(pivot == b && b == values[n / 4]))
    {
        auto guess = radix_merge_candidate(values, rank, 1);
        if (!guess) guess = radix_merge_candidate(values, rank, 2);
        if (!guess) return std::nullopt;
        pivot = *guess;
    }
    std::size_t below = 0, above = 0;
    for (T x : values)
    {
        below += x < pivot;
        above += x > pivot;
    }
    if (below <= rank && above < n - rank) return pivot;
    return std::nullopt;
}

template <class T>
T radix_select_value(std::span<const T> values, std::size_t rank)
{
    using U = std::make_unsigned_t<T>;
    constexpr std::size_t cutoff = 64;
    if (values.size() > cutoff)
    {
        if (auto result = radix_verified_candidate(values, rank)) return *result;
    }
    std::unique_ptr<T[]> buffer;
    while (values.size() > cutoff)
    {
        T low = values.front(), high = low;
        for (T x : values)
        {
            low = std::min(low, x);
            high = std::max(high, x);
        }
        if (low == high || rank == 0) return low;
        if (rank == values.size() - 1) return high;

        // Unsigned differences preserve order even across the signed endpoints.
        const U width = U(U(high) - U(low));
        if (width == 1)
        {
            const auto smaller = std::size_t(std::count(values.begin(), values.end(), low));
            return rank < smaller ? low : high;
        }
        const int shift = std::max(0, int(std::bit_width(width)) - 8);
        auto digit = [=](T x) { return unsigned(U(U(x) - U(low)) >> shift); };
        std::array<std::size_t, 256> counts{};
        // Independent counters avoid a single dependency chain on repeated digits.
        std::array<std::size_t, 256> odd{}, even2{}, odd2{};
        std::size_t i = 0;
        for (; i + 3 < values.size(); i += 4)
        {
            ++counts[digit(values[i])];
            ++odd[digit(values[i + 1])];
            ++even2[digit(values[i + 2])];
            ++odd2[digit(values[i + 3])];
        }
        for (; i < values.size(); ++i) ++counts[digit(values[i])];
        for (unsigned j = 0; j < 256; ++j) counts[j] += odd[j] + even2[j] + odd2[j];
        unsigned bucket = 0;
        while (rank >= counts[bucket])
        {
            rank -= counts[bucket];
            ++bucket;
        }
        if (shift == 0) return T(U(U(low) + U(bucket)));

        // Keep only the selected bucket. Later passes compact it in place.
        // One extra slot permits a tentative write after the final match.
        if (!buffer) buffer = std::make_unique_for_overwrite<T[]>(counts[bucket] + 1);
        std::size_t used = 0;
        if (counts[bucket] > values.size() / 32)
        {
            for (T x : values)
            {
                buffer[used] = x;
                used += digit(x) == bucket;
            }
        }
        else
        {
            for (T x : values)
            {
                if (digit(x) == bucket) buffer[used++] = x;
            }
        }
        values = {buffer.get(), used};
    }
    std::array<T, cutoff> tail{};
    std::copy(values.begin(), values.end(), tail.begin());
    std::nth_element(tail.begin(), tail.begin() + rank, tail.begin() + values.size());
    return tail[rank];
}
} // namespace detail

template <class R>
    requires std::ranges::contiguous_range<const R> && std::ranges::sized_range<const R> &&
             std::integral<std::ranges::range_value_t<const R>> &&
             (!std::same_as<std::ranges::range_value_t<const R>, bool>) &&
             (std::numeric_limits<std::make_unsigned_t<std::ranges::range_value_t<const R>>>::digits <= 64)
[[nodiscard]] auto radix_select(const R &values, std::size_t rank)
    -> std::optional<std::ranges::range_value_t<const R>>
{
    using T = std::ranges::range_value_t<const R>;
    if (rank >= std::ranges::size(values)) return std::nullopt;
    return detail::radix_select_value<T>(std::span<const T>(values), rank);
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
#include <vector>

int main()
{
    std::size_t n;
    verify_in >> n;
    std::vector<std::int32_t> a(n);
    for (auto &x : a) verify_in >> x;
    const auto upper = *sirkit::radix_select(a, n / 2);
    const auto lower = n % 2 ? upper : *sirkit::radix_select(a, n / 2 - 1);
    verify_out.fixed(1) << (std::int64_t(lower) + upper) / 2.0 << '\n';
}
