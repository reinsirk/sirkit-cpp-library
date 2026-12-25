#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: fa9eb880897a9da7da020ab0a943787b28f0a859098883f68b4caf1f58527a6f
// Verify: https://atcoder.jp/contests/abc123/tasks/abc123_d
// Submission: https://atcoder.jp/contests/abc123/submissions/81631082

// Library: Algorithm/Top_K_Cartesian_Sums.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（部分集合の末尾の変更）: https://chaoxu.prof/posts/2017-04-20-list-the-smallest-k-subset-sums.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/top_k_cartesian_sums.md
//
// API一覧
// top_k_cartesian_sums(groups,k,order): 各組から1個ずつ選んだ和を先頭からk個返す。空の組があれば空列。
// top_k_subset_sums(values,k,order): 空集合を含む部分集合の和を先頭からk個返す。負数と0も可。
// orderはCartesianSumOrder::largest（既定、大きい順）かsmallest（小さい順）。同値も添字で区別。
// k=0なら空列。k通り未満なら全件。組が0個または要素が0個のとき、k>0なら空の選び方の和{0}。
// 入出力はint64_t。返す和が範囲外ならoverflow_error。総要素数S、返す個数rで最悪O(S+r+1)時間、O(r+1)追加領域。
//
// [同梱の基数選択]
// radix_select(values,rank): 昇順で0始まりのrank番目の値をoptionalで返す。重複を含み、範囲外はnullopt。
// valuesはbool以外の64ビット以下の整数を連続して格納する配列。入力は変更しない。
// 固定幅の整数で最悪O(n+1)時間、O(n+1)追加領域。
//
// [同梱の基数ヒープ]
// RadixHeap<Key,Value>(lower_bound=0): 空の単調最小キュー。Keyはbool以外の64ビット以下の符号なし整数型。
// Valueは非送出でムーブ構築できる型。キーの幅をWとしてO(W)。
// emplace(key,args...): keyに対応する値を構築して追加する。key>=lower_bound()が必要。償却O(1)。
// top(): 最小キーの要素をconst参照で返す。下限を変えない。走査するバケットの大きさをbとしてO(1+b)。
// pop(): 最小キーの要素を取り出し、下限をそのキーへ進める。挿入件数あたり償却O(W)、最悪O(W+b)。
// lower_bound()/size()/empty(): 挿入できる最小キー・要素数・空判定。O(1)。
// clear(lower_bound=0): 全要素を除き、下限を指定値に戻す。容量は再利用。O(W+n)。
// swap(other): キューを交換する。O(W)。同じキーの取り出し順は未規定。
// top/popは非空が前提。入力検査有効時に空ならout_of_range、下限未満の追加はinvalid_argument。
// topの参照は追加、削除、交換で無効になり得る。最大要素数をMとして領域O(W(M+1))。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <cstdint>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIX_SELECT_DEFINED
#define SIRKIT_RADIX_SELECT_DEFINED
namespace detail {
// Try the rank of the merge of two monotone streams. The streams can be
// adjacent halves or parity classes. Sample checks only reject predictions.
template <class T>
std::optional<T> radix_merge_candidate(std::span<const T> a, std::size_t rank, std::size_t step)
{
    const auto n = a.size(), m = n / 2 + n % 2;
    const auto offset = step == 1 ? m : 1;
    const bool reverse_x = a[0] > a[step * (m - 1)];
    const bool reverse_y = a[offset] > a[offset + step * (n - m - 1)];
    auto x = [&](std::size_t i) { return a[step * (reverse_x ? m - 1 - i : i)]; };
    auto y = [&](std::size_t i) { return a[offset + step * (reverse_y ? n - m - 1 - i : i)]; };
    for (std::size_t i = 0; i < 4; ++i)
    {
        const auto dx = (m - 1) / 4, dy = (n - m - 1) / 4;
        if (x(i * dx) > x((i + 1) * dx) || y(i * dy) > y((i + 1) * dy))
            return std::nullopt;
    }
    // Partition the first rank items between the two streams. Bounds hold
    // even for unsorted data. The caller verifies the candidate in one scan.
    std::size_t lo = rank > n - m ? rank - (n - m) : 0;
    std::size_t hi = std::min(m, rank);
    while (lo < hi)
    {
        const auto mid = lo + (hi - lo) / 2;
        if (x(mid) < y(rank - mid - 1)) lo = mid + 1;
        else hi = mid;
    }
    if (lo == m) return y(rank - lo);
    if (rank - lo == n - m) return x(lo);
    return std::min(x(lo), y(rank - lo));
}

// Keep two candidates per lane, including equal keys. Independent lanes
// allow vectorization without a target-specific instruction set.
template <bool Largest, class T>
T radix_second(std::span<const T> values)
{
    constexpr auto sentinel = Largest ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max();
    const auto better = [](T a, T b) { return Largest ? std::max(a, b) : std::min(a, b); };
    const auto worse = [](T a, T b) { return Largest ? std::min(a, b) : std::max(a, b); };
    constexpr std::size_t lanes = 16;
    std::array<T, lanes> first, second;
    first.fill(sentinel);
    second.fill(sentinel);
    std::size_t i = 0;
    for (; i + lanes <= values.size(); i += lanes)
        for (std::size_t j = 0; j < lanes; ++j)
        {
            const T x = values[i + j];
            second[j] = better(second[j], worse(x, first[j]));
            first[j] = better(x, first[j]);
        }
    T a = sentinel, b = sentinel;
    auto take = [&](T x) {
        b = better(b, worse(a, x));
        a = better(a, x);
    };
    for (T x : first) take(x);
    for (T x : second) b = better(b, x);
    for (; i < values.size(); ++i) take(values[i]);
    return b;
}

template <class T>
std::optional<T> radix_verified_candidate(std::span<const T> values, std::size_t rank)
{
    const auto n = values.size();
    if (rank == 0)
    {
        T low = values.front();
        for (T x : values) low = std::min(low, x);
        return low;
    }
    if (rank == n - 1)
    {
        T high = values.front();
        for (T x : values) high = std::max(high, x);
        return high;
    }
    const T a = values.front(), b = values[n / 2], c = values.back();
    if (a == b && b == c && std::ranges::all_of(values, [=](T x) { return x == a; }))
        return a;
    if (rank == 1) return radix_second<false>(values);
    if (rank == n - 2) return radix_second<true>(values);
    T pivot = values[a > c ? n - 1 - rank : rank];
    if (!(pivot == b && b == values[n / 4]))
    {
        auto guess = radix_merge_candidate(values, rank, 1);
        if (!guess) guess = radix_merge_candidate(values, rank, 2);
        if (!guess) return std::nullopt;
        pivot = *guess;
    }
    std::size_t below = 0, above = 0;
    for (T x : values)
    {
        below += x < pivot;
        above += x > pivot;
    }
    if (below <= rank && above < n - rank) return pivot;
    return std::nullopt;
}

template <class T>
T radix_select_value(std::span<const T> values, std::size_t rank)
{
    using U = std::make_unsigned_t<T>;
    constexpr std::size_t cutoff = 64;
    if (values.size() > cutoff)
    {
        if (auto result = radix_verified_candidate(values, rank)) return *result;
    }
    std::unique_ptr<T[]> buffer;
    while (values.size() > cutoff)
    {
        T low = values.front(), high = low;
        for (T x : values)
        {
            low = std::min(low, x);
            high = std::max(high, x);
        }
        if (low == high || rank == 0) return low;
        if (rank == values.size() - 1) return high;

        // Unsigned differences preserve order even across the signed endpoints.
        const U width = U(U(high) - U(low));
        if (width == 1)
        {
            const auto smaller = std::size_t(std::count(values.begin(), values.end(), low));
            return rank < smaller ? low : high;
        }
        const int shift = std::max(0, int(std::bit_width(width)) - 8);
        auto digit = [=](T x) { return unsigned(U(U(x) - U(low)) >> shift); };
        std::array<std::size_t, 256> counts{};
        // Independent counters avoid a single dependency chain on repeated digits.
        std::array<std::size_t, 256> odd{}, even2{}, odd2{};
        std::size_t i = 0;
        for (; i + 3 < values.size(); i += 4)
        {
            ++counts[digit(values[i])];
            ++odd[digit(values[i + 1])];
            ++even2[digit(values[i + 2])];
            ++odd2[digit(values[i + 3])];
        }
        for (; i < values.size(); ++i) ++counts[digit(values[i])];
        for (unsigned j = 0; j < 256; ++j) counts[j] += odd[j] + even2[j] + odd2[j];
        unsigned bucket = 0;
        while (rank >= counts[bucket])
        {
            rank -= counts[bucket];
            ++bucket;
        }
        if (shift == 0) return T(U(U(low) + U(bucket)));

        // Keep only the selected bucket. Later passes compact it in place.
        // One extra slot permits a tentative write after the final match.
        if (!buffer) buffer = std::make_unique_for_overwrite<T[]>(counts[bucket] + 1);
        std::size_t used = 0;
        if (counts[bucket] > values.size() / 32)
        {
            for (T x : values)
            {
                buffer[used] = x;
                used += digit(x) == bucket;
            }
        }
        else
        {
            for (T x : values)
            {
                if (digit(x) == bucket) buffer[used++] = x;
            }
        }
        values = {buffer.get(), used};
    }
    std::array<T, cutoff> tail{};
    std::copy(values.begin(), values.end(), tail.begin());
    std::nth_element(tail.begin(), tail.begin() + rank, tail.begin() + values.size());
    return tail[rank];
}
} // namespace detail

