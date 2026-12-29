#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 804434d90d3cf807c8301f7322b4b54906b25693a7ba5974db887850e239f3f1
// Verify: https://atcoder.jp/contests/abc410/tasks/abc410_f
// Submission: https://atcoder.jp/contests/abc410/submissions/81752633

// Library: Algorithm/Target_Sum_Subrectangles.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（帯の累積和）: https://atcoder.jp/contests/abc410/editorial/13301?lang=ja
// 参考（乗算シフトによるハッシュ）: https://arxiv.org/pdf/1504.06804#page=7
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/target_sum_subrectangles.md
//
// API一覧
// count_subrectangles_with_sum(height,width,target,value_at): 合計がtargetの空でない長方形の個数(uint64_t)。
// value_at(row,col)は0始まりの同じ座標に同じint64_tの値を返す。帯の各列の和と累積和もint64_tに収める。
// 高さと幅は非負。空なら0。短い辺をS、長い辺をLとして、value_atがO(1)なら期待O(1+S^2 L)時間、
// 最悪O(1+S^2 L log(L+1))時間、追加領域O(1+L)。SIRKIT_DISABLE_SIMDでAVX2による高速化を無効にする。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TARGET_SUM_SUBRECTANGLES_DEFINED
#define SIRKIT_TARGET_SUM_SUBRECTANGLES_DEFINED

namespace detail
{
inline std::int64_t AddSubrectanglePrefix(std::int64_t left, std::int64_t right)
{
#if !defined(SKIP_RUNTIME_CHECKS) && (defined(__GNUC__) || defined(__clang__))
    std::int64_t sum;
    if (__builtin_add_overflow(left, right, &sum))
    {
        throw std::overflow_error("count_subrectangles_with_sum: prefix overflow");
    }
#else
    const auto sum = static_cast<std::int64_t>(static_cast<std::uint64_t>(left) + static_cast<std::uint64_t>(right));
#ifndef SKIP_RUNTIME_CHECKS
    if (((left ^ sum) & (right ^ sum)) < 0)
    {
        throw std::overflow_error("count_subrectangles_with_sum: prefix overflow");
    }
#endif
#endif
    return sum;
}

inline std::uint64_t AddSubrectangleCount(std::uint64_t count, std::uint64_t matches)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (count > std::numeric_limits<std::uint64_t>::max() - matches)
    {
        throw std::overflow_error("count_subrectangles_with_sum: count overflow");
    }
#endif
    return count + matches;
}

struct SubrectangleBand
{
    std::span<std::int64_t> data;
    std::int64_t prefix = 0, low = 0, high = 0;

    void Append(std::size_t i, std::int64_t x)
    {
        prefix = AddSubrectanglePrefix(prefix, x);
        data[i + 1] = prefix;
        low = std::min(low, prefix);
        high = std::max(high, prefix);
    }
};

class SubrectanglePrefixCounts
{
    using Prefixes = std::span<const std::int64_t>;
    std::size_t slots_ = 0;
    std::unique_ptr<std::uint32_t[]> storage_;

    // 配列とハッシュ表で領域を共有する。各帯で初期化するのは先頭 size 個。
    std::uint32_t *Table(std::size_t size, std::size_t extra, std::uint32_t value)
    {
        const auto needed = size + extra;
        if (slots_ < needed)
        {
            storage_ = std::make_unique_for_overwrite<std::uint32_t[]>(needed);
            slots_ = needed;
        }
        std::fill_n(storage_.get(), size, value);
        return storage_.get();
    }

    static bool Wanted(std::int64_t x, std::int64_t target, std::int64_t &key)
    {
        // x と target の符号が異なり、差の符号が x から変われば範囲外。
        key = static_cast<std::int64_t>(static_cast<std::uint64_t>(x) - static_cast<std::uint64_t>(target));
        return ((x ^ target) & (x ^ key)) >= 0;
    }

