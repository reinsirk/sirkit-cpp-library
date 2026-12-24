#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://yukicoder.me/problems/no/1597

// Library: Algorithm/Modular_Pair_Sum_Order.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Algorithm/Modular_Pair_Sum_Order.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/modular_pair_sum_order.md
//
// API一覧
// ModularPairSumOrder(left,right,modulus): 二列から一つずつ選ぶ組について、和を正のmodulusで割った余りを扱う。
// uint64_tの値を受け取り、各列長はUINT32_MAX以下。重複する値も添字で区別する。
// size(): 総組数。O(1)。count_at_most(bound): 余りがbound以下の組数。O(n+m+1)。
// kth_smallest(rank): 余りを昇順に並べたときの1始まりの順位。範囲外ならnullopt。O((n+m+1)log(modulus+1))。
// 構築O(n+m+1)時間・O(n+m+1)領域。各クエリはO(1)追加領域。
// 短い列をs、長い列をtとすると、s>0での計数はO(s log(1+t/s))時間。
// コピーは独立。移動元は空として使える。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PAIR_ORDER_SORT_DEFINED
#define SIRKIT_PAIR_ORDER_SORT_DEFINED
namespace detail {
template <class T>
bool try_pair_frequency_sort(std::vector<T> &values)
{
    // Sparse keys across many bytes can make a full radix pass expensive.
    // Try a bounded frequency table first. Failure leaves the input intact.
    struct Entry
    {
        T key;
        std::uint32_t count;
    };
    std::array<Entry, 1024> table{};
    std::array<std::size_t, 256> slots;
    std::size_t used = 0;
    const auto slot = [](T x) {
        std::uint64_t v = x;
        v ^= v >> 29;
        v *= 0x9e3779b97f4a7c15ULL;
        return v >> 54;
    };
    for (T x : values)
    {
        auto j = slot(x);
        for (unsigned probe = 0; probe < 8 && table[j].count && table[j].key != x; ++probe)
            j = (j + 1) % table.size();
        auto &entry = table[j];
        if (!entry.count)
        {
            if (used == slots.size()) return false;
            slots[used++] = j;
            entry.key = x;
        }
        else if (entry.key != x) return false;
        ++entry.count;
    }
    std::sort(slots.begin(), slots.begin() + used,
              [&](auto x, auto y) { return table[x].key < table[y].key; });
    auto dest = values.begin();
    for (std::size_t i = 0; i < used; ++i)
    {
        const auto &entry = table[slots[i]];
        dest = std::fill_n(dest, entry.count, entry.key);
    }
    return true;
}

// All callers enforce n <= UINT32_MAX. Unsigned offsets from the smallest
// key stay ordered even when subtracting across both signed endpoints.
template <class T>
void sort_pair_values(std::vector<T> &values)
{
    using U = std::make_unsigned_t<T>;
    if (std::is_sorted(values.begin(), values.end())) return;
    if (std::is_sorted(values.rbegin(), values.rend()))
    {
        std::reverse(values.begin(), values.end());
        return;
    }
    const auto n = values.size();
    if (n < 1024)
    {
        std::sort(values.begin(), values.end());
        return;
    }
    if (try_pair_frequency_sort(values)) return;
    const U low = U(*std::min_element(values.begin(), values.end()));
    U changed = 0;
    for (T x : values) changed |= U(U(x) - low);
    auto buffer = std::make_unique_for_overwrite<T[]>(n);
    T *from = values.data(), *to = buffer.get();
    for (int shift = 0; shift < std::numeric_limits<U>::digits; shift += 8)
    {
        if (!((changed >> shift) & 255)) continue;
        const auto digit = [=](T x) { return (U(U(x) - low) >> shift) & 255; };
        std::array<std::uint32_t, 256> offsets{};
        for (std::size_t j = 0; j < n; ++j) ++offsets[digit(from[j])];
        std::uint32_t total = 0;
        for (auto &x : offsets)
        {
            total += x;
            x = total - x;
        }
        for (std::size_t j = 0; j < n; ++j) to[offsets[digit(from[j])]++] = from[j];
        std::swap(from, to);
    }
    if (from != values.data()) std::copy_n(from, n, values.begin());
}
} // namespace detail
#endif

