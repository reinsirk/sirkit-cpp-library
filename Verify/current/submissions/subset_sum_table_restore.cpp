#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 809a0306afda7ba52aba748f1861b11a85c45f22a2b538fb46f3189cbb59526d
// Verify: https://atcoder.jp/contests/tessoku-book/tasks/tessoku_book_cq
// Submission: https://atcoder.jp/contests/tessoku-book/submissions/81641173

// Library: Algorithm/Subset_Sum_Table.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: Um_nik, [Tutorial] Integer Subset Sum in O(S), https://codeforces.com/blog/entry/160077
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subset_sum_table.md
//
// API一覧
// [SubsetSumTable]
// SubsetSumTable(values) は非負整数列の各要素を高々 1 回使って作れる和をすべて記録する。
// 要素数を n、総和を S として構築は O(n+S+1) 時間、O(S+1) 領域。0 や同じ値が複数あってもよい。
// total() は総和、count() は 0 を含む異なる和の個数、reachable(target) は和 target を作れるかを返す。
// first_prefix(target) は和 target を作れる最短の接頭辞の長さを返す。以上の照会は各 O(1) 時間。
// restore(target) はその接頭辞から選ぶ 0 始まりの添字を昇順で 1 組返す。
// 選ぶ個数を k として復元は O(k+1) 時間・領域。作れない和では first_prefix と restore は nullopt。
// 和 0 では最短の接頭辞の長さは 0 で、復元結果は空列。入力を保存しておく必要はない。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBSET_SUM_TABLE_DEFINED
#define SIRKIT_SUBSET_SUM_TABLE_DEFINED

class SubsetSumTable
{
    using Size = std::size_t;
    using Short = std::uint16_t;
    static constexpr Size kAbsent = std::numeric_limits<Size>::max();
    static constexpr Short kShortAbsent = std::numeric_limits<Short>::max();

    struct Data
    {
        Size total_ = 0;
        Size unit_ = 1;
        Size count_ = 1;
        bool by_sum_ = false;
        bool all_positive_ = false;
        std::vector<Short> short_time_;
        std::vector<Size> wide_time_;
        std::vector<Size> amount_;

        // A positive item always creates at least the new total. When
        // every item equals unit_, the first prefix for x is simply x.
        [[nodiscard]] Size timestamp(Size x) const noexcept
        {
            if (short_time_.empty())
            {
                return wide_time_.empty() ? x : wide_time_[x];
            }
            return short_time_[x] == kShortAbsent ? kAbsent : short_time_[x];
        }

        [[nodiscard]] Size position(Size target) const noexcept
        {
            if (target > total_)
            {
                return kAbsent;
            }
            if (unit_ == 1)
            {
                return target;
            }
            return target % unit_ == 0 ? target / unit_ : kAbsent;
        }

        // For a short input with many new sums, shifting words can
        // replace the remaining individual probes. Rebuild reachability
        // from the start, keeping all earlier timestamps untouched.
        void finish_packed(std::span<const Size> values, Size width, Size start)
        {
            std::vector<std::uint64_t> words(1 + width / 64);
            words[0] = 1;
            Size limit = 0;
            for (Size i = 0; i < values.size(); ++i)
            {
                const auto v = values[i];
                limit += v;
                const auto offset = v / 64;
                const auto shift = v % 64;
                // Read a block before writing it. Descending blocks keep
                // every source bit from the state before this item.
                auto w = limit / 64 + 1;
                const auto update = [&](Size size)
                {
                    std::uint64_t shifted[4];
                    w -= size;
                    std::uint64_t active = 0;
                    for (Size j = 0; j < size; ++j)
                    {
                        shifted[j] = words[w + j - offset] << shift;
                    }
                    if (shift != 0 && w > offset)
                    {
                        for (Size j = 0; j < size; ++j)
                        {
                            shifted[j] |= words[w + j - offset - 1] >> (64 - shift);
                        }
                    }
                    for (Size j = 0; j < size; ++j)
                    {
                        auto &dest = words[w + j];
                        shifted[j] &= ~dest;
                        dest |= shifted[j];
                        active |= shifted[j];
                    }
                    if (i >= start && active)
                    {
                        for (Size j = 0; j < size; ++j)
                        {
                            auto add = shifted[j];
                            while (add)
                            {
                                short_time_[(w + j) * 64 + std::countr_zero(add)] = static_cast<Short>(i + 1);
                                ++count_;
                                add &= add - 1;
                            }
                        }
                    }
                };
                // Leave the lowest word, which has no carry-in, for the tail.
                while (w >= offset + 5)
                {
                    update(4);
                }
                while (w > offset)
                {
                    update(1);
                }
            }
        }

