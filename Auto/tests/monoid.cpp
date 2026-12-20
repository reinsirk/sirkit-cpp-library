// SPDX-License-Identifier: CC0-1.0
#include "sirkit/synthesis/monoid.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>

#if __cplusplus > 202002L
#include "DataStructure/Segment_Tree.cpp"
#endif

namespace {

using namespace sirkit::synthesis;
using Int = std::int64_t;
using Maybe = std::optional<Int>;
using Kind = IntervalMonoidKind;
using Samples = std::vector<std::vector<Int>>;
using Span = std::span<const Int>;

Maybe brute(Kind kind, Span xs)
{
    switch (kind) {
    case Kind::sum: return std::accumulate(xs.begin(), xs.end(), Int{0});
    case Kind::minimum: return xs.empty() ? Maybe{} : *std::min_element(xs.begin(), xs.end());
    case Kind::maximum: return xs.empty() ? Maybe{} : *std::max_element(xs.begin(), xs.end());
    case Kind::max_subarray:
    case Kind::max_subarray_with_empty: {
        Maybe best;
        if (kind == Kind::max_subarray_with_empty) best = 0;
        for (std::size_t i = 0; i < xs.size(); ++i) {
            Int sum = 0;
            for (const auto x : xs.subspan(i)) {
                sum += x;
                if (!best || sum > *best) best = sum;
            }
        }
        return best;
    }
    case Kind::longest_equal_run: {
        Int best = 0;
        for (std::size_t i = 0; i < xs.size(); ++i) {
            std::size_t j = i;
            while (j < xs.size() && xs[i] == xs[j]) ++j;
            best = std::max(best, static_cast<Int>(j - i));
        }
        return best;
    }
    case Kind::balanced_parentheses: {
        Int balance = 0;
        for (const auto x : xs) {
            balance += x;
            if (balance < 0) return 0;
        }
        return balance == 0;
    }
    }
    throw std::invalid_argument("unknown test rule");
}

template<class Monoid>
auto fold(Span xs)
{
    auto result = Monoid::e();
    for (const auto x : xs) result = Monoid::op(result, Monoid::lift(x));
    return result;
}

template<class Exception, class Callback>
void expect_error(Callback&& callback)
{
    try {
        callback();
    } catch (const Exception&) {
        return;
    }
    assert(false);
}

constexpr std::array kinds{
    Kind::sum, Kind::minimum, Kind::maximum, Kind::max_subarray, Kind::max_subarray_with_empty,
    Kind::longest_equal_run, Kind::balanced_parentheses,
};

void test_search()
{
    const Samples train{{}, {-5}, {3}, {-4, -1}, {0, 0, 0}, {3, -2, 4}, {6, -12, 7}, {1, -1}};
    const Samples holdout{{-8, 3, 3, -6, 2}, {9, -5, 9}, {-10, -2, -3}};
    for (auto kind : kinds) {
        if (kind == Kind::balanced_parentheses) continue;
        const auto result = synthesize_interval_monoid([&](Span xs) { return brute(kind, xs); }, train, holdout);
        assert(result);
        assert(result->kind == kind);
        assert(result->assurance == Assurance::empirically_verified);
        assert(result->oracle_calls == train.size() + holdout.size());
        assert(result->training_matches == 1 && result->holdout_cases == holdout.size());
    }

    const Samples bracket_training{{}, {1}, {-1}, {1, -1}, {-1, 1}, {1, 1}};
    const Samples bracket_holdout{{1, 1, -1, -1}, {-1, 1, 1, -1}, {1, -1, 1}};
    const auto brackets = synthesize_interval_monoid(
        [](Span xs) { return brute(Kind::balanced_parentheses, xs).value() == 1; },
        bracket_training, bracket_holdout);
    assert(brackets && brackets->kind == Kind::balanced_parentheses);
    assert(brackets->assurance == Assurance::empirically_verified);

    const Samples ambiguous{{1}, {2}, {2}};
    const auto weak = synthesize_interval_monoid([](Span xs) { return brute(Kind::minimum, xs); }, ambiguous);
    assert(weak && weak->kind == Kind::sum);
    assert(weak->assurance == Assurance::unverified && weak->training_matches > 1 && weak->oracle_calls == 2);
    const Samples rejecting{{2, 3}};
    assert(!synthesize_interval_monoid([](Span xs) { return brute(Kind::minimum, xs); }, ambiguous, rejecting));
    assert(!synthesize_interval_monoid([](Span) { return 99; }, ambiguous));

    std::size_t oracle_calls = 0;
    const auto count = [&](Span xs) {
        ++oracle_calls;
        return brute(Kind::sum, xs);
    };
    const Samples overlapping{{2}};
    expect_error<std::invalid_argument>([&] { (void)synthesize_interval_monoid(count, ambiguous, overlapping); });
    expect_error<std::invalid_argument>([&] { (void)synthesize_interval_monoid(count, Samples{}); });
    expect_error<std::length_error>([&] { (void)synthesize_interval_monoid(count, ambiguous, {}, {.max_samples = 2}); });
    expect_error<std::length_error>([&] {
        (void)synthesize_interval_monoid(count, ambiguous, {}, {.max_input_elements = 2});
    });
    assert(oracle_calls == 0);
}

void test_operations()
{
    std::mt19937 random(271828);
    for (const auto kind : kinds) {
        with_interval_monoid(kind, [&]<class M> {
            for (int trial = 0; trial < 150; ++trial) {
                std::vector<Int> values(random() % 22);
                for (auto& x : values) {
                    x = kind == Kind::balanced_parentheses
                        ? static_cast<Int>(random() % 2) * 2 - 1
                        : static_cast<Int>(random() % 17) - 8;
                }
                const Span xs = values;
                auto first = static_cast<std::size_t>(random() % (xs.size() + 1));
                auto second = static_cast<std::size_t>(random() % (xs.size() + 1));
                if (first > second) std::swap(first, second);
                const auto a = fold<M>(xs.first(first));
                const auto b = fold<M>(xs.subspan(first, second - first));
                const auto c = fold<M>(xs.subspan(second));
                const auto actual = fold<M>(xs);
                assert(M::op(a, M::op(b, c)) == actual && M::op(M::op(a, b), c) == actual);
                assert(M::op(M::e(), actual) == actual && M::op(actual, M::e()) == actual);
                assert(M::extract(actual) == brute(kind, xs));
            }
        });
    }
    using Sum = IntervalMonoid<Kind::sum>;
    using Brackets = IntervalMonoid<Kind::balanced_parentheses>;
    using Runs = IntervalMonoid<Kind::longest_equal_run>;
    constexpr auto high = std::numeric_limits<Int>::max();
    constexpr auto low = std::numeric_limits<Int>::min();
    assert(Sum::op(high, low) == -1);
    expect_error<std::overflow_error>([&] { (void)Sum::op(high, 1); });
    expect_error<std::overflow_error>([&] { (void)Sum::op(low, -1); });
    expect_error<std::invalid_argument>([] { (void)Brackets::lift(0); });
    auto run = Runs::lift(2);
    for (int i = 0; i < 62; ++i) run = Runs::op(run, run);
    expect_error<std::overflow_error>([&] { (void)Runs::op(run, run); });
}

void test_emission()
{
    constexpr std::array names{
        "sum", "minimum", "maximum", "max_subarray", "max_subarray_with_empty",
        "longest_equal_run", "balanced_parentheses",
    };
    static_assert(names.size() == kinds.size());
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const auto kind = kinds[i];
        const auto header = emit_interval_monoid_cpp(kind);
        const auto preamble = header.substr(0, header.find("#pragma once"));
        assert(preamble.find("sirkit::synthesis::emit_interval_monoid_cpp") != std::string::npos);
        assert(preamble.find("Auto/include/sirkit/synthesis/monoid.hpp") != std::string::npos);
        assert(preamble.find("fixed C++ template") != std::string::npos);
        assert(preamble.ends_with(std::string("IntervalMonoidKind::") + names[i] + "\n"));
        assert(header == emit_interval_monoid_cpp(kind));
        assert(header.starts_with("// SPDX-License-Identifier: CC0-1.0"));
        assert(header.find("namespace sirkit_synthesized_interval") != std::string::npos);
        assert(header.find("inline Node e()") != std::string::npos);
        assert(header.find("inline Node lift(Int x)") != std::string::npos);
        assert(header.find("inline Node op(Node a, Node b)") != std::string::npos);
        assert(header.find("inline std::optional<Int> extract(Node x)") != std::string::npos);
        assert(header.find("synthesize_interval_monoid") == std::string::npos);
    }
    expect_error<std::invalid_argument>([] { (void)emit_interval_monoid_cpp(static_cast<Kind>(-1)); });
}

#if __cplusplus > 202002L
void test_segtree()
{
    std::vector<Int> values{5, -8, 3, 4, -2, 7, -4, 0};
    const auto kind = Kind::max_subarray;
    with_interval_monoid(kind, [&]<class M> {
        std::vector<typename M::Node> nodes;
        for (const auto x : values) nodes.push_back(M::lift(x));
        sirkit::SegmentTree<typename M::Node, M::op, M::e> tree(nodes);
        auto verify_ranges = [&] {
            for (int l = 0; l <= tree.size(); ++l) {
                for (int r = l; r <= tree.size(); ++r) {
                    assert(M::extract(tree.prod(l, r)) == brute(kind, Span(values).subspan(l, r - l)));
                }
            }
        };
        verify_ranges();
        values[2] = -6;
        tree.set(2, M::lift(values[2]));
        verify_ranges();
    });
}
#endif

} // namespace

int main()
{
    test_search();
    test_operations();
    test_emission();
#if __cplusplus > 202002L
    test_segtree();
#endif
}
