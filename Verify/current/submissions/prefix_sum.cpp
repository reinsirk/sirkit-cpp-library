#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: e79bc4d537bd8b225efd25997d7ac880de80d400335e4f77891911b0f4ece568
// Verify: https://judge.yosupo.jp/problem/static_range_sum
// Submission: https://judge.yosupo.jp/submission/426740

// Library: Algorithm/Prefix_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://nyaannyaan.github.io/library/data-structure-2d/2d-cumulative-sum.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prefix_sum.md
//
// API一覧
// PrefixSum: std::vectorを渡して要素型を推論できる。
// PrefixSum<T>(values={}): 長さNの配列から累積和を作る。時間・領域O(N)。空配列も可。
// PrefixSum<T>(n,value_at): i=0..n-1の順にvalue_at(i)を1回ずつ呼んで構築。O(n)領域。
// size(): 元の配列の要素数。O(1)。
// prefix(r): [0,r)の和。0<=r<=size()。O(1)。
// sum(l,r): [l,r)の和。0<=l<=r<=size()。O(1)。空区間の和は0。
// T{}は加法の単位元。累積和と差をTで表せること。
// 範囲外の問い合わせはstd::out_of_range。SKIP_RUNTIME_CHECKSで範囲検査を省く。
//
// [同梱の多次元累積和・いもす法]
// CumulativeSum2D<T>(h,w) / CumulativeSum3D<T>(h,w,d): 各軸の長さを指定。
// CumulativeSumND<T,D>(shape): D次元版（D>=1）。Index=std::array<std::size_t,D>。
// shape・point・left・rightには長さDの整数vectorも使用可。各値はsize_tに収まる非負整数。
// 検査有効時はvectorの長さ違いにstd::invalid_argument。
// add(point,value): 1点に加算。O(D)。
// build(): 加算がすべて済んでから一度だけ実行。各軸で累積和を取る。O(DM)。
// query(left,right): 点加算後の半開領域の和。O(2^D)。
// imos(left,right,value=1): 構築前に半開領域へ一括加算。O(2^D)。
// imos_get(point): 構築後の1点の値。O(D)。
// 2次元・3次元では座標を並べて渡せる。例 query(i1,j1,i2,j2)。
// 0始まり。点は各軸で0以上・長さ未満。領域は0<=left[d]<=right[d]<=shape()[d]。
// shape(): 各軸の長さ。O(1)。Mは各軸の長さ+1の積。初期化O(M+D)、領域O(M+D)。
// 長さ0の軸があれば初期化O(D)、build O(1)、保存領域O(D)。空領域の和はT{}。
// T{}は加法の単位元。加算・減算の中間結果をTで表現できること。
// 検査有効時は容量超過にstd::length_error、範囲外にstd::out_of_range、操作順違反にstd::logic_error。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PREFIX_SUM_ND_DEFINED
#define SIRKIT_PREFIX_SUM_ND_DEFINED

template <class T, std::size_t Dimensions>
class CumulativeSumND
{
    static_assert(Dimensions > 0);

public:
    using Index = std::array<std::size_t, Dimensions>;

    explicit CumulativeSumND(const Index &shape) : shape_(shape)
    {
        if (std::ranges::find(shape_, std::size_t{0}) != shape_.end())
        {
            return;
        }
        std::size_t cells = 1;
        for (std::size_t axis = Dimensions; axis > 0; --axis)
        {
            const std::size_t length = shape_[axis - 1];
#ifndef SKIP_RUNTIME_CHECKS
            if (length >= data_.max_size() / cells)
            {
                throw std::length_error("CumulativeSumND: padded capacity");
            }
#endif
            strides_[axis - 1] = cells;
            cells *= length + 1;
        }
        data_.resize(cells);
    }

    template <std::integral I>
    explicit CumulativeSumND(const std::vector<I> &shape) : CumulativeSumND(to_index(shape))
    {
    }

    explicit CumulativeSumND(std::size_t h, std::size_t w)
        requires(Dimensions == 2)
        : CumulativeSumND(Index{h, w})
    {
    }

    explicit CumulativeSumND(std::size_t h, std::size_t w, std::size_t d)
        requires(Dimensions == 3)
        : CumulativeSumND(Index{h, w, d})
    {
    }

    void add(const Index &point, const T &value)
    {
        check_build(false);
        T &cell = data_[point_index(point)];
        cell = cell + value;
    }

    template <std::integral I>
    void add(const std::vector<I> &point, const T &value)
    {
        add(to_index(point), value);
    }