#ifndef SIRKIT_MODULAR_PAIR_SUM_ORDER_DEFINED
#define SIRKIT_MODULAR_PAIR_SUM_ORDER_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void check_modular_pair_sum_length(std::uint64_t length)
{
    if (length > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("ModularPairSumOrder: input is too long");
    }
}

inline std::uint64_t checked_modular_pair_sum_modulus(std::uint64_t modulus)
{
    if (modulus == 0)
    {
        throw std::invalid_argument("ModularPairSumOrder: modulus must be positive");
    }
    return modulus;
}

inline std::vector<std::uint64_t> sorted_pair_sum_residues(std::span<const std::uint64_t> values,
                                                            std::uint64_t modulus)
{
    check_modular_pair_sum_length(values.size());
    std::vector<std::uint64_t> residues;
    residues.reserve(values.size());
    for (const auto value : values)
    {
        residues.push_back(value < modulus ? value : value % modulus);
    }
    // Avoid redistributing a large constant background at every digit.
    const auto n = residues.size();
    if (n >= 1024 && residues[1] == residues[n / 2 + 1] && residues[1] == residues[n - 2])
    {
        const auto x = residues[1];
        const auto last = std::remove(residues.begin(), residues.end(), x);
        residues.erase(last, residues.end());
        sort_pair_values(residues);
        residues.insert(std::lower_bound(residues.begin(), residues.end(), x), n - residues.size(), x);
    }
    else sort_pair_values(residues);
    return residues;
}
} // namespace reinsirk::detail

class ModularPairSumOrder
{
public:
    ModularPairSumOrder(std::span<const std::uint64_t> left, std::span<const std::uint64_t> right,
                        std::uint64_t modulus)
        : modulus_(detail::checked_modular_pair_sum_modulus(modulus)),
          left_(detail::sorted_pair_sum_residues(left, modulus_)),
          right_(left.data() == right.data() && left.size() == right.size()
                     ? left_ : detail::sorted_pair_sum_residues(right, modulus_))
    {
        if (left_.size() > right_.size()) left_.swap(right_);
        if (!left_.empty())
        {
            if (left_.size() > 1)
            {
                const auto step = left_[1] - left_[0];
                const auto regular = [step](std::span<const U> a) {
                    for (std::size_t i = 1; i < a.size(); ++i)
                        if (a[i] - a[i - 1] != step) return false;
                    return true;
                };
                if (step && regular(left_) && regular(right_)) stride_ = step;
            }
            std::size_t end = right_.size();
            wrapped_ = size() - prefix_count<false>(0, left_.size(), modulus_ - 1, end);
        }
    }

    ModularPairSumOrder(const ModularPairSumOrder &) = default;

    ModularPairSumOrder(ModularPairSumOrder &&other) noexcept
    {
        swap_state(other);
    }

    ModularPairSumOrder &operator=(ModularPairSumOrder other) noexcept
    {
        swap_state(other);
        return *this;
    }

    [[nodiscard]] std::uint64_t size() const noexcept
    {
        return static_cast<std::uint64_t>(left_.size()) * right_.size();
    }

    [[nodiscard]] std::uint64_t count_at_most(std::uint64_t bound) const noexcept
    {
        if (bound >= modulus_ - 1)
        {
            return size();
        }
        if (left_.empty()) return 0;
        // Decreasing thresholds (bound - a) mod p, starting just past bound.
        // The threshold jumps from small to large only at this cut.
        const auto cut = std::size_t(std::upper_bound(left_.begin(), left_.end(), bound) - left_.begin());
        std::size_t end = right_.size();
        auto count = prefix_count<true>(cut, left_.size(), bound, end);
        count += prefix_count<false>(0, cut, bound, end);
        // Unsigned intermediates may wrap, but the final count fits.
        return count + wrapped_ - std::uint64_t(left_.size() - cut) * right_.size();
    }

