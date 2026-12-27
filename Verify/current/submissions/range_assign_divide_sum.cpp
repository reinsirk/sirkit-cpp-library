#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: c1cd36a4bebeddae158f09930c26b2ba1be764a992d3a18d1b622b20e85e4059
// Verify: https://atcoder.jp/contests/abc256/tasks/abc256_h
// Submission: https://atcoder.jp/contests/abc256/submissions/81728798

// Library: DataStructure/Range_Assign_Divide_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（区間除算と計算量）: https://atcoder.jp/contests/abc256/editorial/4113
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_assign_divide_sum.md
//
// API一覧
// RangeAssignDivideSum() / (n,x=0) / (std::span<const std::int64_t> a): 空列、同じ値n個、配列から構築。O(n+1)時間・領域。
// 値は非負のstd::int64_t、区間は0始まりの半開区間。size()/empty(): 長さ/空判定。O(1)。
// assign(l,r,x): [l,r)をxに置き換える。O(log(n+2))。
// divide(l,r,d): [l,r)の各値を正整数dで割り、小数部分を切り捨てる。1回は最悪O(n+1)。
// 初期値と代入値の最大をUとすると、構築とq回のassign/divideは合計O((n+1+q log(n+2)) log(U+2))。
// sum(l,r): [l,r)の和。std::int64_tに収まらなければoverflow_error。get(i): 位置iの値。各O(log(n+2))。
// values(): 現在の列のコピー。O(n+1)。オブジェクトのコピーも独立で、上の合計時間では新たな構築と数える。
// 移動構築はO(1)。別のオブジェクトへの移動後、移動元は空列。
// SKIP_RUNTIME_CHECKSで範囲と値の非負検査を省く。除数、容量、和の上限は常に検査。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ASSIGN_DIVIDE_SUM_DEFINED
#define SIRKIT_RANGE_ASSIGN_DIVIDE_SUM_DEFINED

class RangeAssignDivideSum
{
    using Value = std::uint64_t;
    static constexpr Value kTooLarge = Value{1} << std::numeric_limits<std::int64_t>::digits;
    static constexpr Value kMixed = kTooLarge;

    struct Node
    {
        Value sum = 0;
        // 下位63ビットが最大値、最上位ビットが立っていれば値が混在する。
        Value state = 0;

        bool same() const noexcept
        {
            return state < kMixed;
        }

        Value maximum() const noexcept
        {
            return state & (kMixed - 1);
        }
    };

    static constexpr std::size_t kBlock = 16;
    std::vector<Node> nodes_;
    // 値がそろった節点では、子孫の情報もraw_の値も古くてよい。
    std::vector<Value> raw_;

    static std::size_t blocks(std::size_t n) noexcept
    {
        return n / kBlock + (n % kBlock != 0);
    }

    static std::size_t left_size(std::size_t n) noexcept
    {
        // 左側の葉には常にkBlock個ずつ入る。末尾の端数は右側に置く。
        return blocks(n) / 2 * kBlock;
    }

    static std::size_t node_count(std::size_t n)
    {
        if (n > std::vector<Value>{}.max_size())
        {
            throw std::length_error("RangeAssignDivideSum: too many elements");
        }
        // 葉数は最大でもsize_tの値域の1/16。切り上げ先の2のべきとその2倍も表せる。
        return n == 0 ? 0 : 2 * std::bit_ceil(blocks(n));
    }

    static Value checked_value(std::int64_t x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (x < 0)
        {
            throw std::invalid_argument("RangeAssignDivideSum: negative value");
        }
#endif
        return static_cast<Value>(x);
    }

    void check_range(std::size_t l, std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > size())
        {
            throw std::out_of_range("RangeAssignDivideSum: invalid range");
        }
#else
        (void)l;
        (void)r;
#endif
    }

    // 和は2^63で打ち切る。両方が上限でも足し算をあふれさせない。
    static Value add(Value a, Value b) noexcept
    {
        return a > kTooLarge - b ? kTooLarge : a + b;
    }

    static Value product(Value x, std::size_t n) noexcept
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const auto p = static_cast<__uint128_t>(x) * n;
        return p < kTooLarge ? static_cast<Value>(p) : kTooLarge;
#else
        if (x != 0 && n > (kTooLarge - 1) / x)
        {
            return kTooLarge;
        }
        return x * n;