    void add(std::size_t i, std::size_t j, const T &value)
        requires(Dimensions == 2)
    {
        add({i, j}, value);
    }

    void add(std::size_t i, std::size_t j, std::size_t k, const T &value)
        requires(Dimensions == 3)
    {
        add({i, j, k}, value);
    }

    void build()
    {
        check_build(false);
        const std::size_t cells = data_.size();
        if (cells != 0)
        {
            // 座標0の面は常に加法の単位元。最初の実データに足す必要はない。
            for (std::size_t axis = 0; axis + 1 < Dimensions; ++axis)
            {
                if (shape_[axis] == 1)
                {
                    continue;
                }
                const std::size_t step = strides_[axis];
                const std::size_t width = step * (shape_[axis] + 1);
                for (std::size_t start = 0; start < cells; start += width)
                {
                    for (std::size_t pos = start + 2 * step; pos < start + width; ++pos)
                    {
                        data_[pos] = data_[pos] + data_[pos - step];
                    }
                }
            }
            // 最後の軸は連続しているので、直前の累積値をそのまま引き継ぐ。
            const std::size_t width = shape_.back() + 1;
            for (std::size_t start = 0; start < cells && width > 2; start += width)
            {
                for (std::size_t pos = start + 2; pos < start + width; ++pos)
                {
                    data_[pos] = data_[pos] + data_[pos - 1];
                }
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        built_ = true;
#endif
    }

    T query(const Index &left, const Index &right) const
    {
        check_build(true);
        check_box(left, right);
        return data_.empty() ? T{} : box_sum<0>(left, right, 0);
    }

    template <std::integral L, std::integral R>
    T query(const std::vector<L> &left, const std::vector<R> &right) const
    {
        return query(to_index(left), to_index(right));
    }

    template <std::integral L>
    T query(const std::vector<L> &left, const Index &right) const
    {
        return query(to_index(left), right);
    }

    template <std::integral R>
    T query(const Index &left, const std::vector<R> &right) const
    {
        return query(left, to_index(right));
    }

    T query(std::size_t i1, std::size_t j1, std::size_t i2, std::size_t j2) const
        requires(Dimensions == 2)
    {
        return query({i1, j1}, {i2, j2});
    }

    T query(std::size_t i1, std::size_t j1, std::size_t k1,
            std::size_t i2, std::size_t j2, std::size_t k2) const
        requires(Dimensions == 3)
    {
        return query({i1, j1, k1}, {i2, j2, k2});
    }

    void imos(const Index &left, const Index &right, const T &value = T{1})
    {
        check_build(false);
        check_box(left, right);
        for (std::size_t axis = 0; axis < Dimensions; ++axis)
        {
            if (left[axis] == right[axis])
            {
                return;
            }
        }
        add_corners<0, false>(left, right, 0, value);
    }

    template <std::integral L, std::integral R>
    void imos(const std::vector<L> &left, const std::vector<R> &right, const T &value = T{1})
    {
        imos(to_index(left), to_index(right), value);
    }

    template <std::integral L>
    void imos(const std::vector<L> &left, const Index &right, const T &value = T{1})
    {
        imos(to_index(left), right, value);
    }

    template <std::integral R>
    void imos(const Index &left, const std::vector<R> &right, const T &value = T{1})
    {
        imos(left, to_index(right), value);
    }

    void imos(std::size_t i1, std::size_t j1, std::size_t i2, std::size_t j2, const T &value = T{1})
        requires(Dimensions == 2)
    {
        imos({i1, j1}, {i2, j2}, value);
    }

    void imos(std::size_t i1, std::size_t j1, std::size_t k1,
              std::size_t i2, std::size_t j2, std::size_t k2, const T &value = T{1})
        requires(Dimensions == 3)
    {
        imos({i1, j1, k1}, {i2, j2, k2}, value);
    }

    T imos_get(const Index &point) const
    {
        check_build(true);
        return data_[point_index(point)];
    }

    template <std::integral I>
    T imos_get(const std::vector<I> &point) const
    {
        return imos_get(to_index(point));
    }

    T imos_get(std::size_t i, std::size_t j) const
        requires(Dimensions == 2)
    {
        return imos_get({i, j});
    }

    T imos_get(std::size_t i, std::size_t j, std::size_t k) const
        requires(Dimensions == 3)
    {
        return imos_get({i, j, k});
    }

    const Index &shape() const noexcept
    {
        return shape_;
    }

private:
    template <std::integral I>
    static Index to_index(const std::vector<I> &values)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (values.size() != Dimensions)
        {
            throw std::invalid_argument("CumulativeSumND: dimension mismatch");
        }
#endif
        Index index;
        for (std::size_t axis = 0; axis < Dimensions; ++axis)
        {
            const I value = values[axis];
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr (std::signed_integral<I>)
            {
                if (value < 0)
                {
                    throw std::out_of_range("CumulativeSumND: negative coordinate");
                }
            }
            if constexpr (std::numeric_limits<I>::digits > std::numeric_limits<std::size_t>::digits)
            {
                if (value > std::numeric_limits<std::size_t>::max())
                {
                    throw std::out_of_range("CumulativeSumND: coordinate overflow");
                }
            }
#endif
            index[axis] = static_cast<std::size_t>(value);
        }
        return index;
    }

    void check_build([[maybe_unused]] bool expected) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (built_ != expected)
        {
            throw std::logic_error("CumulativeSumND: operation order");
        }
#endif
    }

