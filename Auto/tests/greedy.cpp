// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/greedy.hpp>

#include <cassert>
#include <limits>
#include <random>

namespace {

using namespace sirkit::synthesis;
using Job = GreedyItem<2>;
using Pair = std::array<Job, 2>;
using Order = GreedyOrder<2>;

std::int64_t weighted_completion(std::span<const Job> jobs)
{
    std::int64_t clock = 0;
    std::int64_t cost = 0;
    for (auto [time, weight] : jobs) {
        clock += static_cast<std::int64_t>(time);
        cost += clock * static_cast<std::int64_t>(weight);
    }
    return cost;
}

template<class Error, class Action>
void expect_error(Action action)
{
    try {
        action();
        assert(false);
    } catch (const Error&) {}
}

void compare_large_ratios()
{
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    constexpr auto ratio = Order::ratio(0, 1);
    static_assert(ratio({max, max - 1}, {max - 1, max - 2}));
    static_assert(!ratio({max - 1, max - 2}, {max, max - 1}));
    static_assert(!ratio({max, max}, {1, 1}) && !ratio({1, 1}, {max, max}));
    static_assert(!ratio({0, 0}, {0, 1}) && !ratio({0, 1}, {0, 0}));
    static_assert(ratio({0, 0}, {1, 0}) && ratio({max, 1}, {1, 0}));
    static_assert(!ratio({1, 0}, {max, 0}) && !ratio({max, 0}, {1, 0}));
    static_assert(Order::ratio(0, 1, true)({max - 1, max - 2}, {max, max - 1}));

    std::mt19937_64 rng(0xfef7);
    for (int i = 0; i < 3'000; ++i) {
        const Job a{rng(), rng()};
        const Job b{rng(), rng()};
        const Job c{rng(), rng()};
        assert(!ratio(a, a));
        assert(!(ratio(a, b) && ratio(b, a)));
        if (ratio(a, b) && ratio(b, c)) assert(ratio(a, c));
#if defined(__SIZEOF_INT128__)
        __extension__ using Wide = unsigned __int128;
        assert(ratio(a, b) == (Wide{a[0]} * b[1] < Wide{b[0]} * a[1]));
#endif
    }
}

void infer_from_exchange_pairs()
{
    const std::array pairs{
        Pair{Job{4, 10}, Job{2, 1}},
        Pair{Job{1, 2}, Job{3, 1}},
        Pair{Job{1, 1}, Job{6, 2}},
        Pair{Job{1, 1}, Job{1, 1}}, // Duplicate rows need no objective calls.
    };
    const std::array holdouts{
        std::vector<Job>{{14, 15}, {7, 9}, {1, 5}, {2, 1}},
        std::vector<Job>{{0, 0}, {1, 1}, {0, 5}, {1, 0}, {3, 3}},
        std::vector<Job>{{1, 3}, {1, 3}, {2, 1}},
    };
    const auto fit = synthesize_greedy_order<2>(pairs, holdouts, weighted_completion);
    assert(fit && fit->assurance == Assurance::empirically_verified);
    assert(fit->order.numerator() == 0 && fit->order.denominator() == 1 && !fit->order.descending());
    assert(fit->holdout_permutations == 24 + 120 + 3);
    assert(fit->oracle_calls == 6 + fit->holdout_permutations);

    const auto maximize = synthesize_greedy_order<2>(pairs, holdouts,
        [](std::span<const Job> jobs) { return -weighted_completion(jobs); }, {.maximize = true});
    assert(maximize && maximize->assurance == Assurance::empirically_verified);

    const auto training_only = synthesize_greedy_order<2>(pairs, {}, weighted_completion);
    assert(training_only && training_only->assurance == Assurance::unverified);
    const std::array uninformative{std::vector<Job>{}, std::vector<Job>{{1, 2}, {1, 2}}};
    const auto duplicates_only = synthesize_greedy_order<2>(pairs, uninformative, weighted_completion);
    assert(duplicates_only && duplicates_only->assurance == Assurance::unverified);
}

void reject_context_specific_ordering()
{
    const std::array pairs{
        Pair{Job{1, 3}, Job{2, 1}},
        Pair{Job{2, 1}, Job{7, 4}},
    };
    const std::array holdouts{std::vector<Job>{{0, 0}, {1, 3}, {2, 1}},
                              std::vector<Job>{{1, 3}, {2, 1}}};
    const auto objective = [](std::span<const Job> jobs) {
        const auto base = weighted_completion(jobs);
        return jobs.size() < 3 ? base : -base;
    };
    const auto fit = synthesize_greedy_order<2>(pairs, holdouts, objective);
    assert(!fit);

    const std::array equal_times{Job{3, 4}, Job{3, 1}};
    const auto tie = find_greedy_counterexample<2>(Order::feature(0), equal_times, weighted_completion);
    assert(tie && std::ranges::is_sorted(tie->sorted, Order::feature(0)));
    assert(weighted_completion(tie->better) < weighted_completion(tie->sorted));
    assert(!find_greedy_counterexample<2>(Order::ratio(0, 1), equal_times, weighted_completion));

    using One = GreedyItem<1>;
    const std::array cycles{std::array{One{0}, One{1}}, std::array{One{1}, One{2}}, std::array{One{2}, One{0}}};
    const auto cyclic = synthesize_greedy_order<1>(cycles, {}, [](std::span<const One> rows) {
        return (rows[0][0] + 1) % 3 != rows[1][0];
    });
    assert(!cyclic);
}

void verify_proven_smith_order()
{
    constexpr auto smith = smith_weighted_completion_order();
    static_assert(smith.assurance == Assurance::proven);
    assert(!find_greedy_counterexample<2>(smith.order, {}, weighted_completion));
    std::mt19937 rng(1729);
    for (int trial = 0; trial < 60; ++trial) {
        std::array<Job, 6> jobs;
        for (auto& job : jobs) job = {rng() % 9, rng() % 9};
        assert(!find_greedy_counterexample<2>(smith.order, jobs, weighted_completion));
    }
}

void check_limits()
{
    const std::array<Pair, 1> pairs{Pair{Job{4, 10}, Job{2, 1}}};
    const std::array holdouts{std::vector<Job>{{1, 2}, {2, 1}}};
    expect_error<std::invalid_argument>([] { (void)Order::ratio(0, 2); });
    expect_error<std::length_error>([&] {
        (void)synthesize_greedy_order<2>(pairs, holdouts, weighted_completion, {.max_candidates = 7});
    });
    expect_error<std::length_error>([&] {
        (void)synthesize_greedy_order<2>(pairs, holdouts, weighted_completion, {.max_holdout_items = 1});
    });
    expect_error<std::length_error>([&] {
        (void)synthesize_greedy_order<2>(pairs, holdouts, weighted_completion, {.max_oracle_calls = 3});
    });
    expect_error<std::invalid_argument>([&] {
        (void)synthesize_greedy_order<2>(pairs, holdouts, [](std::span<const Job>) {
            return std::numeric_limits<double>::quiet_NaN();
        });
    });
}

} // namespace

int main()
{
    compare_large_ratios();
    infer_from_exchange_pairs();
    reject_context_specific_ordering();
    verify_proven_smith_order();
    check_limits();
}