template <class R>
    requires std::ranges::contiguous_range<const R> && std::ranges::sized_range<const R> &&
             std::integral<std::ranges::range_value_t<const R>> &&
             (!std::same_as<std::ranges::range_value_t<const R>, bool>) &&
             (std::numeric_limits<std::make_unsigned_t<std::ranges::range_value_t<const R>>>::digits <= 64)
[[nodiscard]] auto radix_select(const R &values, std::size_t rank)
    -> std::optional<std::ranges::range_value_t<const R>>
{
    using T = std::ranges::range_value_t<const R>;
    if (rank >= std::ranges::size(values)) return std::nullopt;
    return detail::radix_select_value<T>(std::span<const T>(values), rank);
}
#endif

#ifndef SIRKIT_RADIX_HEAP_DEFINED
#define SIRKIT_RADIX_HEAP_DEFINED

template <std::unsigned_integral Key, class Value>
    requires(!std::same_as<Key, bool> && std::numeric_limits<Key>::digits <= 64 &&
             std::is_nothrow_move_constructible_v<Value>)
class RadixHeap
{
public:
    using value_type = std::pair<Key, Value>;

    explicit RadixHeap(Key lower_bound = 0) noexcept : lower_bound_(lower_bound)
    {
    }

    RadixHeap(const RadixHeap &) = default;

