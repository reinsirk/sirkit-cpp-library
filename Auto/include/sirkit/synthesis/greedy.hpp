// SPDX-License-Identifier: CC0-1.0
// Mathematical reference: W. E. Smith, Various Optimizers for Single-Stage Production (1956).
// https://doi.org/10.1002/nav.3800030106
#pragma once

#include "assurance.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace sirkit::synthesis {

template<std::size_t Features>
using GreedyItem = std::array<std::uint64_t, Features>;

namespace greedy_detail {

[[nodiscard]] constexpr std::strong_ordering compare_ratio(
    std::uint64_t a, std::uint64_t b, std::uint64_t c, std::uint64_t d) noexcept
{
    // Use 0 for 0/0 and +infinity for a positive numerator over zero.
    if (a == 0 && b == 0) b = 1;
    if (c == 0 && d == 0) d = 1;
    if (b == 0 || d == 0) return (b == 0) <=> (d == 0);
    if (((a | b | c | d) >> 32) == 0) return (a * d) <=> (c * b);

    // Compare successive integer parts. Taking reciprocals of equal-integer-part
    // fractions' positive remainders reverses the order at each iteration.
    bool reversed = false;
    for (;;) {
        const auto left = a / b;
        const auto right = c / d;
        if (left != right) return reversed ? right <=> left : left <=> right;
        a %= b;
        c %= d;
        if (a == 0 || c == 0) return reversed ? c <=> a : a <=> c;
        std::swap(a, b);
        std::swap(c, d);
        reversed = !reversed;
    }
}

} // namespace greedy_detail

// A key is one nonnegative feature, or the ratio of two nonnegative features.
// Every emitted key defines a strict weak order. A tie has no implicit tiebreaker.
template<std::size_t Features>
class GreedyOrder {
    static_assert(Features > 0);

public:
    [[nodiscard]] static constexpr GreedyOrder feature(std::size_t index, bool descending = false)
    {
        return GreedyOrder(index, std::nullopt, descending);
    }

    [[nodiscard]] static constexpr GreedyOrder ratio(
        std::size_t numerator, std::size_t denominator, bool descending = false)
    {
        return GreedyOrder(numerator, denominator, descending);
    }

    [[nodiscard]] constexpr std::size_t numerator() const noexcept { return numerator_; }
    [[nodiscard]] constexpr std::optional<std::size_t> denominator() const noexcept { return denominator_; }
    [[nodiscard]] constexpr bool descending() const noexcept { return descending_; }

    [[nodiscard]] constexpr bool operator()(const GreedyItem<Features>& lhs,
                                           const GreedyItem<Features>& rhs) const noexcept
    {
        const auto result = denominator_ ? greedy_detail::compare_ratio(
            lhs[numerator_], lhs[*denominator_], rhs[numerator_], rhs[*denominator_])
                                         : lhs[numerator_] <=> rhs[numerator_];
        return descending_ ? result > 0 : result < 0;
    }

private:
    constexpr GreedyOrder(std::size_t numerator, std::optional<std::size_t> denominator, bool descending)
        : numerator_(numerator), denominator_(denominator), descending_(descending)
    {
        if (numerator_ >= Features || (denominator_ && *denominator_ >= Features)) {
            throw std::invalid_argument("greedy order: feature index outside item");
        }
    }

    std::size_t numerator_;
    std::optional<std::size_t> denominator_;
    bool descending_;
};

struct GreedySynthesisOptions {
    bool maximize = false;
    std::size_t max_candidates = 128;
    std::size_t max_holdout_items = 8;
    std::size_t max_oracle_calls = 100'000;
};

template<std::size_t Features>
struct GreedySynthesisResult {
    GreedyOrder<Features> order;
    Assurance assurance;
    std::size_t oracle_calls;
    std::size_t holdout_permutations;
    std::size_t surviving_candidates;
};

template<std::size_t Features>
struct GreedyCounterexample {
    std::vector<GreedyItem<Features>> sorted;
    std::vector<GreedyItem<Features>> better;
};

namespace greedy_detail {

template<class Objective, class Item>
class Score {
public:
    using Cost = std::remove_cvref_t<std::invoke_result_t<Objective&, std::span<const Item>>>;
    static_assert(std::copyable<Cost> && std::totally_ordered<Cost>,
                  "greedy objective must return a copyable totally ordered cost");

    Score(Objective& objective, GreedySynthesisOptions options) : objective_(objective), options_(options) {}

    [[nodiscard]] Cost operator()(std::span<const Item> sequence)
    {
        if (calls_ == options_.max_oracle_calls) throw std::length_error("greedy objective call budget exhausted");
        ++calls_;
        Cost value = std::invoke(objective_, sequence);
        if constexpr (std::floating_point<Cost>) {
            if (std::isnan(value)) throw std::invalid_argument("greedy objective returned NaN");
        }
        return value;
    }

    [[nodiscard]] bool better(const Cost& lhs, const Cost& rhs) const
    {
        return options_.maximize ? rhs < lhs : lhs < rhs;
    }

    [[nodiscard]] std::size_t calls() const noexcept { return calls_; }

private:
    Objective& objective_;
    GreedySynthesisOptions options_;
    std::size_t calls_ = 0;
};

template<class Item, class Sink>
void for_each_permutation(std::span<const Item> values, std::size_t limit, Sink&& sink)
{
    if (values.size() > limit) throw std::length_error("greedy holdout item budget exhausted");
    std::vector<Item> permutation(values.begin(), values.end());
    std::ranges::sort(permutation);
    do {
        sink(permutation);
    } while (std::ranges::next_permutation(permutation).found);
}

} // namespace greedy_detail