#endif
    }

    void fill(std::size_t p, std::size_t n, Value x) noexcept
    {
        nodes_[p] = {product(x, n), x};
    }

    // 長さkBlock以下の葉は要素を直接走査する。
    static Node summarize(std::span<const Value> a) noexcept
    {
        Value low = a.front(), high = a.front(), sum = 0;
        for (Value x : a)
        {
            low = std::min(low, x);
            high = std::max(high, x);
            sum = add(sum, x);
        }
        return {sum, low == high ? high : kMixed | high};
    }

    // 根は1番。子がともに同じ値で一様なときだけ親も一様になる。
    void pull(std::size_t p) noexcept
    {
        const Node &a = nodes_[2 * p];
        const Node &b = nodes_[2 * p + 1];
        const auto state = a.state == b.state ? a.state : kMixed | std::max(a.maximum(), b.maximum());
        nodes_[p] = {add(a.sum, b.sum), state};
    }

    void build(std::size_t p, std::span<const Value> a) noexcept
    {
        if (a.size() <= kBlock)
        {
            nodes_[p] = summarize(a);
            return;
        }
        const auto half = left_size(a.size());
        build(2 * p, a.first(half));
        build(2 * p + 1, a.subspan(half));
        pull(p);
    }

    static void divide_leaf(std::span<Value> a, Value d) noexcept
    {
        if (std::has_single_bit(d))
        {
            const auto shift = std::countr_zero(d);
            for (auto &x : a)
            {
                x >>= shift;
            }
        }
        else
        {
            for (auto &x : a)
            {
                x /= d;
            }
        }
    }

    // [l,r)は節点の左端を0とする空でない区間。
    template <bool Divide>
    void update(std::size_t p, std::span<Value> a, std::size_t l, std::size_t r, Value x) noexcept
    {
        const Node &node = nodes_[p];
        if (l == 0 && r == a.size())
        {
            if constexpr (!Divide)
            {
                fill(p, a.size(), x);
                return;
            }
            else if (node.same())
            {
                fill(p, a.size(), node.state / x);
                return;
            }
            else if (node.maximum() < x)
            {
                fill(p, a.size(), 0);
                return;
            }
        }
        // 部分更新でも、全て0の区間の除算や、同じ値の代入は不要。
        if (node.state == (Divide ? 0 : x))
        {
            return;
        }
        if (a.size() <= kBlock)
        {
            if (node.same())
            {
                // 一様な葉の一部だけが変わる。変更前後の2値だけで和と最大値を求める。
                const Value old = node.state;
                const Value next = Divide ? old / x : x;
                std::fill(a.begin(), a.end(), old);
                std::fill(a.begin() + l, a.begin() + r, next);
                const auto count = r - l;
                nodes_[p] = {add(product(old, a.size() - count), product(next, count)), kMixed | std::max(old, next)};
                return;
            }
            if constexpr (Divide)
            {
                divide_leaf(a.subspan(l, r - l), x);
            }
            else
            {
                std::fill(a.begin() + l, a.begin() + r, x);
            }
            nodes_[p] = summarize(a);
            return;
        }
        const auto half = left_size(a.size());
        if (node.same())
        {
            fill(2 * p, half, node.state);
            fill(2 * p + 1, a.size() - half, node.state);
        }
        if (l < half)
        {
            update<Divide>(2 * p, a.first(half), l, std::min(r, half), x);
        }
        if (r > half)
        {
            update<Divide>(2 * p + 1, a.subspan(half), std::max(l, half) - half, r - half, x);
        }
        pull(p);
    }

    Value scan(std::size_t l, std::size_t r) const noexcept
    {
        Value sum = 0;
        for (auto i = l; i < r; ++i)
        {
            sum = add(sum, raw_[i]);
        }
        return sum;
    }

    // 端をそろえた部分和。反対側の子へ進むときは手前の子の和を足す。
    template <bool Prefix>
    Value boundary_sum(std::size_t p, std::size_t l, std::size_t r, std::size_t count) const noexcept
    {
        Value sum = 0;
        for (;;)
        {
            const Node &node = nodes_[p];
            if (count == r - l)
            {
                return add(sum, node.sum);
            }
            if (node.same())
            {
                return add(sum, product(node.state, count));
            }
            if (r - l <= kBlock)
            {
                return add(sum, Prefix ? scan(l, l + count) : scan(r - count, r));
            }
            const auto mid = l + left_size(r - l);
            const auto width = Prefix ? mid - l : r - mid;
            const bool beyond = count > width;
            if (beyond)
            {
                const auto child = Prefix ? 2 * p : 2 * p + 1;
                sum = add(sum, nodes_[child].sum);
                count -= width;
            }
            const bool right = Prefix ? beyond : !beyond;
            p = 2 * p + right;
            l = right ? mid : l;
            r = right ? r : mid;
        }
    }

    Value read(std::size_t l, std::size_t r) const noexcept
    {
        std::size_t p = 1, first = 0, last = size();
        for (;;)
        {
            const Node &node = nodes_[p];
            if (node.same())
            {
                return product(node.state, r - l);
            }
            if (last - first <= kBlock)
            {
                return scan(l, r);
            }
            const auto mid = first + left_size(last - first);
            const bool right = l >= mid;
            // lとr-1の属する子が分かれたら、左の末尾と右の先頭を足す。
            if (right != (r > mid))
            {
                return add(boundary_sum<false>(2 * p, first, mid, mid - l), boundary_sum<true>(2 * p + 1, mid, last, r - mid));
            }
            p = 2 * p + right;
            first = right ? mid : first;
            last = right ? last : mid;
        }
    }

    void collect(std::size_t p, std::span<const Value> a, std::span<std::int64_t> out) const noexcept
    {
        const Node &node = nodes_[p];
        if (node.same())
        {
            std::fill(out.begin(), out.end(), static_cast<std::int64_t>(node.state));
            return;
        }
        if (a.size() <= kBlock)
        {
            std::copy(a.begin(), a.end(), out.begin());
            return;
        }
        const auto half = left_size(a.size());
        collect(2 * p, a.first(half), out.first(half));
        collect(2 * p + 1, a.subspan(half), out.subspan(half));
    }

    void swap(RangeAssignDivideSum &other) noexcept
    {
        raw_.swap(other.raw_);
        nodes_.swap(other.nodes_);
    }

