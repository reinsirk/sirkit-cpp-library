// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using sirkit::synthesis::Assurance;
using sirkit::synthesis::interpolate_sparse;
using sirkit::synthesis::PrimeField;
using sirkit::synthesis::SparseInterpolationOptions;
using SmallField = PrimeField<101>;

void expect(bool condition, std::source_location where = std::source_location::current())
{
    if (!condition)
    {
        throw std::runtime_error("sparse interpolation check failed at line " + std::to_string(where.line()));
    }
}

template <class Error, class Function>
void expect_throw(Function &&function)
{
    try
    {
        function();
    }
    catch (const Error &)
    {
        return;
    }
    throw std::runtime_error("sparse interpolation did not report the expected error");
}

void high_degree_polynomial()
{
    using Field = PrimeField<998'244'353>;
    constexpr std::uint32_t degree = 200'000'123;
    std::size_t calls = 0;
    const auto oracle = [&](Field x)
    {
        ++calls;
        return Field{13} * x.pow(degree) + Field{-12} * x.pow(29) + Field{7};
    };
    const auto result = interpolate_sparse<Field>(degree, 4, oracle, {.assume_bounds = true, .verification_queries = 4});
    expect(result.has_value());
    expect(result->assurance == Assurance::proven);
    expect(result->variable_count == 1);
    expect(result->oracle_calls == 12 && result->verification_calls == 4 && calls == 12);
    expect(result->terms.size() == 3);
    expect(result->terms[0].exponents == std::vector<std::uint32_t>{0} && result->terms[0].coefficient == Field{7});
    expect(result->terms[1].exponents == std::vector<std::uint32_t>{29} && result->terms[1].coefficient == Field{-12});
    expect(result->terms[2].exponents == std::vector<std::uint32_t>{degree} && result->terms[2].coefficient == Field{13});
    for (const auto point : std::array{Field{0}, Field{1}, Field{-1}, Field{271'828}})
    {
        expect(result->evaluate(point) == oracle(point));
    }
}

void randomized_multivariate()
{
    std::mt19937_64 rng(12);
    for (int trial = 0; trial < 100; ++trial)
    {
        const std::array<std::uint32_t, 3> bounds{2, 6, 1};
        const std::size_t term_count = rng() % 6;
        std::map<std::vector<std::uint32_t>, SmallField> exact;
        while (exact.size() < term_count)
        {
            std::vector<std::uint32_t> exponents{static_cast<std::uint32_t>(rng() % 3),
                                                 static_cast<std::uint32_t>(rng() % 7),
                                                 static_cast<std::uint32_t>(rng() % 2)};
            exact.try_emplace(exponents, SmallField{1 + rng() % 100});
        }
        const auto oracle = [&](std::span<const SmallField> point)
        {
            SmallField sum{0};
            for (const auto &[exponents, coefficient] : exact)
            {
                sum += coefficient * point[0].pow(exponents[0]) * point[1].pow(exponents[1]) * point[2].pow(exponents[2]);
            }
            return sum;
        };
        const auto result = interpolate_sparse<SmallField>(bounds, 6, oracle, {.verification_queries = 5, .seed = rng()});
        expect(result.has_value());
        expect(result->assurance == Assurance::empirically_verified && result->oracle_calls == 17);
        expect(result->terms.size() == exact.size());
        for (const auto &term : result->terms)
        {
            expect(exact.at(term.exponents) == term.coefficient);
        }
        for (int x = 0; x < 5; ++x)
        {
            for (int y = 0; y < 5; ++y)
            {
                for (int z = 0; z < 5; ++z)
                {
                    const std::array point{SmallField{x}, SmallField{y}, SmallField{z}};
                    expect(result->evaluate(point) == oracle(point));
                }
            }
        }
    }
}

void small_fields_and_holdout()
{
    using Field2 = PrimeField<2>;
    std::vector<std::uint32_t> seen;
    const auto constant = [&](Field2 point)
    {
        seen.push_back(point.value());
        return Field2{1};
    };
    const auto result = interpolate_sparse<Field2>(0, 50, constant, {.verification_queries = 1});
    expect(result.has_value());
    expect(seen == std::vector<std::uint32_t>{1, 0});
    expect(result->oracle_calls == 2 && result->verification_calls == 1);
    expect(result->assurance == Assurance::empirically_verified);
    expect(result->terms.size() == 1 && result->evaluate(Field2{0}) == Field2{1});
    expect_throw<std::length_error>([&] { (void)interpolate_sparse<Field2>(0, 1, constant, {.verification_queries = 2}); });

    const auto dishonest_oracle = [](Field2 point) { return point; };
    const auto provisional = interpolate_sparse<Field2>(0, 1, dishonest_oracle);
    expect(provisional && provisional->assurance == Assurance::unverified);
    expect(!interpolate_sparse<Field2>(0, 1, dishonest_oracle, {.verification_queries = 1}));

    const std::array<std::uint32_t, 0> scalar_box{};
    const auto scalar = interpolate_sparse<Field2>(scalar_box, 1, [](std::span<const Field2> point)
                                                    { expect(point.empty()); return Field2{1}; });
    expect(scalar && scalar->terms.size() == 1 && scalar->terms.front().exponents.empty());
    expect_throw<std::invalid_argument>([&] { (void)scalar->evaluate(Field2{1}); });
}

void promises_and_budgets()
{
    std::size_t calls = 0;
    const auto identity = [&](SmallField point)
    {
        ++calls;
        return point;
    };
    expect_throw<std::invalid_argument>([&] { (void)interpolate_sparse<SmallField>(100, 1, identity); });
    expect_throw<std::invalid_argument>([&] { (void)interpolate_sparse<SmallField>(std::numeric_limits<std::uint32_t>::max(), 1, identity); });
    const std::array<std::uint32_t, 2> colliding{9, 10};
    expect_throw<std::invalid_argument>([&] { (void)interpolate_sparse<SmallField>(colliding, 1, [](std::span<const SmallField>) { return SmallField{0}; }); });
    expect_throw<std::length_error>([&] { (void)interpolate_sparse<SmallField>(50, 2, identity, {.max_oracle_calls = 3}); });
    expect_throw<std::length_error>([&] { (void)interpolate_sparse<SmallField>(50, 2, identity, {.max_terms = 1}); });
    expect(calls == 0);
    expect_throw<std::length_error>([&] { (void)interpolate_sparse<SmallField>(99, 1, identity, {.max_baby_steps = 9}); });
    expect(calls == 2);
    expect(!interpolate_sparse<SmallField>(0, 1, identity));
    expect(!interpolate_sparse<SmallField>(1, 1, [](SmallField x) { return x + SmallField{1}; }));
    expect(!interpolate_sparse<SmallField>(1, 1, [](SmallField x) { return SmallField{x == SmallField{1}}; }));

    const auto zero = interpolate_sparse<SmallField>(50, 0, [](SmallField) { return SmallField{0}; }, {.assume_bounds = true});
    expect(zero && zero->terms.empty() && zero->oracle_calls == 0 && zero->assurance == Assurance::proven);
    expect(!interpolate_sparse<SmallField>(50, 0, [](SmallField) { return SmallField{1}; }, {.verification_queries = 1}));

    const auto no_terms = interpolate_sparse<SmallField>(50, 4, [](SmallField) { return SmallField{0}; });
    expect(no_terms && no_terms->terms.empty() && no_terms->oracle_calls == 8);
}

void incompatible_characteristics()
{
    const SmallField generator{::sirkit::primitive_root(SmallField::modulus)};
    const auto repeated_root = [=](SmallField point)
    {
        for (std::uint32_t exponent = 0; exponent < 4; ++exponent)
        {
            if (generator.pow(exponent) == point)
            {
                return SmallField{exponent} * point;
            }
        }
        return SmallField{0};
    };
    const auto nonsplit = [=](SmallField point)
    {
        if (point == SmallField{1})
        {
            return SmallField{1};
        }
        return point == generator.pow(2) ? generator : SmallField{0};
    };
    expect(!interpolate_sparse<SmallField>(30, 2, repeated_root));
    expect(!interpolate_sparse<SmallField>(30, 2, nonsplit));
}
} // namespace

int main()
{
    high_degree_polynomial();
    randomized_multivariate();
    small_fields_and_holdout();
    promises_and_budgets();
    incompatible_characteristics();
}