    void check_box([[maybe_unused]] const Index &left, [[maybe_unused]] const Index &right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        for (std::size_t axis = 0; axis < Dimensions; ++axis)
        {
            if (left[axis] > right[axis] || right[axis] > shape_[axis])
            {
                throw std::out_of_range("CumulativeSumND: range");
            }
        }
#endif
    }

    std::size_t point_index(const Index &point) const
    {
        std::size_t pos = 0;
        for (std::size_t axis = 0; axis < Dimensions; ++axis)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (point[axis] >= shape_[axis])
            {
                throw std::out_of_range("CumulativeSumND: point");
            }
#endif
            pos += (point[axis] + 1) * strides_[axis];
        }
        return pos;
    }

    template <std::size_t Axis, bool Subtract>
    void add_corners(const Index &left, const Index &right, std::size_t start, const T &value)
    {
        if constexpr (Axis == Dimensions)
        {
            T &cell = data_[start];
            if constexpr (Subtract)
            {
                cell = cell - value;
            }
            else
            {
                cell = cell + value;
            }
        }
        else
        {
            const std::size_t step = strides_[Axis];
            add_corners<Axis + 1, Subtract>(left, right, start + (left[Axis] + 1) * step, value);
            // 軸の末尾の差分は配列内のどの点にも影響しない。
            if (right[Axis] < shape_[Axis])
            {
                add_corners<Axis + 1, !Subtract>(left, right, start + (right[Axis] + 1) * step, value);
            }
        }
    }

    template <std::size_t Axis>
    T box_sum(const Index &left, const Index &right, std::size_t start) const
    {
        if constexpr (Axis == Dimensions)
        {
            return data_[start];
        }
        else
        {
            const std::size_t step = strides_[Axis];
            return box_sum<Axis + 1>(left, right, start + right[Axis] * step) -
                   box_sum<Axis + 1>(left, right, start + left[Axis] * step);
        }
    }

    Index shape_;
    Index strides_{};
    std::vector<T> data_;
#ifndef SKIP_RUNTIME_CHECKS
    bool built_ = false;
#endif
};

template <class T>
using CumulativeSum2D = CumulativeSumND<T, 2>;

template <class T>
using CumulativeSum3D = CumulativeSumND<T, 3>;

#endif

#ifndef SIRKIT_PREFIX_SUM_DEFINED
#define SIRKIT_PREFIX_SUM_DEFINED

template <class T>
class PrefixSum
{
public:
    explicit PrefixSum(std::span<const T> values = {})
        : PrefixSum(values.size(), [values](std::size_t i) -> const T & { return values[i]; })
    {
    }

    template <class ValueAt>
    PrefixSum(std::size_t n, ValueAt value_at)
    {
        if (n == 0) return;
        if (n >= sums_.max_size()) throw std::length_error("PrefixSum: size");
        // S[0] も保持し、左右どちらの端点もそのまま添字にする。
        sums_.reserve(n + 1);
        T total{};
        sums_.push_back(total);
        for (std::size_t i = 0; i < n; ++i)
        {
            total = total + value_at(i);
            sums_.push_back(total);
        }
    }

    std::size_t size() const noexcept
    {
        return sums_.empty() ? 0 : sums_.size() - 1;
    }

    T prefix(std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (right > size())
        {
            throw std::out_of_range("PrefixSum: prefix end");
        }
#endif
        return prefix_unchecked(right);
    }

