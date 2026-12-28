#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 970f1eb21209af344574adfaca61f9cb67692e50e4505da262a9a6bd5a70ac11
// Verify: https://atcoder.jp/contests/abc426/tasks/abc426_g
// Submission: https://atcoder.jp/contests/abc426/submissions/81725381

// Library: Algorithm/Range_Knapsack.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（区間の分割と容量の配分）: https://atcoder.jp/contests/abc426/editorial/14152
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_knapsack.md
//
// API一覧
// RangeKnapsackItem{weight,value}: 重さはsize_t、価値はint64_t。重さ0や負の価値も可。
// RangeKnapsackQuery{left,right,capacity}: 0始まりの半開区間[left,right)と容量。全てsize_t。
// range_knapsack(items,queries): 区間内の各品物を高々1回選び、容量以下での最大価値を照会順に返す。
// 何も選ばない価値は0。最大価値がint64_tを超えればoverflow_error。
// 通常は不正な区間でout_of_range。SKIP_RUNTIME_CHECKSで省略。表の要素数が上限を超えればlength_error。
// 品数n、照会数q、最大容量K。時間O(1+(K+1)(n log(n+1)+q))、領域O(1+n+q+(K+1)min(n,q))。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_KNAPSACK_DEFINED
#define SIRKIT_RANGE_KNAPSACK_DEFINED

struct RangeKnapsackItem
{
    std::size_t weight;
    std::int64_t value;
};

struct RangeKnapsackQuery
{
    std::size_t left, right, capacity;
};

inline std::vector<std::int64_t> range_knapsack(std::span<const RangeKnapsackItem> items, std::span<const RangeKnapsackQuery> queries)
{
    if (queries.empty())
    {
        return {};
    }
    const auto n = items.size(), none = queries.size();
    // 累積和の桁上がりを別に持ち、区間外の和が上限を超えても差を正確に判定する。
    struct Sum
    {
        std::uintmax_t low;
        std::size_t high;

        void add(std::uintmax_t value)
        {
            low += value;
            high += low < value;
        }

        bool fits(Sum before, std::uintmax_t limit) const
        {
            return high - before.high == (low < before.low) && low - before.low <= limit;
        }
    };
    struct Totals
    {
        Sum weight, value, free_value;
    };
    std::unique_ptr<Totals[]> prefix;
    Totals sum{};
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::size_t kSmallCapacity = 7;
    std::vector<std::int64_t> result(queries.size());
    std::vector<std::size_t> heads(n, none);
    auto next = std::make_unique_for_overwrite<std::size_t[]>(queries.size());
    bool pending = false;
    for (std::size_t id = 0; id < queries.size(); ++id)
    {
        const auto [left, right, capacity] = queries[id];
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > n)
        {
            throw std::out_of_range("range_knapsack: invalid interval");
        }
#endif
        if (left == right)
        {
            continue;
        }
        if (right - left == 1)
        {
            const auto [weight, value] = items[left];
            result[id] = weight <= capacity ? std::max<std::int64_t>(0, value) : 0;
            continue;
        }
        // ごく小さな正の容量だけなら、累積和の準備を省いて直接表を作る。
        if (!prefix && (capacity == 0 || capacity >= kSmallCapacity))
        {
            prefix = std::make_unique_for_overwrite<Totals[]>(n + 1);
            prefix[0] = sum;
            for (std::size_t i = 0; i < n; ++i)
            {
                const auto [weight, value] = items[i];
                if (value > 0)
                {
                    sum.weight.add(weight);
                    sum.value.add(value);
                    if (weight == 0)
                    {
                        sum.free_value.add(value);
                    }
                }
                prefix[i + 1] = sum;
            }
        }
        // 容量0なら重さ0だけ、正の価値の品物すべてが入るならそれらをすべて選ぶ。
        if (capacity == 0 || (prefix && prefix[right].weight.fits(prefix[left].weight, capacity)))
        {
            const auto &a = prefix[left], &b = prefix[right];
            const auto from = capacity == 0 ? a.free_value : a.value;
            const auto to = capacity == 0 ? b.free_value : b.value;
            if (!to.fits(from, kMax))
            {
                throw std::overflow_error("range_knapsack: value exceeds int64_t");
            }
            result[id] = static_cast<std::int64_t>(to.low - from.low);
            continue;
        }
        // 両端の最上位の異なるビットが0から1に変わる位置で分ける。
        const auto half = std::bit_floor(left ^ (right - 1));
        const auto mid = (right - 1) & ~(half - 1);
        next[id] = std::exchange(heads[mid], id);
        pending = true;
    }
    if (!pending)
    {
        return result;
    }

    // 他の照会に合わせて広げた容量だけで上限を超えても、実際の答えには影響させない。
    constexpr std::uint64_t kOverflow = std::uint64_t{1} << 63;
    constexpr auto kMaxCells = std::numeric_limits<std::ptrdiff_t>::max() / sizeof(std::uint64_t);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    // 正の価値の総和が収まれば、途中の各欄と左右の和も符号付き64ビットに収まる。
    const bool safe = prefix && sum.value.fits({}, kMax);
    const bool vectorized = safe && __builtin_cpu_supports("avx2");
    const auto update = [](std::uint64_t *dp, std::size_t width, std::size_t weight, std::uint64_t value) __attribute__((target("avx2")))
    {
        for (auto j = width; j > weight;)
        {
            --j;
            const auto take = static_cast<std::int64_t>(dp[j - weight] + value);
            dp[j] = std::max(static_cast<std::int64_t>(dp[j]), take);
        }
    };
    const auto join = [](const std::uint64_t *a, const std::uint64_t *b, std::size_t capacity) __attribute__((target("avx2")))
    {
        std::int64_t best = 0;
        for (std::size_t j = 0; j <= capacity; ++j)
        {
            best = std::max(best, static_cast<std::int64_t>(a[j] + b[capacity - j]));
        }
        return best;
    };