    static std::uint64_t Ordered(Prefixes prefixes, std::int64_t target)
    {
        // 衝突が集中したら、(累積和, 位置) の順に並べて左端の候補を数え直す。
        using Entry = std::pair<std::int64_t, std::uint32_t>;
        std::vector<Entry> order;
        order.reserve(prefixes.size());
        for (std::uint32_t i = 0; i < prefixes.size(); ++i)
        {
            order.emplace_back(prefixes[i], i);
        }
        std::sort(order.begin(), order.end());
        std::uint64_t result = 0;
        // (x-target, i) も同じ順で増える。二つの境界は先に進めるだけでよい。
        auto first = order.begin(), last = first;
        for (const auto &[x, i] : order)
        {
            std::int64_t key;
            if (!Wanted(x, target, key))
            {
                continue;
            }
            while (first != order.end() && first->first < key)
            {
                ++first;
            }
            last = std::max(last, first);
            while (last != order.end() && *last < Entry{key, i})
            {
                ++last;
            }
            result += static_cast<std::uint64_t>(last - first);
        }
        return result;
    }

    // 乗算シフトの乗数をプロセスごとに一度だけ選ぶ。同じキーかどうかは元の値で判定する。
    static std::uint64_t Multiplier()
    {
        static const auto seed = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        static const std::uint64_t odd = std::mt19937_64(seed)() | 1;
        return odd;
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    // 狭義単調な部分には等しい値の組がない。直後と比べるため最後の1個を残す。
    __attribute__((target("avx2"))) static std::size_t StrictPrefix(Prefixes p, bool increasing)
    {
        std::size_t i = 0;
        for (; i + 5 <= p.size(); i += 4)
        {
            const auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p.data() + i));
            const auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p.data() + i + 1));
            const auto cmp = increasing ? _mm256_cmpgt_epi64(b, a) : _mm256_cmpgt_epi64(a, b);
            if (_mm256_movemask_epi8(cmp) != -1)
            {
                break;
            }
        }
        return i;
    }
#endif

    static std::optional<std::uint64_t> Sorted(Prefixes prefixes, std::int64_t target, bool increasing)
    {
        std::uint64_t result = 0;
        // 和が 0 なら等しい累積和の組だけを数える。符号が逆なら、単調な帯には解がない。
        if (target == 0 || increasing != (target > 0))
        {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
            const bool supported = __builtin_cpu_supports("avx2");
            const bool use_avx2 = prefixes.size() > 64 && supported;
            if (use_avx2)
            {
                prefixes = prefixes.subspan(StrictPrefix(prefixes, increasing));
            }
#endif
            std::uint64_t run = 0;
            std::int64_t last = prefixes.front();
            for (auto x : prefixes.subspan(1))
            {
                if (increasing ? x < last : x > last)
                {
                    return std::nullopt;
                }
                run = last == x ? run + 1 : 0;
                result += run;
                last = x;
            }
            return target == 0 ? result : 0;
        }
        // 減少方向なら符号を反転する。INT64_MIN の絶対値も表せるよう符号なしで比較する。
        const auto norm = [&](std::int64_t x)
        {
            return increasing ? static_cast<std::uint64_t>(x) : -static_cast<std::uint64_t>(x);
        };
        std::size_t from = 0, to = 0;
        const auto d = norm(target);
        std::uint64_t prev = 0;
        for (auto x : prefixes.subspan(1))
        {
            const auto v = norm(x);
            if (v < prev)
            {
                return std::nullopt;
            }
            prev = v;
            if (v < d)
            {
                continue;
            }
            const auto y = v - d;
            // 現在値 v は y より大きいので、どちらの走査も遅くとも現在位置で止まる。
            while (norm(prefixes[from]) < y)
            {
                ++from;
            }
            to = std::max(from, to);
            while (norm(prefixes[to]) <= y)
            {
                ++to;
            }
            result += to - from;
        }
        return result;
    }