// An unknown objective is checked on pair exchanges, then against every distinct
// permutation of each holdout. All permutations allowed by a candidate's ties
// must be optimal. Results with a nontrivial holdout remain empirical.
template<std::size_t Features, class Objective>
[[nodiscard]] std::optional<GreedySynthesisResult<Features>> synthesize_greedy_order(
    std::span<const std::array<GreedyItem<Features>, 2>> exchange_pairs,
    std::span<const std::vector<GreedyItem<Features>>> holdouts,
    Objective&& objective, GreedySynthesisOptions options = {})
{
    using Item = GreedyItem<Features>;
    using Order = GreedyOrder<Features>;
    greedy_detail::Score<std::remove_reference_t<Objective>, Item> score(objective, options);
    using Cost = typename decltype(score)::Cost;

    if (Features > (options.max_candidates / 2) / Features) {
        throw std::length_error("greedy comparator candidate budget exhausted");
    }
    std::vector<Order> candidates;
    for (std::size_t feature = 0; feature < Features; ++feature) {
        candidates.push_back(Order::feature(feature));
        candidates.push_back(Order::feature(feature, true));
    }
    for (std::size_t numerator = 0; numerator < Features; ++numerator) {
        for (std::size_t denominator = 0; denominator < Features; ++denominator) {
            if (numerator == denominator) continue;
            candidates.push_back(Order::ratio(numerator, denominator));
            candidates.push_back(Order::ratio(numerator, denominator, true));
        }
    }

    for (const auto& pair : exchange_pairs) {
        if (pair[0] == pair[1]) continue;
        const Cost forward = score(pair);
        const std::array reversed{pair[1], pair[0]};
        const Cost backward = score(reversed);
        if (score.better(forward, backward)) {
            std::erase_if(candidates, [&](const auto& order) { return !order(pair[0], pair[1]); });
        } else if (score.better(backward, forward)) {
            std::erase_if(candidates, [&](const auto& order) { return !order(pair[1], pair[0]); });
        }
        if (candidates.empty()) return std::nullopt;
    }

    std::size_t holdout_permutations = 0;
    bool nontrivial_holdout = false;
    for (const auto& holdout : holdouts) {
        std::optional<Cost> best;
        std::vector<std::optional<Cost>> worst_sorted(candidates.size());
        const auto calls_before = score.calls();
        greedy_detail::for_each_permutation<Item>(holdout, options.max_holdout_items, [&](const auto& permutation) {
            const Cost value = score(permutation);
            if (!best || score.better(value, *best)) best = value;
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                auto& worst = worst_sorted[i];
                if ((!worst || score.better(*worst, value)) && std::ranges::is_sorted(permutation, candidates[i])) {
                    worst = value;
                }
            }
        });
        const auto visited = score.calls() - calls_before;
        holdout_permutations += visited;
        nontrivial_holdout |= visited > 1;

        std::size_t kept = 0;
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (worst_sorted[i] && !score.better(*best, *worst_sorted[i])) candidates[kept++] = candidates[i];
        }
        candidates.erase(candidates.begin() + kept, candidates.end());
        if (candidates.empty()) return std::nullopt;
    }

    const auto assurance = nontrivial_holdout ? Assurance::empirically_verified : Assurance::unverified;
    return GreedySynthesisResult<Features>{candidates.front(), assurance, score.calls(), holdout_permutations, candidates.size()};
}

// A witness consists of a permutation accepted by the comparator and a strictly
// better permutation of the same items. An empty result covers this multiset only.
template<std::size_t Features, class Objective>
[[nodiscard]] std::optional<GreedyCounterexample<Features>> find_greedy_counterexample(
    const GreedyOrder<Features>& order, std::span<const GreedyItem<Features>> values,
    Objective&& objective, GreedySynthesisOptions options = {})
{
    using Item = GreedyItem<Features>;
    greedy_detail::Score<std::remove_reference_t<Objective>, Item> score(objective, options);
    using Cost = typename decltype(score)::Cost;
    std::optional<Cost> best, worst;
    GreedyCounterexample<Features> witness;
    greedy_detail::for_each_permutation<Item>(values, options.max_holdout_items, [&](const auto& permutation) {
        const Cost value = score(permutation);
        if (!best || score.better(value, *best)) {
            best = value;
            witness.better = permutation;
        }
        if ((!worst || score.better(*worst, value)) && std::ranges::is_sorted(permutation, order)) {
            worst = value;
            witness.sorted = permutation;
        }
    });
    if (score.better(*best, *worst)) return witness;
    return std::nullopt;
}

// Each item is {processing_time, weight}. One machine completes nonpreemptible
// jobs that are all available initially. There are no setup times or other
// constraints. An adjacent swap changes sum(weight * completion_time) by
// p_a * w_b - p_b * w_a, so eliminating inversions gives an optimal ordering.
[[nodiscard]] inline constexpr GreedySynthesisResult<2> smith_weighted_completion_order() noexcept
{
    return {GreedyOrder<2>::ratio(0, 1), Assurance::proven, 0, 0, 1};
}

} // namespace sirkit::synthesis