    RadixHeap(RadixHeap &&other) noexcept
    {
        swap(other);
    }

    RadixHeap &operator=(RadixHeap other) noexcept
    {
        swap(other);
        return *this;
    }

    template <class... Args>
    void emplace(Key key, Args &&...args)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (key < lower_bound_)
        {
            throw std::invalid_argument("RadixHeap: key is below the lower bound");
        }
#endif
        const auto index = Bucket(key, lower_bound_);
        buckets_[index].emplace_back(std::piecewise_construct, std::forward_as_tuple(key),
                                     std::forward_as_tuple(std::forward<Args>(args)...));
        MarkOccupied(index);
        ++size_;
    }

    [[nodiscard]] const value_type &top() const
    {
        RequireNonempty();
        if (!buckets_[0].empty())
        {
            return buckets_[0].back();
        }
        const auto &bucket = buckets_[FirstOutsideLowerBound()];
        return bucket[MinIndex(bucket)];
    }

    [[nodiscard]] value_type pop()
    {
        RequireNonempty();
        if (buckets_[0].empty())
        {
            const auto index = FirstOutsideLowerBound();
            auto &source = buckets_[index];
            if (source.size() == 1)
            {
                value_type result = std::move(source.back());
                source.pop_back();
                lower_bound_ = result.first;
                occupied_ &= occupied_ - 1;
                --size_;
                return result;
            }
            Refill(index);
        }
        auto &bucket = buckets_[0];
        value_type result = std::move(bucket.back());
        bucket.pop_back();
        --size_;
        return result;
    }

    [[nodiscard]] Key lower_bound() const noexcept
    {
        return lower_bound_;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return size_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size_ == 0;
    }

    void clear(Key lower_bound = 0) noexcept
    {
        for (auto &bucket : buckets_)
        {
            bucket.clear();
        }
        lower_bound_ = lower_bound;
        occupied_ = 0;
        size_ = 0;
    }

    void swap(RadixHeap &other) noexcept
    {
        buckets_.swap(other.buckets_);
        std::swap(lower_bound_, other.lower_bound_);
        std::swap(occupied_, other.occupied_);
        std::swap(size_, other.size_);
    }