public:
    SubrectanglePrefixCounts() = default;
    SubrectanglePrefixCounts(const SubrectanglePrefixCounts &) = delete;

    std::uint64_t Count(const SubrectangleBand &input, std::int64_t target)
    {
        const Prefixes prefixes = input.data;
        const auto m = static_cast<std::uint64_t>(prefixes.size() - 1);
        const auto low = input.low, high = input.high;
        // 最小値と最大値がそれぞれ符号付き64ビットに収まっても、幅はその上限を超え得る。
        const auto magnitude = target < 0 ? -static_cast<std::uint64_t>(target) : static_cast<std::uint64_t>(target);
        const auto spread = static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low);
        if (magnitude > spread)
        {
            return 0;
        }
        if (spread == 0)
        {
            return m * (m + 1) / 2;
        }
        // 幅が小さければ、最小値からの差を配列の添字にする。短い帯では上限を緩める。
        if (spread <= std::max(m * 4, std::min<std::uint64_t>(m * 16, 16384)))
        {
            return Dense(prefixes, target, low, spread);
        }
        // 先頭と末尾に最小値と最大値があれば、単調性を確かめながら区間を数える。
        if ((low == 0 && high == prefixes.back()) || (high == 0 && low == prefixes.back()))
        {
            if (const auto sorted = Sorted(prefixes, target, low == 0))
            {
                return *sorted;
            }
        }
        return Sparse(prefixes, target);
    }

    std::uint64_t Sparse(Prefixes prefixes, std::int64_t target, std::uint64_t odd = Multiplier())
    {
        constexpr auto kNone = std::numeric_limits<std::uint32_t>::max();
        const auto n = prefixes.size();
        // 小さな表は余裕を持たせ、大きな表では初期化する領域を抑える。
        const auto base = std::bit_ceil(n - 1);
        const auto capacity = std::max(base, std::min<std::size_t>(base, 65536) * 4);
        // バケットの先頭、同じバケットの次の位置、出現回数を順に置く。キーは prefixes を参照する。
        auto *const buckets = Table(capacity, 2 * n, kNone);
        auto *const links = buckets + capacity;
        auto *const freq = links + n;
        const int shift = std::countl_zero(static_cast<std::uint64_t>(capacity - 1));
        // キーの比較回数に上限を設け、超えた帯だけソートで計算し直す。
        const auto limit = static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(std::bit_width(n));
        std::uint64_t probes = 0;
        const auto frequency = [&](std::int64_t x, std::uint32_t i, bool insert) -> std::uint32_t
        {
            const auto hash = static_cast<std::uint64_t>(x) * odd;
            auto &head = buckets[static_cast<std::size_t>(hash >> shift)];
            for (auto j = head; j != kNone; j = links[j])
            {
                ++probes;
                if (prefixes[j] == x)
                {
                    return insert ? freq[j]++ : freq[j];
                }
            }
            if (insert)
            {
                links[i] = head;
                freq[i] = 1;
                head = i;
            }
            return 0;
        };

        // target が 0 なら、頻度を増やす前の値を使えば検索は1回で済む。
        const auto collect = [&]<bool Zero>()
        {
            std::uint64_t result = 0;
            for (std::uint32_t i = 0; i < n; ++i)
            {
                if (probes > limit)
                {
                    return Ordered(prefixes, target);
                }
                if constexpr (Zero)
                {
                    result += frequency(prefixes[i], i, true);
                }
                else
                {
                    std::int64_t key;
                    if (Wanted(prefixes[i], target, key))
                    {
                        result += frequency(key, i, false);
                    }
                    frequency(prefixes[i], i, true);
                }
            }
            return result;
        };
        return target == 0 ? collect.template operator()<true>() : collect.template operator()<false>();
    }

private:
    std::uint64_t Dense(Prefixes prefixes, std::int64_t target, std::int64_t low, std::uint64_t spread)
    {
        auto *const buckets = Table(static_cast<std::size_t>(spread) + 1, 0, 0);
        std::uint64_t result = 0;
        if (target == 0)
        {
            for (const auto x : prefixes)
            {
                result += buckets[static_cast<std::size_t>(x - low)]++;
            }
        }
        else
        {
            for (const auto x : prefixes)
            {
                const auto index = static_cast<std::size_t>(x - low);
                const auto key = static_cast<std::uint64_t>(index) - static_cast<std::uint64_t>(target);
                if (key <= spread)
                {
                    result += buckets[static_cast<std::size_t>(key)];
                }
                ++buckets[index];
            }
        }
        return result;
    }
};
} // namespace detail

