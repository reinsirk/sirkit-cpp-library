#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 465a0589d485004639c0070d3d388495016145f86431835c9dafff2819ba946f
// Verify: https://judge.yosupo.jp/problem/range_parallel_unionfind
// Submission: https://judge.yosupo.jp/submission/424993

// Library: DataStructure/Range_Parallel_Union_Find.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_parallel_union_find.md
//
// API一覧
// RangeParallelUnionFind(n=0): n頂点を独立成分として構築。O(n+1)時間・領域、n<=INT_MAX。
// merge_range(a,b,len[,on_merge]): 各i in [0,len)で頂点a+iとb+iを併合し、新規結合数を返す。
// on_merge(keep, absorbed)は実際の成分結合の直後に1回呼ぶ。再入更新は不可。例外時は完了済みの結合を保つ。
// merge(a,b)/unite(a,b): 1組だけ結合し、新規結合かを返す／戻り値なし。
// root(i)/leader(i)、same(a,b)/issame(a,b)、size(i)は通常のUnionFindと同じ。償却O(α(n+1))。
// size()/empty()/component_count(): 全頂点数、空判定、成分数。各O(1)。
// 最大処理区間長K、操作数QでO((n log(K+2)+Q)α(n+1))時間、O(n log(K+2))領域。
// レベルhは8^h長の有効開始位置n-8^h+1個を確保する。既知の周期で結合済みの範囲を省く。
// 空区間・重なった区間も可。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_PARALLEL_UNION_FIND_DEFINED
#define SIRKIT_RANGE_PARALLEL_UNION_FIND_DEFINED

class RangeParallelUnionFind
{
public:
    explicit RangeParallelUnionFind(std::size_t n = 0)
    {
        if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        {
            throw std::length_error("RangeParallelUnionFind: too many vertices");
        }
        levels_.emplace_back(n, -1);
        components_ = static_cast<int>(n);
        direct_remaining_ = 2 * n;
        uniform_ = {components_ / 2, components_ / 2 + 1, 1};
    }

    RangeParallelUnionFind(const RangeParallelUnionFind &) = default;
    RangeParallelUnionFind &operator=(const RangeParallelUnionFind &) = default;

    RangeParallelUnionFind(RangeParallelUnionFind &&other) noexcept
        : levels_(std::move(other.levels_)), components_(std::exchange(other.components_, 0)),
          direct_remaining_(other.direct_remaining_), uniform_(other.uniform_), checked_components_(other.checked_components_),
          last_(other.last_),
          periods_(std::exchange(other.periods_, {})), recent_(std::exchange(other.recent_, 0))
    {
        other.levels_.clear();
    }

    RangeParallelUnionFind &operator=(RangeParallelUnionFind &&other) noexcept
    {
        if (this != &other)
        {
            levels_ = std::move(other.levels_);
            components_ = std::exchange(other.components_, 0);
            direct_remaining_ = other.direct_remaining_;
            uniform_ = other.uniform_;
            last_ = other.last_;
            checked_components_ = other.checked_components_;
            periods_ = std::exchange(other.periods_, {});
            recent_ = std::exchange(other.recent_, 0);
            other.levels_.clear();
        }
        return *this;
    }