        template <bool TryPacked = false, class Time>
        void build(std::span<const Size> values, Size width, bool uniform, std::vector<Time> &time)
        {
            constexpr auto absent = std::numeric_limits<Time>::max();
            if (width >= time.max_size())
            {
                throw std::length_error("SubsetSumTable: table too large");
            }
            time.assign(width + 1, absent);
            time[0] = 0;
            if (uniform)
            {
                // The only normalized values are 0 and 1.
                for (Size i = 0; i < values.size(); ++i)
                {
                    if (values[i] != 0)
                    {
                        time[count_++] = static_cast<Time>(i + 1);
                    }
                }
                return;
            }

            // Retain each increment by prefix, or by sum if there are
            // many zeroes. Either representation takes O(width + 1) space.
            by_sum_ = width < values.size();
            if (by_sum_)
            {
                amount_.resize(width + 1);
            }
            else
            {
                amount_.assign(values.begin(), values.end());
            }
            std::vector<Size> frontier, next;
            Size limit = 0, stride = 0, first = 0;
            for (Size i = 0; i < values.size(); ++i)
            {
                if (values[i] == 0)
                {
                    continue;
                }
                const auto prefix = static_cast<Time>(i + 1);
                const auto a = unit_ == 1 ? values[i] : values[i] / unit_;
                const auto top = limit + a;
                if (!by_sum_ && unit_ != 1)
                {
                    amount_[i] = a;
                }
                if (count_ == limit + 1)
                {
                    // [0,limit] was full. Keep the new sums as an interval
                    // even if there is a gap between it and the old sums.
                    first = std::max(a, limit + 1);
                    const auto length = top + 1 - first;
                    if (length == 1)
                    {
                        time[top] = prefix;
                    }
                    else
                    {
                        std::fill_n(time.begin() + first, length, prefix);
                    }
                    if (by_sum_)
                    {
                        std::fill_n(amount_.begin() + first, length, a);
                    }
                    count_ += length;
                    frontier.clear();
                }
                else
                {
                    if (TryPacked && frontier.size() >= std::max<Size>(64, width / 128) &&
                        limit <= width / 2 && count_ > limit / 4)
                    {
                        // With at least 64 KiB of bits, even a long constant run
                        // can make repeated scans of the entire bitset expensive.
                        const auto remaining = values.size() - i;
                        const auto lookahead = width >= (Size{1} << 19) ? (remaining + 1) / 2 : remaining;
                        if (stride != a || !std::ranges::all_of(values.subspan(i, lookahead),
                                                               [a](Size v) { return a == v; }))
                        {
                            finish_packed(values, width, i);
                            return;
                        }
                    }
                    // Equal consecutive values cannot grow the frontier.
                    // This specialization stores amounts by input index,
                    // so compaction only needs to set the new timestamps.
                    if (TryPacked && stride == a && !frontier.empty())
                    {
                        Size used = 0;
                        for (const auto p : frontier)
                        {
                            const auto x = p + a;
                            if (time[x] == absent)
                            {
                                time[x] = prefix;
                                frontier[used++] = x;
                            }
                        }
                        count_ += used;
                        frontier.resize(used);
                        limit = top;
                        continue;
                    }
                    next.clear();
                    // On the final positive item, no subsequent step needs the frontier.
                    const auto record = [&](Size x)
                    {
                        time[x] = prefix;
                        if (by_sum_)
                        {
                            amount_[x] = a;
                        }
                        if (top == width)
                        {
                            ++count_;
                        }
                        else
                        {
                            next.push_back(x);
                        }
                    };
                    // The source must predate this item. Equal timestamps
                    // would reuse the current occurrence.
                    const auto extend = [&](Size x)
                    {
                        if (x < a)
                        {
                            return;
                        }
                        while (time[x] == absent && time[x - a] < prefix)
                        {
                            record(x);
                            if (top - x < stride)
                            {
                                break;
                            }
                            x += stride;
                        }
                    };
                    // A run starts just after a previous new sum p,
                    // or at the complement of p in the new total.
                    const auto inspect = [&](Size p)
                    {
                        // For equal consecutive items every new sum is p + a.
                        if (stride == a)
                        {
                            if (time[p + a] == absent)
                            {
                                record(p + a);
                            }
                            return;
                        }
                        extend(top - p);
                        if (top - p >= stride)
                        {
                            extend(p + stride);
                        }
                    };
                    if (frontier.empty())
                    {
                        for (Size p = first; p <= limit; ++p)
                        {
                            inspect(p);
                        }
                    }
                    else
                    {
                        for (const auto p : frontier)
                        {
                            inspect(p);
                        }
                    }
                    count_ += next.size();
                    frontier.swap(next);
                }
                limit = top;
                stride = a;
            }
        }