private:
    static constexpr std::size_t kBucketCount = std::numeric_limits<Key>::digits + 1;

    [[nodiscard]] static std::size_t Bucket(Key key, Key lower_bound) noexcept
    {
        return static_cast<std::size_t>(std::bit_width(static_cast<std::uint64_t>(key) ^
                                                       static_cast<std::uint64_t>(lower_bound)));
    }

    void MarkOccupied(std::size_t index) noexcept
    {
        if (index != 0)
        {
            occupied_ |= std::uint64_t{1} << (index - 1);
        }
    }

    [[nodiscard]] std::size_t FirstOutsideLowerBound() const noexcept
    {
        return static_cast<std::size_t>(std::countr_zero(occupied_)) + 1;
    }

    [[nodiscard]] static std::size_t MinIndex(const std::vector<value_type> &bucket) noexcept
    {
        std::size_t best = 0;
        for (std::size_t index = 1; index < bucket.size(); ++index)
        {
            if (bucket[index].first < bucket[best].first)
            {
                best = index;
            }
        }
        return best;
    }

    void RequireNonempty() const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (empty())
        {
            throw std::out_of_range("RadixHeap: empty queue");
        }
#endif
    }

    void Refill(std::size_t index)
    {
        auto &source = buckets_[index];
        Key next_bound = source.front().first;
        Key largest = next_bound;
        for (const auto &item : source)
        {
            next_bound = std::min(next_bound, item.first);
            largest = std::max(largest, item.first);
        }
        if (next_bound == largest)
        {
            buckets_[0].swap(source);
        }
        else
        {
            Redistribute(index, next_bound);
            source.clear();
        }
        lower_bound_ = next_bound;
        occupied_ &= ~(std::uint64_t{1} << (index - 1));
    }

    void Redistribute(std::size_t index, Key next_bound)
    {
        auto &source = buckets_[index];
        if constexpr (std::is_trivially_copyable_v<Value> && std::is_copy_constructible_v<Value>)
        {
            // 下位バケットはすべて空。コピー中は元を残し、確保失敗時は追加分だけ戻す。
            const auto old_mask = occupied_;
            try
            {
                for (const auto &item : source)
                {
                    const auto target = Bucket(item.first, next_bound);
                    buckets_[target].push_back(item);
                    MarkOccupied(target);
                }
            }
            catch (...)
            {
                for (std::size_t i = 0; i < index; ++i)
                {
                    buckets_[i].clear();
                }
                occupied_ = old_mask;
                throw;
            }
        }
        else
        {
            // ムーブ専用の値も、移動を始める前に全バケットの容量を確保する。
            std::array<std::size_t, kBucketCount> sizes{};
            for (const auto &item : source)
            {
                ++sizes[Bucket(item.first, next_bound)];
            }
            for (std::size_t target = 0; target < index; ++target)
            {
                buckets_[target].reserve(sizes[target]);
            }
            for (auto &item : source)
            {
                const auto target = Bucket(item.first, next_bound);
                buckets_[target].push_back(std::move(item));
                MarkOccupied(target);
            }
        }
    }

    std::array<std::vector<value_type>, kBucketCount> buckets_;
    Key lower_bound_ = 0;
    std::uint64_t occupied_ = 0;
    std::size_t size_ = 0;
};