    template <class OnMerge>
    int merge_range(int a, int b, int length, OnMerge &&on_merge)
    {
        CheckRanges(a, b, length);
        if (components_ == 1 || length == 0 || a == b)
        {
            return 0;
        }

        return MergeNonempty(a, b, length, on_merge);
    }

private:
    template <class OnMerge>
    int MergeNonempty(int a, int b, int length, OnMerge &on_merge)
    {
        if (length < 8)
        {
            int count = 0;
            for (int i = 0; i < length; ++i)
            {
                count += MergeBlock(0, a + i, b + i, on_merge);
            }
            return count;
        }
        if (length < 128)
        {
            if (a == last_.a && b == last_.b && length <= last_.length)
            {
                return 0;
            }
            // 成分が少なくなったら、中央を含む連続した同一成分の範囲を再利用する。
            if (components_ <= size() / 512)
            {
                const int first = std::min(a, b), end = std::max(a, b) + length;
                const auto &known = periods_[recent_];
                if (known.start <= first && end <= known.end &&
                    (a - b) % known.step == 0)
                {
                    return 0;
                }
                if (checked_components_ != components_)
                {
                    ExtendPeriod(uniform_);
                    checked_components_ = components_;
                }
                if (uniform_.start <= first && end <= uniform_.end)
                {
                    return 0;
                }
            }
            const int changes = MergeSpan(a, b, length, on_merge);
            // 通知がすべて正常に終わった範囲だけを記録する。
            last_ = {a, b, length};
            return changes;
        }

        const int first = std::min(a, b), second = std::max(a, b);
        const int distance = second - first, end = second + length;
        const auto &known = periods_[recent_];
        if (known.start <= first && end <= known.end && distance % known.step == 0)
        {
            return 0;
        }
        // 区間全体が既存の一ブロックなら、対応が確定しているか直接確認できる。
        if (std::has_single_bit(static_cast<unsigned>(length)))
        {
            const auto bits = std::countr_zero(static_cast<unsigned>(length));
            const auto level = bits / kBranchBits;
            if (bits % kBranchBits == 0 && level < levels_.size() &&
                Find(levels_[level], a) == Find(levels_[level], b))
            {
                return 0;
            }
        }
        int prefix = 0, suffix = 0, representatives = 0, saved = 0;
        std::size_t best = recent_, weakest = recent_;
        for (std::size_t step = 0; step < periods_.size(); ++step)
        {
            const auto slot = (recent_ + step) % periods_.size();
            const auto &period = periods_[slot];
            if (period.pair_count() < periods_[weakest].pair_count())
            {
                weakest = slot;
            }
            const int left = std::clamp(period.start - first, 0, length);
            const int right = std::clamp(period.end - second, 0, length);
            if (right - left <= saved)
            {
                continue;
            }
            // Inside this interval the pair of components repeats every period.step.
            const int needed = distance % period.step == 0 ? 0 : std::min(period.step, right - left);
            if (right - left - needed > saved)
            {
                prefix = left;
                suffix = right;
                representatives = needed;
                saved = right - left - needed;
                best = slot;
                if (saved == length)
                {
                    recent_ = best;
                    return 0;
                }
            }
        }

        int result;
        if (saved != 0)
        {
            result = MergeSpan(a, b, prefix + representatives, on_merge);
            result += MergeSpan(a + suffix, b + suffix, length - suffix, on_merge);
        }
        else
        {
            result = MergeSpan(a, b, length, on_merge);
        }
        RememberPeriod({first, end, distance}, best, weakest);
        return result;
    }

public:
    int merge_range(int a, int b, int length)
    {
        return merge_range(a, b, length, [](int, int)
                           {
                           });
    }

    bool merge(int a, int b)
    {
        return merge_range(a, b, 1) != 0;
    }

    void unite(int a, int b)
    {
        (void)merge(a, b);
    }

    [[nodiscard]] int root(int i)
    {
        CheckIndex(i);
        return Find(levels_.front(), i);
    }

    [[nodiscard]] int leader(int i)
    {
        return root(i);
    }

    [[nodiscard]] bool same(int a, int b)
    {
        CheckIndex(a);
        CheckIndex(b);
        return Find(levels_.front(), a) == Find(levels_.front(), b);
    }

    [[nodiscard]] bool issame(int a, int b)
    {
        return same(a, b);
    }

    [[nodiscard]] int size(int i)
    {
        const auto representative = root(i);
        return -levels_.front()[representative];
    }

    [[nodiscard]] int size() const noexcept
    {
        return levels_.empty() ? 0 : static_cast<int>(levels_.front().size());
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }

    [[nodiscard]] int component_count() const noexcept
    {
        return components_;
    }

private:
    static constexpr unsigned kBranchBits = 3;
    struct Period
    {
        int start = 0, end = 0, step = 1;
        [[nodiscard]] int pair_count() const noexcept { return end - start - step; }
    };

    std::vector<std::vector<int>> levels_;
    int components_ = 0;
    std::size_t direct_remaining_ = 0;
    Period uniform_;
    int checked_components_ = 0;
    struct Span
    {
        int a = 0, b = 0, length = 0;
    };
    Span last_;
    std::array<Period, 4> periods_{};
    std::size_t recent_ = 0;

    void ExtendPeriod(Period &period) noexcept
    {
        auto &parents = levels_.front();
        while (period.start > 0 && Find(parents, period.start - 1) == Find(parents, period.start + period.step - 1))
        {
            --period.start;
        }
        const int n = size();
        while (period.end < n && Find(parents, period.end - period.step) == Find(parents, period.end))
        {
            ++period.end;
        }
    }

    void RememberPeriod(Period addition, std::size_t preferred, std::size_t weakest) noexcept
    {
        // Callbacks have completed. Both spans are now known to be periodic.
        for (std::size_t step = 0; step < periods_.size(); ++step)
        {
            const auto slot = (preferred + step) % periods_.size();
            auto &period = periods_[slot];
            const auto overlap = std::min(addition.end, period.end) - std::max(addition.start, period.start);
            if (overlap < std::max(addition.step, period.step))
            {
                continue;
            }
            int common = std::min(addition.step, period.step);
            const auto larger = std::max(addition.step, period.step);
            const auto remainder = larger % common;
            if (remainder != 0)
            {
                // Fine–Wilf guarantees the gcd period at this overlap length.
                if (overlap < std::int64_t{larger} + common - 1)
                {
                    continue;
                }
                common = std::gcd(common, remainder);
            }
            period = {std::min(period.start, addition.start), std::max(period.end, addition.end), common};
            ExtendPeriod(period);
            recent_ = slot;
            return;
        }
        if (addition.pair_count() > periods_[weakest].pair_count())
        {
            ExtendPeriod(addition);
            periods_[weakest] = addition;
            recent_ = weakest;
        }
    }