        explicit Data(std::span<const std::size_t> values)
        {
            Size scale = 0, positive = 0;
            for (const auto x : values)
            {
                if (x > kAbsent - total_)
                {
                    throw std::overflow_error("SubsetSumTable: sum overflows");
                }
                total_ += x;
                positive += x != 0;
                if (scale != 1 && scale != x)
                {
                    scale = std::gcd(scale, x);
                }
            }
            unit_ = std::max(scale, Size{1});
            const auto width = total_ / unit_;
            const bool uniform = width == positive;
            all_positive_ = positive == values.size();
            if (width == 0 || (uniform && all_positive_))
            {
                count_ += width;
                return;
            }
            // At most 128 scans of 64-bit words cost O(width + 1).
            // Keep sparse inputs and very uneven weights on the frontier.
            if (values.size() <= 128 && width >= 2048 && unit_ == 1 &&
                std::ranges::min(values) >= width / 256)
            {
                build<true>(values, width, false, short_time_);
            }
            else if (values.size() < kShortAbsent)
            {
                build(values, width, uniform, short_time_);
            }
            else
            {
                build(values, width, uniform, wide_time_);
            }
        }
    };

    std::shared_ptr<const Data> data_;

public:
    explicit SubsetSumTable(std::span<const std::size_t> values)
        : data_(std::make_shared<const Data>(values))
    {
    }

    SubsetSumTable(const SubsetSumTable &) noexcept = default;
    SubsetSumTable &operator=(const SubsetSumTable &) noexcept = default;

    [[nodiscard]] std::size_t total() const noexcept
    {
        return data_->total_;
    }

    [[nodiscard]] std::size_t count() const noexcept
    {
        return data_->count_;
    }

    [[nodiscard]] std::optional<std::size_t> first_prefix(std::size_t target) const noexcept
    {
        const auto x = data_->position(target);
        if (x == kAbsent || data_->timestamp(x) == kAbsent)
        {
            return std::nullopt;
        }
        return data_->timestamp(x);
    }

    [[nodiscard]] bool reachable(std::size_t target) const noexcept
    {
        return first_prefix(target).has_value();
    }

    [[nodiscard]] std::optional<std::vector<std::size_t>> restore(std::size_t target) const
    {
        auto x = data_->position(target);
        if (x == kAbsent || data_->timestamp(x) == kAbsent)
        {
            return std::nullopt;
        }
        std::vector<Size> indices;
        if (data_->amount_.empty())
        {
            indices.resize(x);
            for (; x != 0; --x)
            {
                indices[x - 1] = data_->timestamp(x) - 1;
            }
            return indices;
        }
        if (target == data_->total_ && data_->all_positive_)
        {
            indices.resize(data_->amount_.size());
            std::iota(indices.begin(), indices.end(), Size{}); // Every term is needed for the total.
            return indices;
        }
        while (x != 0)
        {
            const auto prefix = data_->timestamp(x);
            indices.push_back(prefix - 1);
            x -= data_->amount_[data_->by_sum_ ? x : prefix - 1];
        }
        std::ranges::reverse(indices);
        return indices;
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

#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{}, target{};
    verify_in >> n >> target;
    std::vector<std::size_t> cards(n);
    for (auto &card : cards)
    {
        verify_in >> card;
    }
    const SubsetSumTable sums(cards);
    const auto chosen = sums.restore(target);
    if (!chosen)
    {
        verify_out << "-1\n";
        return 0;
    }
    verify_out << chosen->size() << '\n';
    for (std::size_t i = 0; i < chosen->size(); ++i)
    {
        if (i != 0)
        {
            verify_out << ' ';
        }
        verify_out << (*chosen)[i] + 1;
    }
    verify_out << '\n';
}
