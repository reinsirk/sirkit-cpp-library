#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 993046f6e78986bc35f762550c1186e64e9bed125a9e4679fe028425fa879cbd
// Verify: https://atcoder.jp/contests/aalc001/tasks/aalc001_n
// Submission: https://atcoder.jp/contests/aalc001/submissions/81752598

// Library: DataStructure/Range_Add_Weighted_Minimum.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_add_weighted_minimum.md
// 参考（Verify問題）: https://atcoder.jp/contests/aalc001/tasks/aalc001_n
//
// API一覧
// RangeAddWeightedMinimum<T=int64_t,Weight=uint64_t>(values,weights)/(weights): 値と重みの列、または値がすべて 0 の列から構築。
// std::vector から要素型を推論できる。要素数 n は INT_MAX 以下。構築・コピーは O(n+1) 時間・領域。移動元は空。
// add(l,r,delta): 0 始まりの半開区間 [l,r) の値に delta を足す。重みは固定。O(log(n+2))。
// minimum(l,r)/all_minimum(): 区間/全体の最小値 value と、その値を取る要素の重みの和 weight を返す。
// 空なら std::nullopt。区間は O(log(n+2))、全体は O(1)。size(): 要素数。O(1)。
// T は符号付き整数型。更新後の各値と照会で返す重みの和がそれぞれの型に収まること。重みは添字順に加える。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ADD_WEIGHTED_MINIMUM_DEFINED
#define SIRKIT_RANGE_ADD_WEIGHTED_MINIMUM_DEFINED
namespace detail
{
template <std::size_t PairSize>
inline std::size_t WeightedMinimumCapacity(std::size_t n, std::size_t limit)
{
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()) || n > limit)
    {
        throw std::length_error("RangeAddWeightedMinimum: size");
    }
    // 確保を 64 バイト単位に近づけ、ページ境界の直前で繰り返し確保する負担を軽くする。余分は 64 バイト未満。
    const auto spare = (64 - n * PairSize % 64) % 64;
    return n + std::min(limit - n, spare / PairSize);
}
}

template <std::signed_integral T = std::int64_t, class Weight = std::uint64_t>
class RangeAddWeightedMinimum
{
public:
    struct Minimum
    {
        T value;
        Weight weight;
    };

    RangeAddWeightedMinimum(std::span<const T> values, std::span<const Weight> weights)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (values.size() != weights.size())
        {
            throw std::invalid_argument("RangeAddWeightedMinimum: value and weight counts");
        }
#endif
        Build(values, weights);
    }

    explicit RangeAddWeightedMinimum(std::span<const Weight> weights)
    {
        Build({}, weights);
    }

    RangeAddWeightedMinimum(const RangeAddWeightedMinimum &) = default;
    RangeAddWeightedMinimum(RangeAddWeightedMinimum &&other) noexcept
        : base_(other.base_), pending_(other.pending_), upper_(other.upper_), nodes_(std::move(other.nodes_))
    {
        other.nodes_.clear();
    }

    RangeAddWeightedMinimum &operator=(RangeAddWeightedMinimum other) noexcept
    {
        base_ = other.base_;
        upper_ = other.upper_;
        pending_ = other.pending_;
        nodes_.swap(other.nodes_);
        return *this;
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(nodes_.size());
    }

    void add(int first, int last, T delta)
    {
        Check(first, last);
        if (first == last || delta == 0)
        {
            return;
        }
        Update(first, last, delta);
    }

    [[nodiscard]] std::optional<Minimum> minimum(int first, int last)
    {
        Check(first, last);
        if (first == last)
        {
            return std::nullopt;
        }
        if (first == 0 && last == size())
        {
            return all_minimum();
        }
        return Query(first, last);
    }

    [[nodiscard]] std::optional<Minimum> all_minimum()
    {
        if (nodes_.empty())
        {
            return std::nullopt;
        }
        const auto &root = nodes_.back();
        return Minimum{Decode(root.keys[1]), root.weights[1].value};
    }

