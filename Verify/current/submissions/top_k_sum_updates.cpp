#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ab9b24049e94226bc81a3690bbcb2f137d099788735a7808d4b38547ad0f72c5
// Verify: https://atcoder.jp/contests/abc306/tasks/abc306_e
// Submission: https://atcoder.jp/contests/abc306/submissions/81752641

// Library: DataStructure/Top_K_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（選ぶ要素と残りの要素の境界）: https://atcoder.jp/contests/abc306/editorial/6607
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/top_k_sum.md
//
// API一覧
// TopKSum<T,Largest,Sum>(k=0): 空の多重集合を作る。Largestがtrueなら大きい方から選ぶ。O(1)。
// insert(value)/erase(value): 1個ずつ追加・削除する。eraseは要素がなければfalse。O(log(n+2))。
// set_k(k): 選ぶ個数を更新する。実際に選ぶ個数の差をdとしてO(1+d log(n+1))。
// sum(): 先頭min(k,n)個の和。結果がSumに収まること。O(1)。
// kth(): 順序上のk番目を返す。k=0またはn<kならnullopt。O(1)。
// k()/size()/empty(): 選ぶ個数・全要素数・空判定。O(1)。
// clear(): kを保ちながら全要素を削除する。O(n+1)。swap(other): O(1)。
// T・Sumはbool以外の整数型。nは現在の要素数。領域O(n+1)。
// コピー構築はO(n+1)。移動構築はO(1)で、移動元はk=0の空集合になる。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TOP_K_SUM_DEFINED
#define SIRKIT_TOP_K_SUM_DEFINED

template <std::integral T = int, bool Largest = false, std::integral Sum = T>
    requires(!std::same_as<T, bool> && !std::same_as<Sum, bool>)
class TopKSum
{
public:
    explicit TopKSum(std::size_t k = 0)
        : k_(k)
    {
    }

    TopKSum(const TopKSum &other)
        : k_(other.k_), size_(other.size_), prefix_(other.prefix_), sum_bits_(other.sum_bits_), single_(other.single_), blocks_(other.blocks_)
    {
        if (!blocks_.empty())
        {
            recent_ = blocks_.begin();
        }
        if (prefix_)
        {
            boundary_ = blocks_.begin();
            for (auto p = other.blocks_.begin(); p != other.boundary_; ++p)
            {
                ++boundary_;
            }
        }
    }

    TopKSum(TopKSum &&other)
    {
        swap(other);
    }

    TopKSum &operator=(TopKSum other) noexcept
    {
        swap(other);
        return *this;
    }

    void insert(T value)
    {
        if (blocks_.empty())
        {
            if (!size_)
            {
                single_ = value;
                size_ = 1;
                sum_bits_ = k_ ? static_cast<SumBits>(value) : 0;
                return;
            }
            recent_ = NewBlock(blocks_.end(), kFirst);
            recent_->second.Insert(single_);
            if (k_)
            {
                boundary_ = recent_;
                prefix_ = 1;
            }
        }
        auto p = Locate(value);
        if (p->second.used == kCapacity)
        {
            p = Split(p, value);
        }

        const bool all = size_ < k_;
        const bool replace = !all && k_ && Order{}(value, BoundaryValue());
        if (replace)
        {
            sum_bits_ += static_cast<SumBits>(value);
            sum_bits_ -= static_cast<SumBits>(BoundaryValue());
        }
        p->second.Insert(value);
        recent_ = p;
        if (all)
        {
            sum_bits_ += static_cast<SumBits>(value);
            boundary_ = std::prev(blocks_.end());
            prefix_ = boundary_->second.used;
        }
        else if (replace && p != boundary_ && --prefix_ == 0)
        {
            PreviousBlock(k_);
        }
        ++size_;
    }

    bool erase(T value)
    {
        if (empty())
        {
            return false;
        }
        if (blocks_.empty())
        {
            if (value != single_)
            {
                return false;
            }
            size_ = 0;
            sum_bits_ = 0;
            return true;
        }
        auto p = Locate(value);
        // キーは分割時の下限。下限と同じ値が直前のブロックだけに残る場合がある。
        if (Order{}(value, p->second.values[0]))
        {
            if (p == blocks_.begin() || std::prev(p)->second.Back() != value)
            {
                return false;
            }
            --p;
        }
        const bool selected = prefix_ && !Order{}(BoundaryValue(), value);
        if (!p->second.Erase(value))
        {
            return false;
        }
        if (selected)
        {
            sum_bits_ -= static_cast<SumBits>(value);
            if (size_ > k_)
            {
                // 選んだ側から1個消えたので、残りの先頭を選ぶ。
                if (p != boundary_)
                {
                    ++prefix_;
                }
                if (prefix_ > boundary_->second.used)
                {
                    ++boundary_;
                    prefix_ = 1;
                }
                sum_bits_ += static_cast<SumBits>(BoundaryValue());
            }
            else if (p == boundary_ && --prefix_ == 0)
            {
                PreviousBlock(size_ - 1);
            }
        }
        --size_;
        recent_ = Coalesce(p);
        return true;
    }