template <typename ValueAt>
[[nodiscard]] std::uint64_t count_subrectangles_with_sum(int height, int width, std::int64_t target, ValueAt value_at)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (height < 0 || width < 0)
    {
        throw std::invalid_argument("count_subrectangles_with_sum: negative dimension");
    }
#endif
    if (height == 0 || width == 0)
    {
        return 0;
    }
    const int rows = std::min(height, width);
    const int columns = std::max(height, width);
    const auto m = static_cast<std::size_t>(columns);
    // 1行なら列の和は不要。短すぎる帯や作業領域の大きい帯は1本ずつ処理する。
    const auto line_size = rows == 1 ? 0 : m;
    const bool pairs = rows > 1 && m >= 64 && m <= 65536;
    const auto extra_size = pairs ? m + 1 : 0;
    const auto buffer = std::make_unique_for_overwrite<std::int64_t[]>(line_size + m + 1 + extra_size);
    const std::span<std::int64_t> line(buffer.get(), line_size);
    const std::span<std::int64_t> prefixes(buffer.get() + line_size, m + 1);
    const std::span<std::int64_t> extra(buffer.get() + line_size + m + 1, extra_size);
    prefixes[0] = 0;
    if (pairs)
    {
        extra[0] = 0;
    }
    detail::SubrectanglePrefixCounts counts;
    const auto sweep = [&](auto read)
    {
        if (rows == 1)
        {
            detail::SubrectangleBand band{prefixes};
            for (int i = 0; i < columns; ++i)
            {
                band.Append(static_cast<std::size_t>(i), read(i, 0));
            }
            return counts.Count(band, target);
        }
        std::uint64_t answer = 0;
        for (int top = 0; top < rows; ++top)
        {
            std::ranges::fill(line, 0);
            // 連続する2本の帯をまとめると、列ごとの和の読み書きは1回で済む。
            const auto extend = [&]<bool Pair>(int bottom)
            {
                detail::SubrectangleBand first{prefixes}, second{extra};
                for (int i = 0; i < columns; ++i)
                {
                    const auto j = static_cast<std::size_t>(i);
                    auto x = detail::AddSubrectanglePrefix(line[j], read(i, bottom));
                    first.Append(j, x);
                    if constexpr (Pair)
                    {
                        x = detail::AddSubrectanglePrefix(x, read(i, bottom + 1));
                        second.Append(j, x);
                    }
                    line[j] = x;
                }
                // 帯内の区間数は最大 m*(m+1)/2 なので、検査は全体に足すときだけ行う。
                answer = detail::AddSubrectangleCount(answer, counts.Count(first, target));
                if constexpr (Pair)
                {
                    answer = detail::AddSubrectangleCount(answer, counts.Count(second, target));
                }
            };
            int bottom = top;
            if (pairs)
            {
                for (; bottom < rows - 1; bottom += 2)
                {
                    extend.template operator()<true>(bottom);
                }
            }
            for (; bottom < rows; ++bottom)
            {
                extend.template operator()<false>(bottom);
            }
        }
        return answer;
    };
    if (height > width)
    {
        return sweep([&](const int i, const int j) -> std::int64_t
                     {
                         return std::invoke(value_at, i, j);
                     });
    }
    return sweep([&](const int i, const int j) -> std::int64_t
                 {
                     return std::invoke(value_at, j, i);
                 });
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
#include <vector>

int main()
{
    int tests{};
    verify_in >> tests;
    for (int i = 0; i < tests; ++i)
    {
        int height{}, width{};
        verify_in >> height >> width;
        std::vector<std::string> grid(static_cast<std::size_t>(height));
        for (auto &row : grid)
        {
            verify_in >> row;
        }
        verify_out << sirkit::count_subrectangles_with_sum(height, width, 0, [&](int row, int col)
        {
            return grid[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] == '#' ? 1 : -1;
        }) << '\n';
    }
}