    [[nodiscard]] std::optional<std::uint64_t> kth_smallest(std::uint64_t rank) const noexcept
    {
        if (rank == 0 || rank > size())
        {
            return std::nullopt;
        }
        U low = 0, high = modulus_ - 1;
        if (wrapped_ == 0 || wrapped_ == size())
        {
            const auto offset = wrapped_ ? modulus_ : 0;
            low = left_.front() + right_.front() - offset;
            high = left_.back() + right_.back() - offset;
        }
        while (low < high)
        {
            const auto middle = std::midpoint(low, high);
            if (count_at_most(middle) < rank)
            {
                low = middle + 1;
            }
            else
            {
                high = middle;
            }
        }
        return low;
    }

private:
    using U = std::uint64_t;
    template <bool Wrapped>
    U prefix_count(std::size_t i, std::size_t stop, U bound, std::size_t &end) const noexcept
    {
        const auto limit = [&](std::size_t row) {
            if constexpr (Wrapped) return modulus_ - (left_[row] - bound);
            else return bound - left_[row];
        };
        if (i == stop || !end || right_.front() > limit(i)) return 0;
        if (right_[end - 1] <= limit(stop - 1)) return U(stop - i) * end;
        if (stride_)
        {
            // The row lengths before clipping decrease by exactly one.
            const auto width = (limit(i) - right_.front()) / stride_ + 1;
            const U rows = stop - i;
            const U full = width >= end ? width - end + 1 : 0;
            const U partial = std::min(rows, width) - full;
            const U total = full * end + partial * (width - full) - partial * (partial - 1) / 2;
            end = width >= rows ? std::size_t(width - rows + 1) : 0;
            return total;
        }
        U total = 0;
        if (right_.size() / left_.size() >= 16)
        {
            for (; i < stop && end; ++i)
            {
                const auto x = limit(i);
                if (right_[end - 1] > x)
                {
                    std::size_t step = 1, last = end;
                    while (right_[end - step] > x)
                    {
                        last = end - step;
                        if (step > end / 2)
                        {
                            step = end;
                            break;
                        }
                        step *= 2;
                    }
                    end = std::upper_bound(right_.begin() + (end - step), right_.begin() + last, x)
                        - right_.begin();
                }
                total += end;
            }
            return total;
        }
        // With regular gaps the inner loop is predictable. The sample only
        // selects a traversal. Both paths examine exact row boundaries.
        const auto regular = [](std::span<const U> a) {
            if (a.size() < 64) return false;
            a = a.subspan((a.size() - 64) / 2, 64);
            if (a.front() == a.back()) return false;
            unsigned changes = 0;
            for (std::size_t j = 5; j < 64; ++j)
                changes += a[j] - a[j - 1] != a[j - 4] - a[j - 5];
            return changes < 16;
        };
        if (regular(left_) && regular(right_))
        {
            for (; i < stop && end; ++i)
            {
                const auto x = limit(i);
                while (end && right_[end - 1] > x) --end;
                total += end;
            }
            return total;
        }
        while (i < stop && end)
        {
            if (end >= 64 && right_[end - 64] > limit(i))
            {
                end -= 64;
                continue;
            }
            if (stop - i >= 64 && right_[end - 1] <= limit(i + 63))
            {
                total += U(64) * end;
                i += 64;
                continue;
            }
            auto steps = std::min<std::size_t>(64, std::min(stop - i, end));
            do
            {
                const bool take = right_[end - 1] <= limit(i);
                total += take ? end : 0;
                i += take;
                end -= !take;
            } while (--steps);
        }
        return total;
    }

    void swap_state(ModularPairSumOrder &other) noexcept
    {
        std::swap(modulus_, other.modulus_);
        std::swap(stride_, other.stride_);
        std::swap(wrapped_, other.wrapped_);
        left_.swap(other.left_);
        right_.swap(other.right_);
    }

    std::uint64_t modulus_ = 1, wrapped_ = 0, stride_ = 0;
    std::vector<std::uint64_t> left_, right_;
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
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n = 0;
    std::uint64_t rank = 0, modulus = 0;
    verify_in >> n >> rank >> modulus;
    std::vector<std::uint64_t> left(n), right(n);
    for (auto &value : left)
    {
        verify_in >> value;
    }
    for (auto &value : right)
    {
        verify_in >> value;
    }
    const sirkit::ModularPairSumOrder order(left, right, modulus);
    verify_out << *order.kth_smallest(rank) << '\n';
}