private:
    using Index = std::size_t;
    using Unsigned = std::make_unsigned_t<T>;
    // 兄弟の最小値を同じ基準で記録し、大小関係と差を保つ。別の組では基準が違うことがある。
    struct Node
    {
        Unsigned key;
        Weight weight;
    };

    // コピーだけを提供する重み型でも集計結果で上書きできるようにする。
    struct Stored
    {
        Weight value;
    };

    // 兄弟のキーを並べてから重みを置くと、整数型の幅が違っても隙間ができにくい。
    struct Pair
    {
        Unsigned keys[2];
        Stored weights[2];
    };

    Index base_ = 1;
    // 自身のキーと子のキーの最小値が異なる内部節点の個数。
    Index pending_ = 0;
    // 上半分の段に遅延がない間は、照会を下半分の段から始める。
    Index upper_ = 0;
    std::vector<Pair> nodes_;

    int SplitDepth() const
    {
        return std::bit_width(base_) / 2;
    }

    void Track(Index p, int difference)
    {
        pending_ += difference;
        upper_ += p < (Index{1} << SplitDepth()) ? difference : 0;
    }

    void Check(int first, int last) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (first < 0 || first > last || last > size())
        {
            throw std::out_of_range("RangeAddWeightedMinimum: range");
        }
#else
        (void)first;
        (void)last;