#endif
    prefix.reset();
    std::unique_ptr<std::uint64_t[]> table;
    std::size_t allocated = 0;
    std::vector<std::size_t> slot(n), ending(n, none);
    // 広い区間から順に処理し、大きな表を確保して後の狭い区間にも使う。
    for (auto half = std::bit_floor(n); half != 0; half >>= 1)
    {
        for (auto mid = half; mid < n; mid += 2 * half)
        {
            if (heads[mid] == none)
            {
                continue;
            }
            std::size_t first = mid, last = mid, limit = 0, rows = 1;
            for (auto id = heads[mid]; id != none;)
            {
                const auto [left, right, capacity] = queries[id];
                first = std::min(first, left);
                last = std::max(last, right);
                limit = std::max(limit, capacity);
                if (slot[left] == 0)
                {
                    slot[left] = rows++;
                }
                // 右半分の走査中に、右端に到達した照会だけを取り出す。
                const auto following = next[id];
                next[id] = std::exchange(ending[right - 1], id);
                id = following;
            }

            std::size_t bound = 0;
            for (auto i = first; i < last && bound < limit; ++i)
            {
                const auto [weight, value] = items[i];
                if (weight <= limit && value > 0)
                {
                    bound += std::min(weight, limit - bound);
                }
            }
            if (bound >= kMaxCells / rows)
            {
                throw std::length_error("range_knapsack: table too large");
            }
            const auto width = bound + 1;
            if (allocated < rows * width)
            {
                // 前の分割点で使った表は引き継がない。拡張時に新旧の表を同時に持たずに済む。
                table.reset();
                allocated = rows * width;
                table = std::make_unique_for_overwrite<std::uint64_t[]>(allocated);
            }
            auto *dp = table.get();
            const auto extend = [&](RangeKnapsackItem item)
            {
                if (item.value <= 0)
                {
                    return;
                }
                const auto value = static_cast<std::uint64_t>(item.value);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
                if (vectorized && width >= 32)
                {
                    update(dp, width, item.weight, value);
                    return;
                }
#endif
                for (auto j = width; j > item.weight;)
                {
                    --j;
                    dp[j] = std::max(dp[j], std::min(kOverflow, dp[j - item.weight] + value));
                }
            };

            // 0行目を更新し、実際に照会される左端の行だけを保存する。
            std::fill_n(dp, width, 0);
            for (auto i = mid; i > first;)
            {
                extend(items[--i]);
                if (slot[i] != 0)
                {
                    std::copy_n(dp, width, dp + slot[i] * width);
                }
            }
            std::fill_n(dp, width, 0);
            for (auto i = mid; i < last; ++i)
            {
                extend(items[i]);
                for (auto id = ending[i]; id != none; id = next[id])
                {
                    const auto &query = queries[id];
                    const auto capacity = std::min(bound, query.capacity);
                    const auto *left = dp + slot[query.left] * width;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
                    if (vectorized && capacity >= kSmallCapacity)
                    {
                        result[id] = join(left, dp, capacity);
                        continue;
                    }
#endif
                    // 左側が上限未満なら、右側が上限に達しても和はuint64_tに収まる。
                    if (left[capacity] == kOverflow)
                    {
                        throw std::overflow_error("range_knapsack: value exceeds int64_t");
                    }
                    std::uint64_t best = 0;
                    for (std::size_t j = 0; j <= capacity; ++j)
                    {
                        best = std::max(best, left[j] + dp[capacity - j]);
                    }
                    if (best >= kOverflow)
                    {
                        throw std::overflow_error("range_knapsack: value exceeds int64_t");
                    }
                    result[id] = static_cast<std::int64_t>(best);
                }
                ending[i] = none;
            }
            std::fill_n(slot.data() + first, mid - first, 0);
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
    std::vector<sirkit::RangeKnapsackItem> items(n);
    for (auto &[weight, value] : items)
    {
        verify_in >> weight >> value;
    }
    std::size_t q{};
    verify_in >> q;
    std::vector<sirkit::RangeKnapsackQuery> queries(q);
    for (auto &[left, right, capacity] : queries)
    {
        verify_in >> left >> right >> capacity;
        --left;
    }
    for (const auto value : sirkit::range_knapsack(items, queries))
    {
        verify_out << value << '\n';
    }
}
