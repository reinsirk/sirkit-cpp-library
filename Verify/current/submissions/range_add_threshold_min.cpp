#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 4cda65d9c644e587c34161dc7643d4591db1d3e4c15f558d5029d77088ec1d80
// Verify: https://atcoder.jp/contests/awc0100/tasks/awc0100_k
// Submission: https://atcoder.jp/contests/awc0100/submissions/81198086

// Library: DataStructure/Range_Add_Threshold_Min.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（固定キーと区間加算の用途）: https://atcoder.jp/contests/awc0100/tasks/awc0100_k
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_add_threshold_min.md
//
// API一覧
// RangeAddThresholdMin: std::vectorを渡して要素型を推論できる。
// RangeAddThresholdMin<Key>(keys,values,b=0): 固定キーとint64_t値を保持。b=0はおよそsqrt(n)、空構築可。
// 構築はO(n*log(b+1)+1)時間・O(n+1)領域。keyのコピーと比較はO(1)とする。
// size()/empty()/get(i): 長さ/空か/値。O(1)。add(l,r,delta): 半開区間へ加算。O(b+n/b+1)。
// minimum_at_least(l,r,key): キーがkey以上の最小値。なければnullopt。O(b+(n/b+1)*log(b+1))。
// minimum_at_least(key): 全体版。O((n/b+1)*log(b+1))。区間と位置は0始まり。
// 検査が有効なら範囲外またはint64_tを超える更新で例外を送り、更新前の内容を保つ。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ADD_THRESHOLD_MIN_DEFINED
#define SIRKIT_RANGE_ADD_THRESHOLD_MIN_DEFINED

template <std::totally_ordered Key>
class RangeAddThresholdMin
{
    using Value = std::int64_t;
    using Offset = std::uint64_t;

    static Value shifted(Value base, Offset offset) noexcept
    {
        // 実値が表現可能な限り、差分そのものがint64_tを超えても同じ実値へ戻る。
        return static_cast<Value>(static_cast<Offset>(base) + offset);
    }

    struct Block
    {
        std::size_t first;
        std::vector<Key> keys;
        std::vector<Value> base;
        std::vector<std::size_t> order;
        std::vector<Value> suffix_min;
        Value raw_max = 0;
        Offset shift = 0;

        Block(std::size_t begin, std::span<const Key> key_part, std::span<const Value> value_part)
            : first(begin), keys(key_part.begin(), key_part.end()), base(value_part.begin(), value_part.end()),
              order(keys.size()), suffix_min(keys.size())
        {
            std::iota(order.begin(), order.end(), std::size_t{0});
            const auto &fixed = std::as_const(keys);
            std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
            {
                return fixed[a] < fixed[b];
            });
            refresh();
        }

        [[nodiscard]] std::size_t size() const noexcept
        {
            return base.size();
        }

        [[nodiscard]] Value get(std::size_t i) const noexcept
        {
            return shifted(base[i], shift);
        }

        void refresh() noexcept
        {
            auto minimum = std::numeric_limits<Value>::max();
            auto maximum = std::numeric_limits<Value>::min();
            for (auto cursor = order.size(); cursor != 0;)
            {
                --cursor;
                const auto raw = base[order[cursor]];
                minimum = std::min(minimum, raw);
                maximum = std::max(maximum, raw);
                suffix_min[cursor] = minimum;
            }
            raw_max = maximum;
        }

        void add_part(std::size_t left, std::size_t right, Offset delta) noexcept
        {
            if (shift != 0)
            {
                for (auto &value : base)
                {
                    value = shifted(value, shift);
                }
                shift = 0;
            }
            for (auto i = left; i < right; ++i)
            {
                base[i] = shifted(base[i], delta);
            }
            refresh();
        }
    };

    std::size_t size_ = 0;
    std::size_t width_ = 1;
    std::vector<Block> blocks_;

    void check_range([[maybe_unused]] std::size_t left, [[maybe_unused]] std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("RangeAddThresholdMin: range");
        }
#endif
    }

    template <class Self, class Action>
    static void visit_slices(Self &self, std::size_t left, std::size_t right, Action action)
    {
        if (left == right)
        {
            return;
        }
        const auto last = (right - 1) / self.width_;
        for (auto id = left / self.width_; id <= last; ++id)
        {
            auto &block = self.blocks_[id];
            const auto from = std::max(left, block.first) - block.first;
            const auto to = std::min(right - block.first, block.size());
            action(block, from, to, from == 0 && to == block.size());
        }
    }