public:
    RangeAssignDivideSum() = default;

    explicit RangeAssignDivideSum(std::size_t n, std::int64_t x = 0)
        : nodes_(node_count(n)), raw_(n)
    {
        const auto value = checked_value(x);
        if (n != 0)
        {
            fill(1, n, value);
        }
    }

    explicit RangeAssignDivideSum(std::span<const std::int64_t> a)
        : nodes_(node_count(a.size())), raw_(a.size())
    {
        if (!empty())
        {
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                raw_[i] = checked_value(a[i]);
            }
            build(1, raw_);
        }
    }

    RangeAssignDivideSum(const RangeAssignDivideSum &) = default;

    RangeAssignDivideSum(RangeAssignDivideSum &&other) noexcept
    {
        swap(other);
    }

    RangeAssignDivideSum &operator=(RangeAssignDivideSum other) noexcept
    {
        swap(other);
        return *this;
    }

    std::size_t size() const noexcept
    {
        return raw_.size();
    }

    bool empty() const noexcept
    {
        return raw_.empty();
    }

    void assign(std::size_t l, std::size_t r, std::int64_t x)
    {
        check_range(l, r);
        const auto value = checked_value(x);
        if (l != r)
        {
            if (r - l == size())
            {
                fill(1, size(), value);
            }
            else
            {
                update<false>(1, raw_, l, r, value);
            }
        }
    }

    void divide(std::size_t l, std::size_t r, std::int64_t d)
    {
        check_range(l, r);
        if (d <= 0)
        {
            throw std::invalid_argument("RangeAssignDivideSum: nonpositive divisor");
        }
        if (l != r && d != 1)
        {
            const auto divisor = static_cast<Value>(d);
            if (r - l == size() && nodes_[1].same())
            {
                fill(1, size(), nodes_[1].state / divisor);
            }
            else
            {
                update<true>(1, raw_, l, r, divisor);
            }
        }
    }

    std::int64_t sum(std::size_t l, std::size_t r) const
    {
        check_range(l, r);
        if (l == r)
        {
            return 0;
        }
        const auto result = r - l == size() ? nodes_[1].sum : read(l, r);
        if (result == kTooLarge)
        {
            throw std::overflow_error("RangeAssignDivideSum: sum exceeds int64_t");
        }
        return static_cast<std::int64_t>(result);
    }

    std::int64_t get(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("RangeAssignDivideSum: invalid index");
        }
#endif
        return static_cast<std::int64_t>(read(i, i + 1));
    }

    std::vector<std::int64_t> values() const
    {
        std::vector<std::int64_t> out(size());
        if (!empty())
        {
            collect(1, raw_, out);
        }
        return out;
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
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n{}, q{};
    verify_in >> n >> q;
    std::vector<std::int64_t> values(n);
    for (auto &x : values)
    {
        verify_in >> x;
    }
    sirkit::RangeAssignDivideSum ranges(values);
    for (std::size_t i = 0; i < q; ++i)
    {
        int type{};
        std::size_t l{}, r{};
        verify_in >> type >> l >> r;
        --l;
        if (type == 3)
        {
            verify_out << ranges.sum(l, r) << '\n';
        }
        else
        {
            std::int64_t x{};
            verify_in >> x;
            if (type == 1)
            {
                ranges.divide(l, r, x);
            }
            else
            {
                ranges.assign(l, r, x);
            }
        }
    }
}