    void set_k(std::size_t k)
    {
        std::size_t count = std::min(k_, size_);
        const std::size_t goal = std::min(k, size_);
        k_ = k;
        if (blocks_.empty())
        {
            sum_bits_ = goal ? static_cast<SumBits>(single_) : 0;
            return;
        }
        while (count < goal)
        {
            if (!count)
            {
                boundary_ = blocks_.begin();
            }
            else if (prefix_ == boundary_->second.used)
            {
                ++boundary_;
                prefix_ = 0;
            }
            const auto &block = boundary_->second;
            const auto take = static_cast<unsigned>(std::min<std::size_t>(goal - count, block.used - prefix_));
            sum_bits_ += block.SumRange(prefix_, take);
            prefix_ += take;
            count += take;
        }
        while (count > goal)
        {
            const auto drop = static_cast<unsigned>(std::min<std::size_t>(count - goal, prefix_));
            prefix_ -= drop;
            count -= drop;
            sum_bits_ -= boundary_->second.SumRange(prefix_, drop);
            if (!prefix_)
            {
                PreviousBlock(count);
            }
        }
    }

    [[nodiscard]] Sum sum() const noexcept
    {
        return static_cast<Sum>(sum_bits_);
    }

    [[nodiscard]] std::optional<T> kth() const noexcept
    {
        if (!k_ || size_ < k_)
        {
            return std::nullopt;
        }
        return blocks_.empty() ? single_ : BoundaryValue();
    }

    [[nodiscard]] std::size_t k() const noexcept
    {
        return k_;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return size_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size_ == 0;
    }

    void clear() noexcept
    {
        recent_ = boundary_ = {};
        blocks_.clear();
        size_ = 0;
        prefix_ = 0;
        sum_bits_ = 0;
    }

    void swap(TopKSum &other) noexcept
    {
        blocks_.swap(other.blocks_);
        std::swap(k_, other.k_);
        std::swap(size_, other.size_);
        std::swap(prefix_, other.prefix_);
        std::swap(sum_bits_, other.sum_bits_);
        std::swap(single_, other.single_);
        std::swap(recent_, other.recent_);
        std::swap(boundary_, other.boundary_);
    }

private:
    using Order = std::conditional_t<Largest, std::greater<T>, std::less<T>>;
    // 部分和や境界の入れ替え途中の和がSumをはみ出しても、符号なしの演算なら下位ビットを保てる。
    using SumBits = std::make_unsigned_t<Sum>;
    static constexpr unsigned kCapacity = 64;
    static constexpr T kFirst = Largest ? std::numeric_limits<T>::max() : std::numeric_limits<T>::lowest();
    static constexpr T kLast = Largest ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max();

    struct Block
    {
        std::array<T, kCapacity> values;
        unsigned used = 0;
        SumBits sum = 0;

        Block()
        {
            values.fill(kLast);
        }

        T Back() const
        {
            return values[used - 1];
        }

        unsigned LowerBound(T value) const
        {
            if (!Order{}(values[0], value))
            {
                return 0;
            }
            if (sizeof(T) > 4 || used < kCapacity / 4)
            {
                return static_cast<unsigned>(std::lower_bound(values.begin(), values.begin() + used, value, Order{}) -
                                             values.begin());
            }
            // 未使用の位置はkLastなので、全スロットを一括比較しても個数に入らない。
            unsigned count = 0;
            for (const T x : values)
            {
                count += Order{}(x, value);
            }
            return count;
        }

        void Insert(T value)
        {
            if (used && Order{}(value, Back()))
            {
                const auto pos = values.begin() + LowerBound(value);
                std::move_backward(pos, values.begin() + used, values.begin() + used + 1);
                *pos = value;
            }
            else
            {
                values[used] = value;
            }
            ++used;
            sum += static_cast<SumBits>(value);
        }

        bool Erase(T value)
        {
            if (value != Back())
            {
                if (Order{}(Back(), value))
                {
                    return false;
                }
                const auto pos = values.begin() + LowerBound(value);
                if (*pos != value)
                {
                    return false;
                }
                std::move(pos + 1, values.begin() + used, pos);
            }
            values[--used] = kLast;
            sum -= static_cast<SumBits>(value);
            return true;
        }

