#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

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