#endif

#ifndef SIRKIT_TOP_K_CARTESIAN_SUMS_DEFINED
#define SIRKIT_TOP_K_CARTESIAN_SUMS_DEFINED

enum class CartesianSumOrder
{
    largest,
    smallest
};

namespace detail
{
// Add the sign extension and carry separately. Cancellation is allowed until
// every group has contributed its best value.
struct CartesianTotal
{
    std::uint64_t high = 0, low = 0;

    void add(std::int64_t value) noexcept
    {
        const auto before = low;
        low += static_cast<std::uint64_t>(value);
        high += low < before;
        high -= value < 0;
    }

    std::int64_t value() const
    {
        const auto x = std::bit_cast<std::int64_t>(low);
        if (high != (x < 0 ? UINT64_MAX : 0))
        {
            throw std::overflow_error("Cartesian sum exceeds int64_t");
        }
        return x;
    }
};

struct CartesianChoice
{
    std::uint64_t loss;
    std::size_t row;
};

template <class T, class Cost>
void cartesian_sort(std::vector<T> &a, Cost cost)
{
    const auto less = [&](T x, T y)
    {
        return cost(x) < cost(y);
    };
    if (std::is_sorted(a.begin(), a.end(), less))
    {
        return;
    }
    if (std::is_sorted(a.rbegin(), a.rend(), less))
    {
        std::reverse(a.begin(), a.end());
        return;
    }
    if (a.size() <= 384)
    {
        std::sort(a.begin(), a.end(), less);
        return;
    }
    std::uint64_t vary = 0;
    for (auto x : a)
    {
        vary |= (cost(x) ^ cost(a.front()));
    }
    std::vector<T> tmp(a.size());
    for (int shift = 0; vary; vary >>= 8, shift += 8)
    {
        if (!(vary & 255))
        {
            continue;
        }
        auto digit = [&](T v)
        {
            return (cost(v) >> shift) & 255;
        };
        std::array<std::size_t, 256> start{};
        for (auto x : a)
        {
            ++start[digit(x)];
        }
        std::size_t pos = 0;
        for (auto &s : start)
        {
            const auto size = s;
            s = pos;
            pos += size;
        }
        for (auto x : a)
        {
            tmp[start[digit(x)]++] = x;
        }
        a.swap(tmp);
    }
}

// All comparisons use the distance from the best sum. Only distances up
// to maximum() can produce a representable result.
template <bool Largest>
struct CartesianScale
{
    std::uint64_t start;

    std::uint64_t maximum() const
    {
        return (Largest ? start : ~start) ^ (std::uint64_t{1} << 63);
    }

    std::uint64_t loss(std::int64_t x) const
    {
        return Largest ? start - x : x - start;
    }

    std::int64_t value(std::uint64_t loss) const
    {
        return std::bit_cast<std::int64_t>(Largest ? start - loss : start + loss);
    }
};

struct CartesianOptions
{
    std::size_t need; // Number of results in addition to the best one.
    std::vector<CartesianChoice> choices;
    std::optional<std::uint64_t> cutoff;

    void discard(std::uint64_t limit)
    {
        cutoff = limit;
        std::erase_if(choices,
                      [=](CartesianChoice x)
                      {
                          return x.loss >= limit;
                      });
    }

    // Each alternative alone gives a different tuple. Once the buffer is
    // full, discard even ties at the boundary. The final step restores them.
    void trim()
    {
        std::vector<std::uint64_t> costs;
        costs.reserve(choices.size());
        for (auto x : choices)
        {
            costs.push_back(x.loss);
        }
        discard(*radix_select(costs, need - 1));
    }

    void add(std::size_t row, std::uint64_t loss)
    {
        if (cutoff && loss >= *cutoff)
        {
            return;
        }
        choices.push_back({loss, row});
        if (choices.size() >= 128 && choices.size() / 2 >= need)
        {
            trim();
        }
    }

