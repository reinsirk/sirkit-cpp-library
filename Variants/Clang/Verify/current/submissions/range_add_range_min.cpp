#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/range_add_range_min

// Library: DataStructure/Range_Add_Range_Min.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: DataStructure/Range_Add_Range_Min.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_add_range_min.md
//
// API一覧
// RangeAddRangeMin: std::vectorを渡して要素型を推論できる。
// RangeAddRangeMin<T>(n/values): n個の0または初期配列から構築。O(n)時間・領域。
// add(l,r,d): 半開区間[l,r)にdを加える。O(log(n+1))。
// minimum(l,r): 区間の最小値。空区間はnullopt。O(log(n+1))。
// all_minimum(): 全体の最小値、空ならnullopt。size(): 要素数。O(1)。
// 添字は0始まり。Tは符号付き整数、内部の最小値・保留中の加算・計算の中間値もTの範囲内であること。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ADD_RANGE_MIN_DEFINED
#define SIRKIT_RANGE_ADD_RANGE_MIN_DEFINED

template <std::signed_integral T = std::int64_t>
class RangeAddRangeMin
{
    struct Node
    {
        T minimum = 0;
        T added = 0;
    };

public:
    explicit RangeAddRangeMin(std::size_t n = 0) : nodes_(Allocate(n))
    {
        if (n && !std::has_single_bit(n))
        {
            boundary_.resize(n + 1);
            Map(1, 0, n, std::bit_floor(n));
            boundary_[n] = 4 * std::bit_floor(n);
        }
    }

    explicit RangeAddRangeMin(std::span<const T> values) : RangeAddRangeMin(values.size())
    {
        const auto n = size();
        const auto base = std::bit_floor(n);
        if (boundary_.empty())
        {
            for (std::size_t i = 0; i < n; ++i)
            {
                nodes_[n + i].minimum = values[i];
            }
        }
        else
        {
            std::size_t i = 0, child = 2 * base;
            for (auto p = base; p < 2 * base; ++p)
            {
                const auto first = values[i++];
                if (boundary_[i] & 1)
                {
                    const auto second = values[i++];
                    nodes_[child++].minimum = first;
                    nodes_[child++].minimum = second;
                    nodes_[p].minimum = std::min(first, second);
                }
                else
                {
                    nodes_[p].minimum = first;
                }
            }
        }
        for (auto i = base; i > 1;)
        {
            Pull(--i);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return nodes_.size() / 2;
    }

    void add(std::size_t left, std::size_t right, T value)
    {
        CheckRange(left, right);
        if (left == right)
        {
            return;
        }
        if (const auto top = Top(left, right))
        {
            Apply(top, value);
            if (top != 1)
            {
                Pull(1);
            }
            return;
        }
        auto [l, r, a, b] = Locate(left, right);
        if (l == r)
        {
            AddEndpoint(l, a ? a : b, value);
        }
        else
        {
            // 両端から、区間に収まる最大の部分木を選ぶ。既存の保留加算を子へ移さない。
            const auto height = static_cast<std::size_t>(std::bit_width(l ^ r) - 1);
            const auto u = a ? 0 : std::min<std::size_t>(height, std::countr_zero(l));
            const auto v = b ? 0 : std::min<std::size_t>(height, std::countr_one(r));
            l >>= u;
            r >>= v;
            AddEndpoint(l, a, value);
            AddEndpoint(r, b, value);
            // 左端が左の子なら右隣も区間内。右端では左右を逆にする。
            for (auto i = u; i < height; ++i)
            {
                Apply(l ^ 1, l & 1 ? 0 : value);
                l /= 2;
                Pull(l);
            }
            for (auto i = v; i < height; ++i)
            {
                Apply(r ^ 1, r & 1 ? value : 0);
                r /= 2;
                Pull(r);
            }
        }
        while (l > 1)
        {
            l /= 2;
            const auto old = nodes_[l].minimum;
            Pull(l);
            if (nodes_[l].minimum == old)
            {
                break;
            }
        }
    }

    [[nodiscard]] std::optional<T> minimum(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return std::nullopt;
        }
        if (const auto top = Top(left, right))
        {
            return top == 1 ? nodes_[1].minimum : nodes_[top].minimum + nodes_[1].added;
        }
        auto [l, r, a, b] = Locate(left, right);
        T x = a ? nodes_[l].added + nodes_[a].minimum : nodes_[l].minimum;
        T y = b ? nodes_[r].added + nodes_[b].minimum : nodes_[r].minimum;

        // 兄弟になるまで左右を別に集約し、共通の祖先の加算は一度だけ足す。
        while (l / 2 != r / 2)
        {
            x = l & 1 ? x : std::min(x, nodes_[l ^ 1].minimum);
            y = r & 1 ? std::min(y, nodes_[r ^ 1].minimum) : y;
            l /= 2;
            r /= 2;
            x += nodes_[l].added;
            y += nodes_[r].added;
        }
        x = l == r ? (b ? y : x) : std::min(x, y);
        while (l > 1)
        {
            l /= 2;
            x += nodes_[l].added;
        }
        return x;
    }