public:
    RangeAddThresholdMin() = default;

    RangeAddThresholdMin(std::span<const Key> keys, std::span<const Value> values, std::size_t block_width = 0)
        : size_(values.size()), width_(block_width)
    {
        if (keys.size() != values.size())
        {
            throw std::invalid_argument("RangeAddThresholdMin: key/value lengths");
        }
        if (width_ == 0)
        {
            width_ = std::max<std::size_t>(1, static_cast<std::size_t>(std::sqrt(static_cast<double>(size_))));
        }
        blocks_.reserve(size_ / width_ + (size_ % width_ != 0));
        for (std::size_t first = 0; first < size_;)
        {
            const auto count = std::min(width_, size_ - first);
            blocks_.emplace_back(first, keys.subspan(first, count), values.subspan(first, count));
            first += count;
        }
    }

    RangeAddThresholdMin(const RangeAddThresholdMin &) = default;

    RangeAddThresholdMin(RangeAddThresholdMin &&other) noexcept
        : size_(std::exchange(other.size_, 0)), width_(std::exchange(other.width_, 1)), blocks_(std::move(other.blocks_))
    {
        other.blocks_.clear();
    }

    RangeAddThresholdMin &operator=(RangeAddThresholdMin other) noexcept
    {
        std::swap(size_, other.size_);
        std::swap(width_, other.width_);
        blocks_.swap(other.blocks_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return size_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size_ == 0;
    }

    [[nodiscard]] Value get(std::size_t position) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= size())
        {
            throw std::out_of_range("RangeAddThresholdMin: position");
        }
#endif
        return blocks_[position / width_].get(position % width_);
    }

    void add(std::size_t left, std::size_t right, Value delta)
    {
        check_range(left, right);
        if (delta == 0)
        {
            return;
        }
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto low = std::numeric_limits<Value>::min();
        constexpr auto high = std::numeric_limits<Value>::max();
        const auto allowed_min = delta < 0 ? low - delta : low;
        const auto allowed_max = delta > 0 ? high - delta : high;
        const auto validate = [allowed_min, allowed_max](Value value)
        {
            if (value < allowed_min || value > allowed_max)
            {
                throw std::overflow_error("RangeAddThresholdMin: addition overflow");
            }
        };
        visit_slices(std::as_const(*this), left, right, [&](const Block &block, std::size_t from, std::size_t to, bool full)
        {
            if (full)
            {
                validate(shifted(block.suffix_min.front(), block.shift));
                validate(shifted(block.raw_max, block.shift));
            }
            else
            {
                for (auto i = from; i < to; ++i)
                {
                    validate(block.get(i));
                }
            }
        });
#endif
        const auto offset = static_cast<Offset>(delta);
        visit_slices(*this, left, right, [&](Block &block, std::size_t from, std::size_t to, bool full)
        {
            if (full)
            {
                block.shift += offset;
            }
            else
            {
                block.add_part(from, to, offset);
            }
        });
    }

    [[nodiscard]] std::optional<Value> minimum_at_least(std::size_t left, std::size_t right, const Key &threshold) const
    {
        check_range(left, right);
        std::optional<Value> best;
        const auto include = [&](Value candidate)
        {
            if (!best || candidate < *best)
            {
                best = candidate;
            }
        };
        visit_slices(*this, left, right, [&](const Block &block, std::size_t from, std::size_t to, bool full)
        {
            if (full)
            {
                const auto key_less = [&](std::size_t i, const Key &target)
                {
                    return block.keys[i] < target;
                };
                const auto match = std::lower_bound(block.order.begin(), block.order.end(), threshold, key_less);
                if (match != block.order.end())
                {
                    include(shifted(block.suffix_min[static_cast<std::size_t>(match - block.order.begin())], block.shift));
                }
            }
            else
            {
                for (auto i = from; i < to; ++i)
                {
                    if (!(block.keys[i] < threshold))
                    {
                        include(block.get(i));
                    }
                }
            }
        });
        return best;
    }

    [[nodiscard]] std::optional<Value> minimum_at_least(const Key &threshold) const
    {
        return minimum_at_least(0, size(), threshold);
    }
};

template <class Key, class Allocator>
RangeAddThresholdMin(const std::vector<Key, Allocator> &, std::span<const std::int64_t>, std::size_t = 0)
    -> RangeAddThresholdMin<Key>;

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
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n{}, width{}, q{};
    verify_in >> n >> width >> q;
    std::vector<std::int64_t> rents(n);
    std::vector<int> parking(n);
    for (auto &rent : rents)
    {
        verify_in >> rent;
    }
    for (auto &space : parking)
    {
        verify_in >> space;
    }
    const auto candidates = n - width + 1;
    std::vector<std::int64_t> values(candidates);
    std::vector<int> keys(candidates);
    for (std::size_t i = 0; i < width; ++i)
    {
        values[0] += rents[i];
        keys[0] += parking[i];
    }
    for (std::size_t i = 1; i < candidates; ++i)
    {
        values[i] = values[i - 1] + rents[i + width - 1] - rents[i - 1];
        keys[i] = keys[i - 1] + parking[i + width - 1] - parking[i - 1];
    }
    sirkit::RangeAddThresholdMin<int> windows(keys, values);
    for (std::size_t query = 0; query < q; ++query)
    {
        int type{};
        std::size_t position{};
        std::int64_t rent{};
        verify_in >> type >> position >> rent;
        if (type == 1)
        {
            --position;
            const auto left = position + 1 < width ? 0 : position + 1 - width;
            const auto right = std::min(candidates, position + 1);
            windows.add(left, right, rent - rents[position]);
            rents[position] = rent;
        }
        else if (const auto answer = windows.minimum_at_least(static_cast<int>(position)))
        {
            verify_out << *answer << '\n';
        }
        else
        {
            verify_out << "IMPOSSIBLE\n";
        }
    }
}
