// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/array_dp.hpp>
#include <sirkit/synthesis/field.hpp>

#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;
using Value = std::int64_t;
using Pair = std::array<Value, 2>;

template <class Error, class Test>
void expect_error(Test test)
{
    try
    {
        test();
    }
    catch (const Error &)
    {
        return;
    }
    throw std::runtime_error("expected array DP recovery or evaluation to fail");
}

void check_finite_values()
{
    // Values with the same low byte must remain distinct.
    const auto domain = synth::finite_values({-1, 255, 0});
    const auto pairs = [](std::span<const Value> input) {
        Field count = 0;
        for (std::size_t i = 0; i < input.size(); ++i)
            for (std::size_t j = i + 1; j < input.size(); ++j)
                count += input[i] == -1 && input[j] == 255;
        return count;
    };
    const auto result = synth::recover_array_dp<Field>(domain, pairs, {.max_query_length = 6});
    assert(result.assurance == synth::Assurance::empirically_verified);
    assert(result.automaton.state_count() == 3);
    assert(result.maximum_query_length <= 6);
    assert(result.automaton.evaluate(std::span<const Value>{}) == 0);
    const std::vector<Value> input{255, -1, 0, 255, -1, 255, 0, 255, -1};
    assert(result.automaton.evaluate(input) == 5);
    expect_error<std::invalid_argument>([&] {
        const std::array<Value, 1> unknown{511};
        (void)result.automaton.evaluate(unknown);
    });

    const auto tuples = synth::finite_values<2>({{-1, 4}, {4, -1}});
    const auto count = [](std::span<const Pair> input) {
        Field sum = 0;
        for (const auto &row : input)
            sum += row[0] < row[1];
        return sum;
    };
    const auto learned = synth::recover_array_dp<Field>(tuples, count);
    const std::vector<Pair> rows{{4, -1}, {-1, 4}, {-1, 4}};
    assert(learned.automaton.evaluate(rows) == 2);
    expect_error<std::invalid_argument>([&] {
        const std::array<Pair, 1> unknown{{{-1, -1}}};
        (void)learned.automaton.evaluate(unknown);
    });
}

void check_polynomials()
{
    const auto domain = synth::polynomial_values(2);
    const auto squares = [](std::span<const Value> input) {
        Field sum = 0;
        for (const Value x : input)
            sum += Field(x) * Field(x);
        return sum;
    };
    const std::vector<Value> input{std::numeric_limits<Value>::min(), -13, 0, 21,
                                   std::numeric_limits<Value>::max(), Field::mod(), 1, 2, -1};
    for (std::size_t threads : {1, 3})
    {
        std::atomic<std::size_t> calls = 0;
        const auto result = synth::recover_array_dp<Field>(domain, [&](std::span<const Value> values) {
            assert(values.size() <= 6);
            ++calls;
            return squares(values);
        }, {.oracle_threads = threads, .max_query_length = 6});
        assert(result.oracle_calls == calls.load());
        assert(result.maximum_query_length <= 6);
        assert(result.automaton.evaluate(input) == squares(input));
    }

    // Both columns affect each transition, including a mixed term x*y.
    const auto update = [](std::span<const Pair> rows) {
        Field state = 3;
        for (const auto &[x, y] : rows)
            state = (state + Field(y)) * Field(x) - 1;
        return state;
    };
    const auto result = synth::recover_array_dp<Field>(synth::polynomial_values<2>({1, 1}), update);
    std::vector<Pair> rows;
    for (Value i = 0; i < 32; ++i)
    {
        assert(result.automaton.evaluate(rows) == update(rows));
        rows.push_back({i - 7, 3 - 5 * i});
    }
}

