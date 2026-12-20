// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Knuth_Interval_DP.cpp
// 参考（円環へ適用する方法）: https://atcoder.jp/contests/awc0100/editorial/21322
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/knuth_interval_dp.md
//
// API一覧
// KnuthIntervalDP(n,cost)/KnuthIntervalDP(n,max_length,cost): 長さ2以上の区間DPをKnuth最適化で構築。
// D(l,r)=cost(l,r)+min_{l<k<r}(D(l,k)+D(k,r))。長さ0,1は0。costの単調性・四辺形不等式は文書参照。
// 添字は0始まり半開、0<=l<=r<=nかつr-l<=max_length。省略時の最大区間長はn。
// size()/max_length(): 列長/最大区間長、O(1)。get(l,r): 最小費用。split(l,r): 最適な分割の最大k、長さ0,1はnullopt。各O(1)。
// 構築O(n*max_length+1)時間・領域（costがO(1)の場合）。費用と途中の和はint64_tに収まること。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_KNUTH_INTERVAL_DP_DEFINED
#define SIRKIT_KNUTH_INTERVAL_DP_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::int64_t KnuthIntervalCostSum(std::int64_t left, std::int64_t right)
{
    const auto sum = static_cast<std::int64_t>(static_cast<std::uint64_t>(left) + static_cast<std::uint64_t>(right));
#ifndef SKIP_RUNTIME_CHECKS
    // 和の符号が両方の加数と異なる場合だけ、符号付き加算の範囲を超える。
    if (((sum ^ left) & (sum ^ right)) < 0)
    {
        throw std::overflow_error("KnuthIntervalDP: cost overflow");
    }
#endif
    return sum;
}
} // namespace reinsirk::detail

class KnuthIntervalDP
{
    using Value = std::int64_t;
    struct State
    {
        Value value;
        int split;
        // resize時の一括ゼロ埋めを省く。各層は全要素を書き終えてから参照する。
        State() noexcept {}
        State(Value v, int k) noexcept : value(v), split(k) {}
    };

    std::vector<State> states_;
    int size_ = 0;
    int limit_ = 0;

    static std::uint64_t total_states(int size, int limit) noexcept
    {
        if (limit < 2)
        {
            return 0;
        }
        // 長さ2からlimitまでの区間数は等差数列。長さ0,1は保存しない。
        const auto n = static_cast<std::uint64_t>(size);
        const auto m = static_cast<std::uint64_t>(limit);
        return (m - 1) * (2 * n - m) / 2;
    }

    static std::size_t storage_size(int size, int limit)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (size < 0 || limit < 0 || limit > size)
        {
            throw std::invalid_argument("KnuthIntervalDP: invalid lengths");
        }
#endif
        const auto states = total_states(size, limit);
        if (states > std::vector<State>().max_size())
        {
            throw std::length_error("KnuthIntervalDP: too many states");
        }
        return static_cast<std::size_t>(states);
    }

    [[nodiscard]] std::size_t index(int left, int right) const noexcept
    {
        return static_cast<std::size_t>(total_states(size_, right - left - 1)) + static_cast<std::size_t>(left);
    }

    [[nodiscard]] Value value_unchecked(int left, int right) const noexcept
    {
        return right - left < 2 ? 0 : states_[index(left, right)].value;
    }

    void check_range([[maybe_unused]] int left, [[maybe_unused]] int right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > size_ || right - left > limit_)
        {
            throw std::out_of_range("KnuthIntervalDP: invalid interval");
        }
#endif
    }

public:
    template <typename Cost>
    KnuthIntervalDP(int size, Cost cost)
        : KnuthIntervalDP(size, size, std::move(cost))
    {
    }

    template <typename Cost>
    KnuthIntervalDP(int size, int max_length, Cost cost)
        : states_(storage_size(size, max_length)), size_(size), limit_(max_length)
    {
        if (limit_ < 2)
        {
            return;
        }

        auto *output = states_.data();
        for (int left = 0; left <= size_ - 2; ++left)
        {
            const int right = left + 2;
            const Value interval_cost = std::invoke(cost, left, right);
            *output++ = {interval_cost, left + 1};
        }
        if (limit_ == 2)
        {
            return;
        }
        // 長さ1の層は構築時だけ用意し、両端の分割も同じ式で参照する。
        const std::vector<State> units(static_cast<std::size_t>(size_), State{0, 0});
        std::vector<const State *> starts(static_cast<std::size_t>(limit_) + 1);
        starts[1] = units.data();
        starts[2] = states_.data();
        for (std::int64_t length = 3; length <= limit_; ++length)
        {
            const int span = static_cast<int>(length);
            const auto previous = starts[static_cast<std::size_t>(span - 1)];
            starts[static_cast<std::size_t>(span)] = output;
            int first = previous[0].split;
            for (int left = 0; left <= size_ - span; ++left)
            {
                const int right = left + span;
                const int last = previous[left + 1].split;
                const auto sum = [&](int middle)
                {
                    const Value a = starts[static_cast<std::size_t>(middle - left)][left].value;
                    const Value b = starts[static_cast<std::size_t>(right - middle)][middle].value;
                    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::KnuthIntervalCostSum(a, b);
                };
                Value best = sum(first);
                int split = first;
                for (int middle = first + 1; middle <= last; ++middle)
                {
                    const Value candidate = sum(middle);
                    split = candidate <= best ? middle : split;
                    best = candidate <= best ? candidate : best;
                }
                const Value interval_cost = std::invoke(cost, left, right);
                *output++ = {/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::KnuthIntervalCostSum(best, interval_cost), split};
                // 前層の同じ分割点が、隣の区間では探索の下限になる。
                first = last;
            }
        }
    }

    KnuthIntervalDP(const KnuthIntervalDP &) = default;
    KnuthIntervalDP &operator=(const KnuthIntervalDP &) = default;

    KnuthIntervalDP(KnuthIntervalDP &&other) noexcept
        : states_(std::move(other.states_)), size_(std::exchange(other.size_, 0)), limit_(std::exchange(other.limit_, 0))
    {
    }

    KnuthIntervalDP &operator=(KnuthIntervalDP &&other) noexcept
    {
        if (this != &other)
        {
            states_ = std::move(other.states_);
            size_ = std::exchange(other.size_, 0);
            limit_ = std::exchange(other.limit_, 0);
        }
        return *this;
    }

    [[nodiscard]] int size() const noexcept
    {
        return size_;
    }

    [[nodiscard]] int max_length() const noexcept
    {
        return limit_;
    }

    [[nodiscard]] Value get(int left, int right) const
    {
        check_range(left, right);
        return value_unchecked(left, right);
    }

    [[nodiscard]] std::optional<int> split(int left, int right) const
    {
        check_range(left, right);
        if (right - left < 2)
        {
            return std::nullopt;
        }
        return states_[index(left, right)].split;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