#endif
    }

    // 末尾から節点番号を付けると、葉から順に追加できる。重みの既定値は不要。
    Pair &Children(Index i)
    {
        return nodes_[nodes_.size() - 1 - i];
    }

    static T Decode(Unsigned value)
    {
        return static_cast<T>(value + static_cast<Unsigned>(std::numeric_limits<T>::min()));
    }

    Unsigned &Key(Index p)
    {
        return Children(p / 2).keys[p & 1];
    }

    const Weight &WeightAt(Index p)
    {
        return Children(p / 2).weights[p & 1].value;
    }

    // 最下段より一つ上の葉は、最下段の仮想的な 2 区画に対応させる。
    std::pair<Index, Index> Leaves(int first, int last) const
    {
        const auto limit = nodes_.size() * 2;
        auto l = base_ + static_cast<Index>(first);
        auto r = base_ + static_cast<Index>(last);
        if (r > limit)
        {
            r += r - limit;
            if (l > limit)
            {
                l += l - limit;
            }
        }
        return {l, r};
    }

    struct Cover
    {
        Index left, right, ancestor;
    };

    // 左端から右へ、右端から左へ、それぞれ区間に収まる最大の節点を選ぶ。
    Cover Parts(std::pair<Index, Index> bounds) const
    {
        auto [l, r] = bounds;
        // 末尾の 0 の個数だけ上がれるが、幅が r-l を超えない段までに限る。
        const auto levels = static_cast<int>(std::bit_width(r - l)) - 1;
        // l と r-1 の上位で共通するビットを取り出すと両端の最小共通祖先になる。
        return {l >> std::min(levels, std::countr_zero(l)), (r >> std::min(levels, std::countr_zero(r))) - 1,
                l >> std::bit_width(l ^ (r - 1))};
    }

    static constexpr bool kInteger = std::integral<Weight> && !std::same_as<Weight, bool>;

    // 整数の重みなら、選んだ側だけを残すマスクで分岐を省ける。
    static Weight Select(Weight weight, bool take)
        requires kInteger
    {
        return static_cast<Weight>(weight & static_cast<Weight>(-take));
    }

    static Weight Winner(Unsigned a, const Weight &left, Unsigned b, const Weight &right)
    {
        if constexpr (kInteger)
        {
            using U = std::make_unsigned_t<Weight>;
            const auto x = static_cast<U>(Select(left, a <= b));
            const auto y = static_cast<U>(Select(right, b <= a));
            return static_cast<Weight>(x + y);
        }
        else
        {
            if (a == b)
            {
                return static_cast<Weight>(left + right);
            }
            return a < b ? left : right;
        }
    }

    static Weight Winner(const Pair &pair)
    {
        return Winner(pair.keys[0], pair.weights[0].value, pair.keys[1], pair.weights[1].value);
    }

    void Build(std::span<const T> values, std::span<const Weight> weights)
    {
        const auto n = weights.size();
        nodes_.reserve(detail::WeightedMinimumCapacity<sizeof(Pair)>(n, nodes_.max_size()));
        if (!n)
        {
            return;
        }
        base_ = std::bit_ceil(n);
        // 符号付きの最小値が 0 になるようにずらす。大小関係は変わらない。
        constexpr auto bias = static_cast<Unsigned>(std::numeric_limits<T>::min());
        const auto read = [&](Index p)
        {
            if (p >= n)
            {
                const auto i = p >= base_ ? p - base_ : p + n - base_;
                return Node{static_cast<Unsigned>(static_cast<Unsigned>(values.empty() ? T{} : values[i]) - bias), weights[i]};
            }
            auto &a = nodes_[n - 1 - p];
            const auto value = std::min(a.keys[0], a.keys[1]);
            return Node{value, Winner(a)};
        };
        for (auto p = n; --p;)
        {
            const auto l = read(2 * p), r = read(2 * p + 1);
            nodes_.push_back({{l.key, r.key}, {{l.weight}, {r.weight}}});
        }
        // 根を節点 1 とし、同じ組の節点 0 は使わない。
        const auto root = read(1);
        nodes_.push_back({{0, root.key}, {{root.weight}, {root.weight}}});
    }

    // 親の最小値と左右の子の小さい方との差が、子へまだ反映していない増分。
    void Shift(Index p, Unsigned delta)
    {
        auto &a = Key(p);
        const auto before = a;
        a += delta;
        if (p < nodes_.size())
        {
            const auto &child = Children(p);
            const auto v = std::min(child.keys[0], child.keys[1]);
            Track(p, (before == v) - (a == v));
        }
    }

    Unsigned PendingAdd(Index p)
    {
        const auto &child = Children(p);
        return static_cast<Unsigned>(Key(p) - std::min(child.keys[0], child.keys[1]));
    }

    void Push(Index p)
    {
        const auto delta = PendingAdd(p);
        if (delta)
        {
            Track(p, -1);
            Shift(2 * p, delta);
            Shift(2 * p + 1, delta);
        }
    }

    void Flush(Cover cover)
    {
        // 両端の経路上にある親だけを上から処理する。共通部分は左側で一度だけ通る。
        const auto [l, r, root] = cover;
        const auto skip = upper_ ? 0 : SplitDepth();
        for (int k = std::bit_width(l) - 1 - skip; k > 0; --k)
        {
            Push(l >> k);
        }
        for (int k = std::bit_width(r) - 1 - std::max(skip, static_cast<int>(std::bit_width(root))); k > 0; --k)
        {
            Push(r >> k);
        }
    }

    // 左右の最小値の変化から、親の最小値の変化を求める。
    // 元の基準で足せないときだけ、更新前の小さいキーと変化量の小さい方を両方から引く。
    // このとき新しいキーは非負で、一方が 0 なら他方は更新後の最小値同士の差になる。
    // 両方とも正なら、更新前の最小値同士の差と変化量同士の差なので、いずれも Unsigned に収まる。
    T Join(Index parent, T left, T right)
    {
        const auto &a = Children(parent);
        if (left == right)
        {
            // 変化量が同じなら、兄弟の差は変わらない。重みの和だけを更新する。
            Children(parent / 2).weights[parent & 1] = {Winner(a)};
            return left;
        }
        const auto old = std::min(a.keys[0], a.keys[1]);
        const auto wraps = [](Unsigned key, T delta)
        {
            const auto updated = static_cast<Unsigned>(key + static_cast<Unsigned>(delta));
            return (updated < key) != (delta < 0);
        };
        Unsigned offset = 0;
        if (wraps(a.keys[0], left) || wraps(a.keys[1], right))
        {
            offset = static_cast<Unsigned>(old + static_cast<Unsigned>(std::min(left, right)));
        }
        Shift(2 * parent, static_cast<Unsigned>(static_cast<Unsigned>(left) - offset));
        Shift(2 * parent + 1, static_cast<Unsigned>(static_cast<Unsigned>(right) - offset));
        const auto next = std::min(a.keys[0], a.keys[1]);
        const auto before = Key(parent);
        Track(parent, (old == before) - (next == before));
        Children(parent / 2).weights[parent & 1] = {Winner(a)};
        // 親の変化量は左右の変化量の間にある。符号なしの途中結果を最後に T に戻す。
        return static_cast<T>(next + offset - old);
    }

    // p の兄弟が左なら left、右なら right を足して親へ進む。
    T Ascend(Index p, T here, T left, T right)
    {
        return Join(p / 2, p & 1 ? left : here, p & 1 ? here : right);
    }

    void Update(int first, int last, T delta)
    {
        if (first != 0 || last != size())
        {
            auto [l, r, root] = Parts(Leaves(first, last));
            if (last - first == 1 && !pending_)
            {
                // 遅延がない状態での一点加算なら、すべてのキーを根と同じ基準に保てる。
                Key(l) += static_cast<Unsigned>(delta);
                for (auto p = l / 2; p; p /= 2)
                {
                    const auto &a = Children(p);
                    Key(p) = std::min(a.keys[0], a.keys[1]);
                    Children(p / 2).weights[p & 1] = {Winner(a)};
                }
                return;
            }
            if (l != r)
            {
                auto left = delta, right = delta;
                for (; l / 2 != root; l /= 2)
                {
                    left = Ascend(l, left, T{}, delta);
                }
                for (; r / 2 != root; r /= 2)
                {
                    right = Ascend(r, right, delta, T{});
                }
                delta = Join(root, left, right);
                l = root;
            }
            for (; l > 1; l /= 2)
            {
                delta = Ascend(l, delta, T{}, T{});
            }
        }
        Shift(1, static_cast<Unsigned>(delta));
    }

    Minimum Query(int first, int last)
    {
        auto [l, r] = Leaves(first, last);
        if (pending_)
        {
            const auto cover = Parts({l, r});
            if (cover.left == cover.right)
            {
                // 一つの節点で表せる区間は、祖先の未反映分を合計すれば済む。
                auto key = Key(cover.left);
                const auto stop = upper_ ? Index{1} : Index{1} << SplitDepth();
                for (auto p = cover.left / 2; p >= stop; p /= 2)
                {
                    key += PendingAdd(p);
                }
                return {Decode(key), WeightAt(cover.left)};
            }
            Flush(cover);
        }
        // 部分区間を左から順に集計する。重みの加算には可換性を仮定しない。
        const auto next = [&]()
        {
            const auto k = std::min(std::countr_zero(l), static_cast<int>(std::bit_width(r - l)) - 1);
            const auto p = l >> k;
            l += Index{1} << k;
            return p;
        };
        const auto one = next();
        Node best{Key(one), WeightAt(one)};
        while (l < r)
        {
            const auto p = next();
            const auto other = Key(p);
            best = {std::min(best.key, other), Winner(best.key, best.weight, other, WeightAt(p))};
        }
        return {Decode(best.key), best.weight};
    }
};