    template <bool Largest>
    void collect(std::size_t row, const std::vector<std::int64_t> &group, std::int64_t best)
    {
        constexpr int block = 16;
        const auto n = group.size();
        if (choices.empty())
        {
            choices.reserve(std::min(n, need + 1));
        }
        const CartesianScale<Largest> scale{static_cast<std::uint64_t>(best)};
        auto scan = [&](auto first, auto last)
        {
            bool skip = true;
            auto visit = [&](std::int64_t x)
            {
                if (skip && x == best)
                {
                    skip = false;
                    return;
                }
                add(row, scale.loss(x));
            };
            while (last - first >= block)
            {
                // A vectorizable test for a whole block outside the cutoff.
                if (cutoff)
                {
                    bool any = false;
                    for (int i = 0; i < block; ++i)
                    {
                        any |= scale.loss(first[i]) < *cutoff;
                    }
                    if (!any)
                    {
                        first += block;
                        continue;
                    }
                }
                for (int i = 0; i < block; ++i)
                {
                    visit(*first++);
                }
            }
            while (first != last)
            {
                visit(*first++);
            }
        };
        // Choose only the order of the scan. The trend often survives
        // rotations, adjacent swaps and isolated outliers.
        std::ptrdiff_t trend = 0;
        if (n / 2 > need)
        {
            for (std::size_t i = block; i < n; ++i)
            {
                trend += (group[i] > group[i - block]) - (group[i] < group[i - block]);
            }
        }
        if (Largest ? trend > 0 : trend < 0)
        {
            scan(group.rbegin(), group.rend());
        }
        else
        {
            scan(group.begin(), group.end());
        }
    }

    std::size_t row_end(std::size_t i) const
    {
        auto j = i + 1;
        while (j < choices.size() && choices[j].row == choices[i].row)
        {
            ++j;
        }
        return j;
    }

    // At level b, allow every alternative costing less than 2^b. Multiply
    // the numbers of choices by dividing k-1 instead, to avoid overflow.
    void restrict_losses()
    {
        if (choices.size() < 256 || choices.front().row == choices.back().row)
        {
            return;
        }
        std::array<std::size_t, 65> left{};
        left.fill(need);
        std::array<std::uint64_t, 65> total{};
        std::optional<std::uint64_t> limit;
        for (std::size_t i = 0, j; i < choices.size(); i = j)
        {
            j = row_end(i);
            if (j - i < 64)
            {
                continue;
            }
            std::array<std::size_t, 65> freq{};
            for (auto x = i; x < j; ++x)
            {
                ++freq[std::bit_width(choices[x].loss)];
            }
            std::size_t count = 1;
            std::uint64_t cap = 0;
            for (std::size_t b = 0; b < freq.size(); ++b)
            {
                count += freq[b];
                if (b && freq[b])
                {
                    cap = UINT64_MAX >> (64 - b);
                }
                // Ignoring a group fixes it at its best value.
                if (!left[b] || cap > UINT64_MAX - total[b])
                {
                    continue;
                }
                total[b] += cap;
                left[b] /= count;
                if (!left[b])
                {
                    limit = std::min(limit.value_or(UINT64_MAX), total[b]);
                }
            }
        }
        if (limit && *limit < cutoff.value_or(UINT64_MAX))
        {
            discard(*limit);
        }
    }

    std::size_t small_product() const
    {
        const auto limit = 8 * std::min(need + 1, SIZE_MAX / 8);
        std::size_t size = 1;
        for (std::size_t i = 0, j; i < choices.size(); i = j)
        {
            j = row_end(i);
            const auto ways = j - i + 1;
            if (size > limit / ways)
            {
                return 0;
            }
            size *= ways;
        }
        return size;
    }

    // When there are only a few merges beyond the initial doubling phase,
    // merge sorted losses directly. j never overtakes i.
    std::vector<std::uint64_t> merge_pairs(std::uint64_t bound)
    {
        std::vector<std::uint64_t> a{0}, b;
        a.reserve(need + 1);
        b.reserve(need + 1);
        cartesian_sort(choices,
                       [](auto x)
                       {
                           return x.loss;
                       });
        for (auto x : choices)
        {
            if (x.loss > bound || (a.size() > need && x.loss >= a.back()))
            {
                break;
            }
            b.clear();
            std::size_t i = 0, j = 0;
            while (i < a.size() && b.size() <= need)
            {
                if (a[i] - a[j] <= x.loss)
                {
                    b.push_back(a[i++]);
                }
                else
                {
                    b.push_back(a[j++] + x.loss);
                }
            }
            while (j < a.size() && b.size() <= need && a[j] <= bound - x.loss)
            {
                b.push_back(a[j++] + x.loss);
            }
            a.swap(b);
        }
        return a;
    }

