// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Floor_Quotients.cpp
// 参考（商の区間列挙）: https://nyaannyaan.github.io/library/math/enumerate-quotient.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_quotients.md
//
// API一覧
// for_each_floor_quotient(n,visit): 1<=i<=nでfloor(n/i)が一定の各閉区間をi昇順に列挙する。
// visit(first,last,quotient)を区間ごとに呼ぶ。nはuint64_t。O(sqrt(n+1))時間・O(1)追加領域。
// FloorQuotients(n): 相異なる商を昇順に列挙する準備。O(log(n+2))時間・O(1)領域。
// size(): 商の個数。consecutive_count(): 先頭の1からfloor(sqrt(n))までの個数。各O(1)。
// for_each(visit)/for_each(first,last,visit): 全商／0始まりの順位[first,last)の商を昇順に渡す。
// 0<=first<=last<=size()。検査時に範囲外ならout_of_range。空ならvisitを呼ばない。
// 列挙はコールバックを除いてO(列挙数+1)時間・O(1)追加領域。何度でも呼べる。
// enumerate_quotients(n): 相異なる商を昇順で返す。O(sqrt(n+1))時間・領域。
// n=0ではvisitを呼ばず、商の列は空。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FLOOR_QUOTIENTS_DEFINED
#define SIRKIT_FLOOR_QUOTIENTS_DEFINED

template <class Visit>
void for_each_floor_quotient(std::uint64_t n, Visit &&visit)
{
    for (std::uint64_t first = 1; first <= n;)
    {
        const auto quotient = n / first;
        const auto last = first <= quotient ? first : n / quotient;
        visit(first, last, quotient);
        if (last == n)
        {
            return;
        }
        first = last + 1;
    }
}

class FloorQuotients
{
  public:
    explicit FloorQuotients(std::uint64_t n) : n_(n)
    {
        // high は平方根より大きく、middle は常に 2^32 未満。
        std::uint64_t high = std::uint64_t{1} << ((std::bit_width(n) + 1) / 2);
        while (high - root_ > 1)
        {
            const auto middle = (root_ + high) / 2;
            if (middle * middle <= n)
            {
                root_ = middle;
            }
            else
            {
                high = middle;
            }
        }
        large_count_ = n / (root_ + 1);
    }

    std::uint64_t size() const { return root_ + large_count_; }
    std::uint64_t consecutive_count() const { return root_; }

    template <class Visit>
    void for_each(Visit &&visit) const
    {
        for_each(0, size(), visit);
    }

    template <class Visit>
    void for_each(std::uint64_t first, std::uint64_t last, Visit &&visit) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (first > last || last > size())
        {
            throw std::out_of_range("floor quotient ranks");
        }
#endif
        const auto prefix_end = std::min(last, root_);
        while (first < prefix_end)
        {
            ++first;
            visit(std::uint64_t{first});
        }
        if (first == last) return;

        auto divisor = size() - first;
        const auto stop = size() - last;
        if constexpr (std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::radix == 2
                      && std::numeric_limits<double>::digits == 53)
        {
            // For nonintegral n/d the gap to either adjacent integer is at least 1/d.
            // With n < 2^52, even directed rounding has error at most (n/d)*2^-52 < 1/d.
            if (n_ < (std::uint64_t{1} << 52))
            {
                constexpr int batch = 32;
                const auto integer_limit = std::max(stop, n_ >> 31);
                while (divisor >= integer_limit + batch)
                {
                    const auto top = static_cast<std::int32_t>(divisor);
                    std::int32_t quotients[batch];
                    for (int i = 0; i < batch; ++i)
                    {
                        quotients[i] = static_cast<std::int32_t>(static_cast<double>(n_) / (top - i));
                    }
                    for (const auto quotient : quotients) visit(static_cast<std::uint64_t>(quotient));
                    divisor -= batch;
                }
            }
        }
        for (; divisor > stop; --divisor)
        {
            visit(n_ / divisor);
        }
    }

  private:
    std::uint64_t n_;
    std::uint64_t root_ = 0;
    std::uint64_t large_count_;
};

inline std::vector<std::uint64_t> enumerate_quotients(std::uint64_t n)
{
    const FloorQuotients quotients(n);
    std::vector<std::uint64_t> result;
    result.reserve(quotients.size());
    quotients.for_each([&](auto q) { result.push_back(q); });
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
