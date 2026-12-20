// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Prefix_Sum.cpp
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

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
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