template <std::signed_integral T, class Weight, class ValuesAllocator, class WeightsAllocator>
RangeAddWeightedMinimum(const std::vector<T, ValuesAllocator> &, const std::vector<Weight, WeightsAllocator> &)
    -> RangeAddWeightedMinimum<T, Weight>;

template <class Weight, class Allocator>
explicit RangeAddWeightedMinimum(const std::vector<Weight, Allocator> &)
    -> RangeAddWeightedMinimum<std::int64_t, Weight>;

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
#include <cstdint>
#include <numeric>
#include <vector>

struct Event
{
    int row, left, right, delta;
};

int main()
{
    int n{}, q{};
    verify_in >> n >> q;
    std::vector<Event> events;
    events.reserve(2 * q);
    for (int i = 0; i < q; ++i)
    {
        int top{}, left{}, bottom{}, right{};
        verify_in >> top >> left >> bottom >> right;
        events.push_back({top - 1, left - 1, right, 1});
        events.push_back({bottom, left - 1, right, -1});
    }
    std::ranges::sort(events, {}, &Event::row);
    std::vector<std::uint64_t> weights(n);
    std::iota(weights.begin(), weights.end(), std::uint64_t{1});
    sirkit::RangeAddWeightedMinimum<int> data(weights);
    auto event = events.cbegin();
    constexpr std::uint64_t kMod = 998244353;
    std::uint64_t answer = 0;
    for (int row = 0; row < n; ++row)
    {
        for (; event != events.cend() && event->row == row; ++event)
        {
            data.add(event->left, event->right, event->delta);
        }
        const auto result = data.all_minimum().value();
        if (result.value == 0)
        {
            answer = (answer + (row + 1) * result.weight) % kMod;
        }
    }
    verify_out << answer << '\n';
}