    // With only O(k) tuples, expand each prefix once per alternative.
    template <bool Largest>
    void expand(std::vector<std::int64_t> &result, CartesianScale<Largest> scale)
    {
        const auto bound = std::min(scale.maximum(), cutoff.value_or(UINT64_MAX));
        result.push_back(scale.value(0));
        for (std::size_t i = 0; i < choices.size();)
        {
            const auto prev = result.size();
            const auto end = row_end(i);
            for (; i < end; ++i)
            {
                const auto w = choices[i].loss;
                if (w > bound)
                {
                    continue;
                }
                for (std::size_t j = 0; j < prev; ++j)
                {
                    const auto old = scale.loss(result[j]);
                    if (old <= bound - w)
                    {
                        result.push_back(scale.value(old + w));
                    }
                }
            }
        }
        if (result.size() > need + 1)
        {
            const auto kth = *radix_select(result, Largest ? result.size() - need - 1 : need);
            std::erase_if(result,
                          [&](auto x)
                          {
                              return Largest ? x <= kth : x >= kth;
                          });
            cutoff = scale.loss(kth);
        }
        cartesian_sort(result,
                       [&](auto value)
                       {
                           return scale.loss(value);
                       });
    }

    template <bool Largest>
    void enumerate(std::vector<std::int64_t> &result, CartesianScale<Largest> scale)
    {
        result.push_back(scale.value(0));
        auto &a = choices;
        std::size_t rows = 0;
        for (std::size_t i = 0; i < a.size(); ++rows)
        {
            const auto end = row_end(i);
            while (i < end)
            {
                a[i++].row = rows;
            }
        }
        cartesian_sort(a,
                       [](auto x)
                       {
                           return x.loss;
                       });
        if (a.size() >= need)
        {
            cutoff = a[need - 1].loss;
            while (!a.empty() && a.back().loss >= *cutoff)
            {
                a.pop_back();
            }
        }
        const auto n = a.size();
        struct Row
        {
            std::size_t first, next;
        };
        std::vector<Row> links(rows + 1, {n, n});
        std::vector<std::size_t> same(n);
        for (std::size_t i = n; i-- > 0;)
        {
            same[i] = std::exchange(links[a[i].row].first, i);
        }
        // Order the rows by their cheapest remaining alternative.
        std::size_t last = rows;
        for (std::size_t i = 0; i < n; ++i)
        {
            if (links[a[i].row].first == i)
            {
                links[last].next = i;
                last = a[i].row;
            }
        }
        RadixHeap<std::uint64_t, std::size_t> heap;
        const auto bound = std::min(scale.maximum(), cutoff.value_or(UINT64_MAX));
        auto push = [&](std::uint64_t base, std::size_t i)
        {
            if (i < n && a[i].loss <= bound - base)
            {
                heap.emplace(base + a[i].loss, i);
            }
        };
        push(0, 0);
        while (!heap.empty())
        {
            auto [loss, i] = heap.pop();
            result.push_back(scale.value(loss));
            if (result.size() > need)
            {
                return;
            }
            const auto base = loss - a[i].loss;
            const auto [first, next] = links[a[i].row];
            push(base, same[i]); // Advance within the last changed row.
            push(loss, next);    // Append the next row.
            if (first == i)
            {
                push(base, next); // Replace the last row.
            }
        }
    }

