#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>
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