    [[nodiscard]] std::optional<T> all_minimum() const noexcept
    {
        return nodes_.empty() ? std::optional<T>{} : std::optional<T>{nodes_[1].minimum};
    }

private:
    std::vector<Node> nodes_;

    static std::vector<Node> Allocate(std::size_t size)
    {
        if (size > std::vector<Node>().max_size() / 2)
        {
            throw std::length_error("RangeAddRangeMin: too many elements");
        }
        return std::vector<Node>(2 * size);
    }

    void CheckRange([[maybe_unused]] std::size_t left, [[maybe_unused]] std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("RangeAddRangeMin: range");
        }
#endif
    }

    // base = bit_floor(n)。節点 [base, 2*base) は各1～2要素を持つ。
    // 節点pの左端を2p、2要素の間を2p+1と表す。nが2の冪なら表は不要。
    std::vector<std::size_t> boundary_;

    void Map(std::size_t p, std::size_t l, std::size_t r, std::size_t base)
    {
        if (p >= base)
        {
            boundary_[l] = 2 * p;
            if (l + 1 < r)
            {
                boundary_[l + 1] = 2 * p + 1;
            }
            return;
        }
        const auto m = l + (r - l) / 2;
        Map(2 * p, l, m, base);
        Map(2 * p + 1, m, r, base);
    }

    // 根とその直下は境界表を引かずに区間を特定できる。
    std::size_t Top(std::size_t left, std::size_t right) const
    {
        if (left == 0)
        {
            if (right == size())
            {
                return 1;
            }
            return right == size() / 2 ? 2 : 0;
        }
        return right == size() && left == size() / 2 ? 3 : 0;
    }

    struct Range
    {
        std::size_t l, r; // 両端の節点（両端を含む）
        std::size_t a, b; // 端で片方だけ使う子の番号。節点全体なら0。
    };

    Range Locate(std::size_t left, std::size_t right) const
    {
        auto l = size() + left, end = size() + right;
        if (!boundary_.empty())
        {
            const auto x = boundary_[left], y = boundary_[right];
            if ((x | y) & 1)
            {
                // 2要素の節点だけ、子を2*base以降に左から詰める。
                // 境界iより前の余分な要素数は i - (boundary_[i]/2 - base)。
                const auto offset = 4 * std::bit_floor(size());
                return {x / 2, (y - 1) / 2, x & 1 ? offset + 2 * left - x : 0,
                        y & 1 ? offset + 2 * right - y - 1 : 0};
            }
            l = x / 2;
            end = y / 2;
        }
        // 両端が同時にそろう段まで一度に上がる。
        const auto shift = std::countr_zero(l | end);
        return {l >> shift, (end - 1) >> shift, 0, 0};
    }

    void AddEndpoint(std::size_t p, std::size_t child, T value)
    {
        if (child == 0)
        {
            Apply(p, value);
            return;
        }
        nodes_[child].minimum += value;
        nodes_[p].minimum = nodes_[p].added + std::min(nodes_[child].minimum, nodes_[child ^ 1].minimum);
    }

    void Apply(std::size_t p, T value)
    {
        nodes_[p].minimum += value;
        nodes_[p].added += value;
    }

    void Pull(std::size_t p)
    {
        nodes_[p].minimum = nodes_[p].added + std::min(nodes_[2 * p].minimum, nodes_[2 * p + 1].minimum);
    }
};

template <std::signed_integral T, class Allocator>
RangeAddRangeMin(const std::vector<T, Allocator> &)
    -> RangeAddRangeMin<T>;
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
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<std::int64_t> values(n);
    for (auto &x : values)
    {
        verify_in >> x;
    }
    sirkit::RangeAddRangeMin<std::int64_t> minimum(values);
    for (int i = 0; i < q; ++i)
    {
        int type = 0, left = 0, right = 0;
        verify_in >> type >> left >> right;
        if (type == 0)
        {
            std::int64_t delta = 0;
            verify_in >> delta;
            minimum.add(left, right, delta);
        }
        else
        {
            verify_out << *minimum.minimum(left, right) << '\n';
        }
    }
}