    template <class OnMerge>
    int MergeSpan(int a, int b, int length, OnMerge &on_merge)
    {
        if (length == 0)
        {
            return 0;
        }
        int result = 0;
        // 長い区間を直接走査する総量を2n組に制限し、上位段の構築を遅らせる。
        if (length >= 128 && length >= size() / 16 && static_cast<std::size_t>(length) <= direct_remaining_)
        {
            direct_remaining_ -= length;
            for (int i = 0; i < length; ++i)
            {
                result += MergeBlock(0, a + i, b + i, on_merge);
            }
            return result;
        }
        const auto level = (std::bit_width(static_cast<unsigned>(length)) - 1) / kBranchBits;
        const int n = size();
        while (levels_.size() <= level)
        {
            const auto width = std::size_t{1} << (kBranchBits * levels_.size());
            levels_.emplace_back(static_cast<std::size_t>(n) - width + 1, -1);
        }
        const int width = 1 << (kBranchBits * level);
        const int tail = length - width;
        for (int offset = 0; offset < tail; offset += width)
        {
            result += MergeBlock(level, a + offset, b + offset, on_merge);
        }
        return result + MergeBlock(level, a + tail, b + tail, on_merge);
    }

    void CheckIndex(int i) const
    {
        (void)i;
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= size())
        {
            throw std::out_of_range("RangeParallelUnionFind: invalid vertex");
        }
#endif
    }

    void CheckRanges(int a, int b, int length) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        const int n = size();
        if (length < 0 || length > n || a < 0 || b < 0 || a > n - length || b > n - length)
        {
            throw std::out_of_range("RangeParallelUnionFind: invalid range");
        }
#else
        (void)a;
        (void)b;
        (void)length;
#endif
    }

    static int Find(std::vector<int> &parents, int i) noexcept
    {
        while (parents[i] >= 0)
        {
            const int next = parents[i];
            if (parents[next] < 0)
            {
                return next;
            }
            i = parents[i] = parents[next];
        }
        return i;
    }

    template <class OnMerge>
    int MergeBlock(unsigned level, int a, int b, OnMerge &on_merge)
    {
        auto &parents = levels_[level];
        auto keep = Find(parents, a);
        auto absorbed = Find(parents, b);
        if (keep == absorbed)
        {
            return 0;
        }
        if (parents[keep] > parents[absorbed])
        {
            std::swap(keep, absorbed);
        }

        int count = 1;
        if (level != 0)
        {
            // 通知が例外を送出しても、未完了のブロックを結合済みにしない。
            const unsigned child = level - 1;
            const int width = 1 << (kBranchBits * child);
            count = 0;
            for (int i = 0; i < (1 << kBranchBits); ++i)
            {
                const int offset = i * width;
                count += MergeBlock(child, a + offset, b + offset, on_merge);
                if (components_ == 1)
                {
                    break;
                }
            }
        }

        parents[keep] += parents[absorbed];
        parents[absorbed] = keep;
        if (level == 0)
        {
            --components_;
            on_merge(keep, absorbed);
        }
        return count;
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

// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif


#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

int main()
{
    constexpr std::uint32_t kMod = 998244353;
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions))
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    std::vector<std::uint32_t> sums(n);
    if (!input.read(sums))
    {
        return 0;
    }

    RangeParallelUnionFind uf(n);
    std::uint32_t answer = 0;
    const auto joined = [&](int keep, int absorbed)
    {
        const auto product = std::uint64_t{sums[keep]} * sums[absorbed];
        answer = static_cast<std::uint32_t>((answer + product) % kMod);
        sums[keep] += sums[absorbed];
        if (sums[keep] >= kMod)
        {
            sums[keep] -= kMod;
        }
    };
    constexpr std::size_t batch = 2048;
    std::array<std::uint32_t, 3 * batch> operations;
    for (std::size_t remaining = q; remaining != 0;)
    {
        const auto count = std::min(batch, remaining);
        const auto current = std::span(operations).first(3 * count);
        if (!input.read(current))
        {
            return 0;
        }
        for (std::size_t i = 0; i < current.size(); i += 3)
        {
            uf.merge_range(static_cast<int>(current[i + 1]), static_cast<int>(current[i + 2]),
                           static_cast<int>(current[i]), joined);
            verify_out << answer << '\n';
        }
        remaining -= count;
    }
}