    template <bool Largest>
    std::vector<std::int64_t> output(std::int64_t best)
    {
        const CartesianScale<Largest> scale{static_cast<std::uint64_t>(best)};
        if (choices.size() / 2 >= need)
        {
            trim();
        }
        restrict_losses();
        const auto product = small_product();
        std::vector<std::int64_t> result;
        result.reserve(std::max(need + 1, product));
        const auto same_row = [](auto x, auto y)
        {
            return x.row == y.row;
        };
        if (choices.size() > 1 && choices.size() <= static_cast<std::size_t>(std::bit_width(need)) + 8 &&
            std::adjacent_find(choices.begin(), choices.end(), same_row) == choices.end())
        {
            const auto bound = std::min(scale.maximum(), cutoff.value_or(UINT64_MAX));
            for (auto x : merge_pairs(bound))
            {
                result.push_back(scale.value(x));
            }
        }
        else if (product)
        {
            expand(result, scale);
        }
        else
        {
            enumerate(result, scale);
        }
        if (result.size() <= need)
        {
            if (!cutoff || *cutoff > scale.maximum())
            {
                throw std::overflow_error("Cartesian sum exceeds int64_t");
            }
            result.resize(need + 1, scale.value(*cutoff));
        }
        return result;
    }
};

template <bool Largest, bool Subsets, class Range>
std::vector<std::int64_t> top_cartesian(const Range &groups, std::size_t k)
{
    if (!k)
    {
        return {};
    }
    std::size_t count = k;
    if constexpr (Subsets)
    {
        if (groups.size() < static_cast<std::size_t>(std::bit_width(k)))
        {
            count = std::size_t{1} << groups.size();
        }
    }
    else
    {
        count = 1;
        for (const auto &g : groups)
        {
            if (g.empty())
            {
                return {};
            }
            if (count < k)
            {
                count = count > k / g.size() ? k : count * g.size();
            }
        }
    }
    // Repeated optimal values alone can supply all requested answers.
    auto remaining = count - 1;
    CartesianTotal total;
    CartesianOptions options{count - 1, {}, {}};
    std::size_t row = 0;
    for (auto &group : groups)
    {
        if constexpr (Subsets)
        {
            if (Largest ? group > 0 : group < 0)
            {
                total.add(group);
            }
            const auto u = static_cast<std::uint64_t>(group);
            if (!group)
            {
                remaining /= 2;
            }
            if (remaining)
            {
                options.add(row, group < 0 ? -u : u);
            }
        }
        else
        {
            auto best = group.front();
            for (auto x : group)
            {
                best = Largest ? std::max(best, x) : std::min(best, x);
            }
            total.add(best);
            if (remaining && group.size() > 1)
            {
                const auto times = static_cast<std::size_t>(std::count(group.begin(), group.end(), best));
                if (times > 1)
                {
                    remaining /= times;
                }
                if (remaining)
                {
                    options.collect<Largest>(row, group, best);
                }
            }
        }
        ++row;
    }
    if (!remaining)
    {
        return std::vector<std::int64_t>(count, total.value());
    }
    return options.output<Largest>(total.value());
}
}

inline std::vector<std::int64_t> top_k_cartesian_sums(std::span<const std::vector<std::int64_t>> groups,
                                                      std::size_t k,
                                                      CartesianSumOrder order = CartesianSumOrder::largest)
{
    if (order == CartesianSumOrder::largest)
    {
        return detail::top_cartesian<true, false>(groups, k);
    }
    return detail::top_cartesian<false, false>(groups, k);
}

inline std::vector<std::int64_t> top_k_subset_sums(std::span<const std::int64_t> values, std::size_t k,
                                                   CartesianSumOrder order = CartesianSumOrder::largest)
{
    if (order == CartesianSumOrder::largest)
    {
        return detail::top_cartesian<true, true>(values, k);
    }
    return detail::top_cartesian<false, true>(values, k);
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
#include <cstdint>
#include <vector>

int main()
{
    std::size_t x{}, y{}, z{}, k{};
    verify_in >> x >> y >> z >> k;
    std::vector<std::vector<std::int64_t>> groups(3);
    groups[0].resize(x);
    groups[1].resize(y);
    groups[2].resize(z);
    for (auto &group : groups)
    {
        for (auto &score : group)
        {
            verify_in >> score;
        }
    }
    for (const auto score : sirkit::top_k_cartesian_sums(groups, k))
    {
        verify_out << score << '\n';
    }
}