    T sum(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("PrefixSum: range");
        }
#endif
        return prefix_unchecked(right) - prefix_unchecked(left);
    }

private:
    T prefix_unchecked(std::size_t right) const
    {
        return sums_.empty() ? T{} : sums_[right];
    }

    std::vector<T> sums_;
};

template <class T, class Allocator>
PrefixSum(const std::vector<T, Allocator> &)
    -> PrefixSum<T>;

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_decimal_input.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

// 空白区切りの10桁以内の非負整数。入力の末尾には空白がなくてもよい。
class VerifyUnsignedDecimalInput
{
    static constexpr std::size_t capacity = 1 << 17;
    unsigned char buffer_[capacity + 11];
    std::size_t pos_ = 0, end_ = 0;

    void refill()
    {
        if (pos_ > end_) throw std::runtime_error("missing integer");
        end_ -= pos_;
        std::memmove(buffer_, buffer_ + pos_, end_);
        pos_ = 0;
        end_ += std::fread(buffer_ + end_, 1, capacity - end_, stdin);
        std::memset(buffer_ + end_, 0, 11);
    }

public:
    // AtMostEightDigits は8桁以下と保証できる欄だけで指定する。
    template <bool AtMostEightDigits = false>
    std::uint32_t next()
    {
        for (;;)
        {
            if (pos_ + 11 > end_) refill();
            if (pos_ == end_) throw std::runtime_error("missing integer");
            if (buffer_[pos_] > ' ') break;
            ++pos_;
        }
        const auto *p = buffer_ + pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, p, 8);
            // 数字はビット4が立ち、空白・改行・タブ・番兵では立たない。
            const unsigned len = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            word <<= ((8 - len) * 8) & 63;
            word &= 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
            p += len;
        }
        if constexpr (!AtMostEightDigits || std::endian::native != std::endian::little)
        {
            while (*p > ' ') value = value * 10 + (*p++ - '0');
        }
        pos_ = static_cast<std::size_t>(p - buffer_);
        ++pos_;
        return value;
    }
};
#endif

// Verify support: Verify/current/common/unsigned_decimal_output.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED

#include <charconv>
#include <cstdint>
#include <cstring>

// out から20バイト以上書けること。末尾の次の位置を返す。
inline char *verify_write_unsigned(char *out, std::uint64_t value)
{
    struct Digits
    {
        char table[10000][4];
        constexpr Digits()
        {
            for (unsigned i = 0; i < 10000; ++i)
            {
                unsigned x = i;
                for (int j = 3; j >= 0; --j)
                {
                    table[i][j] = static_cast<char>('0' + x % 10);
                    x /= 10;
                }
            }
        }
    };
    static constexpr Digits digits;
    // 9〜16桁では下8桁を一度に分離し、4桁ずつ転記する。
    if (value >= 100'000'000 && value < 10'000'000'000'000'000ULL)
    {
        const unsigned high = value / 100'000'000;
        const unsigned low = value % 100'000'000;
        if (high >= 10000)
        {
            out = std::to_chars(out, out + 4, high / 10000).ptr;
            std::memcpy(out, digits.table[high % 10000], 4);
            out += 4;
        }
        else out = std::to_chars(out, out + 4, high).ptr;
        std::memcpy(out, digits.table[low / 10000], 4);
        std::memcpy(out + 4, digits.table[low % 10000], 4);
        return out + 8;
    }
    return std::to_chars(out, out + 20, value).ptr;

}
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto n = input.next();
    const auto q = input.next();
    constexpr std::size_t batch = 4096;
    const PrefixSum<std::uint64_t> sums(n, [&](std::size_t) { return input.next(); });
    // Static Range Sum は全要素が非負で、総和は 5×10^14 以下。
    std::array<char, 21 * batch> buffer;
    for (std::size_t i = 0; i < q; )
    {
        const auto count = std::min(batch, q - i);
        std::array<std::uint32_t, 2 * batch> endpoints;
        for (std::size_t j = 0; j < 2 * count; ++j) endpoints[j] = input.next<true>();
        char *out = buffer.data();
        for (std::size_t j = 0; j < count; ++j)
        {
            const auto left = endpoints[2 * j];
            const auto right = endpoints[2 * j + 1];
            out = verify_write_unsigned(out, sums.sum(left, right));
            *out++ = '\n';
        }
        const auto bytes = static_cast<std::size_t>(out - buffer.data());
        if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return 1;
        i += count;
    }
}