        SumBits SumRange(unsigned first, unsigned count) const
        {
            if (count == used)
            {
                return sum;
            }
            SumBits result = 0;
            for (unsigned i = first; i < first + count; ++i)
            {
                result += static_cast<SumBits>(values[i]);
            }
            return result;
        }
    };

    using Blocks = std::multimap<T, Block, Order>;
    using Position = typename Blocks::iterator;

    Position NewBlock(Position before, T key)
    {
        return blocks_.emplace_hint(before, std::piecewise_construct, std::tie(key), std::tuple<>{});
    }

    Position Locate(T value)
    {
        // 同じ値が境界をまたぐときは、境界のブロック内で追加・削除する。
        if (prefix_ && value == BoundaryValue())
        {
            return boundary_;
        }
        const auto first = blocks_.begin();
        if (blocks_.size() == 1 || Order{}(value, first->second.Back()))
        {
            return first;
        }
        if (!Order{}(value, recent_->first) && !Order{}(recent_->second.Back(), value))
        {
            return recent_;
        }
        const auto last = std::prev(blocks_.end());
        if (!Order{}(value, last->first))
        {
            return last;
        }
        // 先頭のキーは常にkFirstで、upper_boundの直前が存在する。
        return std::prev(blocks_.upper_bound(value));
    }

    Position Split(Position p, T value)
    {
        constexpr auto half = kCapacity / 2;
        auto &left = p->second;
        const T key = left.values[half];
        const auto right = NewBlock(std::next(p), key);
        auto &block = right->second;
        std::copy_n(left.values.begin() + half, half, block.values.begin());
        std::fill_n(left.values.begin() + half, half, kLast);
        left.used = block.used = half;
        for (unsigned i = 0; i < half; ++i)
        {
            block.sum += static_cast<SumBits>(block.values[i]);
        }
        left.sum -= block.sum;
        if (prefix_ > half && p == boundary_)
        {
            boundary_ = right;
            prefix_ -= half;
        }
        return Order{}(value, key) ? p : right;
    }

    Position Merge(Position left, Position right)
    {
        auto &a = left->second;
        const auto &b = right->second;
        if (prefix_ && boundary_ == right)
        {
            boundary_ = left;
            prefix_ += a.used;
        }
        std::copy_n(b.values.begin(), b.used, a.values.begin() + a.used);
        a.used += b.used;
        a.sum += b.sum;
        blocks_.erase(right);
        return left;
    }

    Position Coalesce(Position p)
    {
        // 分割直後のブロックから1個削除するだけなら、隣を調べずに済む。
        const auto n = p->second.used;
        // 空なら隣と結合する。木に1ブロックしかなければ次の追加に使う。
        if (n < kCapacity / 2 - 1)
        {
            if (p != blocks_.begin() && (!n || n + std::prev(p)->second.used <= 3 * kCapacity / 4))
            {
                return Merge(std::prev(p), p);
            }
            const auto next = std::next(p);
            if (next != blocks_.end() && (!n || n + next->second.used <= 3 * kCapacity / 4))
            {
                return Merge(p, next);
            }
        }
        return p;
    }

    T BoundaryValue() const
    {
        return boundary_->second.values[prefix_ - 1];
    }

    void PreviousBlock(std::size_t count)
    {
        if (count)
        {
            --boundary_;
            prefix_ = boundary_->second.used;
        }
        else
        {
            boundary_ = {};
        }
    }

    std::size_t k_ = 0, size_ = 0;
    // 木を使う場合、境界のブロックでは先頭prefix_個を選ぶ。0なら選択なし。
    unsigned prefix_ = 0;
    SumBits sum_bits_ = 0;
    // 最初の1個は直接保持し、2個目を追加するときに木を作る。
    T single_{};
    Blocks blocks_;
    // 直近の更新と同じ値域なら、recent_から木の検索を省ける。
    Position boundary_{}, recent_{};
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


#include <cstdint>
#include <vector>

int main()
{
    std::size_t n, k, q;
    verify_in >> n >> k >> q;
    sirkit::TopKSum<int, true, std::int64_t> greatest(k);
    std::vector<int> values(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        greatest.insert(0);
    }
    for (std::size_t i = 0; i < q; ++i)
    {
        std::size_t position;
        int value;
        verify_in >> position >> value;
        --position;
        greatest.erase(values[position]);
        values[position] = value;
        greatest.insert(value);
        verify_out << greatest.sum() << '\n';
    }
}