void check_automatic_degrees()
{
    const auto constant = synth::recover_array_dp<Field>(synth::polynomial_values(),
        [](std::span<const Value>) { return Field{7}; }, {.max_degree = 0});
    assert(constant.automaton.domain().widths()[0] == 1);
    assert(constant.automaton.evaluate(std::array<Value, 2>{-7, 8}) == 7);

    const auto linear = [](std::span<const Value> input) {
        Field sum = 0;
        for (Value x : input)
            sum += Field(x);
        return sum;
    };
    const auto result = synth::recover_array_dp<Field>(synth::polynomial_values(), linear);
    assert(result.automaton.domain().widths()[0] == 2);
    assert(result.automaton.evaluate(std::array<Value, 3>{-5, 3, 9}) == 7);

    // The per-column limit permits a mixed term of higher total degree.
    const auto mixed = [](std::span<const Pair> input) {
        Field sum = 0;
        for (const auto &[x, y] : input)
            sum += Field(x) * Field(y) * Field(y);
        return sum;
    };
    const auto matrix = synth::recover_array_dp<Field>(synth::polynomial_values<2>(), mixed,
        {.oracle_threads = 3, .max_degree = 2});
    assert(matrix.automaton.domain().widths()[0] == 2);
    assert(matrix.automaton.domain().widths()[1] == 3);
    const std::vector<Pair> rows{{-2, 4}, {5, -3}, {0, 10}};
    assert(matrix.automaton.evaluate(rows) == mixed(rows));

    expect_error<std::invalid_argument>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(), linear, {.verification_queries = 0});
    });
    expect_error<std::invalid_argument>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(), linear, {.max_query_length = 0});
    });
    struct OracleError : std::domain_error
    {
        using std::domain_error::domain_error;
    };
    expect_error<OracleError>([] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(),
            [](std::span<const Value>) -> Field { throw OracleError("oracle failed"); });
    });
}

void check_limits()
{
    expect_error<std::invalid_argument>([] { (void)synth::finite_values({}); });
    expect_error<std::invalid_argument>([] { (void)synth::finite_values({1, 2, 1}); });
    expect_error<std::invalid_argument>([] { (void)synth::polynomial_values<2>({15, 16}); });
    const auto grid = synth::polynomial_values<2>({15, 15});
    assert(grid.samples().size() == 256);
    expect_error<std::invalid_argument>([] {
        using SmallField = sirkit::StaticModInt<3>;
        (void)synth::recover_array_dp<SmallField>(synth::polynomial_values(3),
            [](std::span<const Value>) { return SmallField{1}; });
    });

    // Only the empty input is allowed, including during extra polynomial checks.
    const auto zero = synth::recover_array_dp<Field>(synth::polynomial_values(1),
        [](std::span<const Value> input) {
            assert(input.empty());
            return Field{0};
        }, {.max_query_length = 0});
    assert(zero.oracle_calls == 1 && zero.maximum_query_length == 0);
    assert(zero.automaton.evaluate(std::array<Value, 1>{99}) == 0);

    // x*(x-1) vanishes on the two interpolation nodes but not elsewhere.
    const auto quadratic = [](std::span<const Value> input) {
        Field sum = 0;
        for (Value x : input)
            sum += Field(x) * (Field(x) - 1);
        return sum;
    };
    std::size_t calls = 0;
    const auto counted = [&](std::span<const Value> input) {
        ++calls;
        return quadratic(input);
    };
    const auto estimated = synth::recover_array_dp<Field>(synth::polynomial_values(), counted);
    assert(estimated.automaton.domain().widths()[0] == 3);
    assert(estimated.automaton.evaluate(std::array<Value, 1>{-1}) == 2);
    assert(calls == estimated.oracle_calls);
    const auto budget = calls - 1;
    calls = 0;
    expect_error<std::length_error>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(), counted, {.max_oracle_calls = budget});
    });
    assert(calls <= budget);
    expect_error<std::domain_error>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(), quadratic, {.max_degree = 1});
    });
    const auto unchecked = synth::recover_array_dp<Field>(
        synth::polynomial_values(1), quadratic, {.verification_queries = 0});
    assert(unchecked.automaton.evaluate(std::array<Value, 1>{-1}) == 0);
    expect_error<std::length_error>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(1), quadratic,
            {.max_oracle_calls = unchecked.oracle_calls, .verification_queries = 1});
    });
    expect_error<std::domain_error>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(1), quadratic);
    });
    expect_error<std::length_error>([&] {
        (void)synth::recover_array_dp<Field>(synth::polynomial_values(2), quadratic, {.max_oracle_calls = 1});
    });
    expect_error<std::invalid_argument>([&] {
        (void)synth::recover_array_dp<Field>(synth::finite_values({1, 2}), quadratic, {.oracle_threads = 0});
    });
}

int main()
{
    check_finite_values();
    check_polynomials();
    check_automatic_degrees();
    check_limits();
}
