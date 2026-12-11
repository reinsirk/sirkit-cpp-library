// SPDX-License-Identifier: CC0-1.0
#include "sirkit/synthesis/recurrence.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using sirkit::synthesis::Assurance;
using sirkit::synthesis::PolynomialRecurrence;
using sirkit::synthesis::PrimeField;
using sirkit::synthesis::RecurrenceOptions;
using sirkit::synthesis::RecurrencePole;
using sirkit::synthesis::guess_polynomial_recurrence;
using sirkit::synthesis::polynomial_recurrence_term_fast;
using sirkit::synthesis::search_polynomial_recurrence;
using Field = PrimeField<998244353>;

void require(bool condition)
{
    if (!condition)
    {
        throw std::runtime_error("recurrence test failed");
    }
}

std::vector<Field> catalan(std::size_t count)
{
    std::vector<Field> result(count, Field{0});
    result[0] = Field{1};
    for (std::size_t n = 1; n < count; ++n)
    {
        for (std::size_t j = 0; j < n; ++j)
        {
            result[n] += result[j] * result[n - 1 - j];
        }
    }
    return result;
}

std::vector<Field> motzkin(std::size_t count)
{
    std::vector<Field> result(count, Field{0});
    result[0] = Field{1};
    for (std::size_t n = 1; n < count; ++n)
    {
        result[n] = result[n - 1];
        for (std::size_t j = 1; j < n; ++j)
        {
            result[n] += result[j - 1] * result[n - 1 - j];
        }
    }
    return result;
}

std::vector<Field> apery(std::size_t count)
{
    std::vector<std::vector<Field>> choose(count * 2, std::vector<Field>(count * 2, Field{0}));
    choose[0][0] = Field{1};
    for (std::size_t n = 1; n < choose.size(); ++n)
    {
        choose[n][0] = Field{1};
        for (std::size_t k = 1; k <= n; ++k)
        {
            choose[n][k] = choose[n - 1][k - 1] + choose[n - 1][k];
        }
    }
    std::vector<Field> result(count, Field{0});
    for (std::size_t n = 0; n < count; ++n)
    {
        for (std::size_t k = 0; k <= n; ++k)
        {
            const Field product = choose[n][k] * choose[n + k][k];
            result[n] += product * product;
        }
    }
    return result;
}

void check_known_sequence(const std::vector<Field> &sequence, std::size_t order, std::size_t degree)
{
    const auto samples = std::span<const Field>(sequence).first(50);
    const auto fit = search_polynomial_recurrence<Field>(samples, order + 1, degree + 1);
    const auto parallel = search_polynomial_recurrence<Field>(samples, order + 1, degree + 1,
                                                               {.search_threads = 4});
    require(fit.has_value());
    require(parallel && parallel->recurrence.coefficients() == fit->recurrence.coefficients());
    require(parallel->assurance == fit->assurance && parallel->training_equations == fit->training_equations &&
            parallel->holdout_equations == fit->holdout_equations &&
            parallel->holdout_predictions == fit->holdout_predictions);
    require(fit->recurrence.order() == order && fit->recurrence.degree() == degree);
    require(fit->assurance == Assurance::empirically_verified);
    require(fit->training_equations == 42 - order);
    require(fit->holdout_equations == 8 && fit->holdout_predictions == 8);
    const auto initial = samples.first(order);
    require(fit->recurrence.generate(initial, sequence.size()) == sequence);
    require(fit->recurrence.term(initial, sequence.size() - 1) == sequence.back());
    require(polynomial_recurrence_term_fast(fit->recurrence, initial, sequence.size() - 1) == sequence.back());
}

void check_validation()
{
    auto sequence = catalan(55);
    const auto fixed = guess_polynomial_recurrence<Field>(sequence, 1, 1);
    const auto padded = guess_polynomial_recurrence<Field>(sequence, 1, 2);
    require(fixed && padded);
    require(fixed->recurrence.coefficients() == padded->recurrence.coefficients());
    sequence.back() += Field{1};
    require(!guess_polynomial_recurrence<Field>(sequence, 1, 1));
    const RecurrenceOptions no_holdout{.holdout_terms = 0};
    const auto unverified = guess_polynomial_recurrence<Field>(std::span<const Field>(sequence).first(54), 1, 1,
                                                               no_holdout);
    require(unverified && unverified->assurance == Assurance::unverified && unverified->holdout_predictions == 0);
    require(!guess_polynomial_recurrence<Field>(std::span<const Field>(sequence).first(4), 1, 1, no_holdout));

    // n * (a[n+1] - a[n]) fits these values. Cancelling n exposes the false
    // equation at n=0, so the fit must reject this candidate.
    std::vector<Field> false_recurrence(45, Field{1});
    false_recurrence.front() = Field{0};
    require(!guess_polynomial_recurrence<Field>(false_recurrence, 1, 1));

    // At n=20 both terms in the relation vanish, regardless of a[21].
    std::vector<Field> one_pole(22);
    for (std::size_t n = 0; n <= 20; ++n)
    {
        one_pole[n] = Field{20 - n};
    }
    one_pole.back() = Field{42};
    const auto pole_holdout = guess_polynomial_recurrence<Field>(one_pole, 1, 1, {.holdout_terms = 1});
    require(pole_holdout && pole_holdout->holdout_equations == 1 && pole_holdout->holdout_predictions == 0);
    require(pole_holdout->assurance == Assurance::unverified);

    try
    {
        (void)guess_polynomial_recurrence<Field>(sequence, 1, 1, {.max_matrix_entries = 1});
        require(false);
    }
    catch (const std::length_error &)
    {
    }
    try
    {
        (void)search_polynomial_recurrence<Field>(sequence, 1, 1, {.max_guesses = 0});
        require(false);
    }
    catch (const std::length_error &)
    {
    }
    try
    {
        (void)guess_polynomial_recurrence<Field>(sequence, 0, 1);
        require(false);
    }
    catch (const std::invalid_argument &)
    {
    }
}

void check_search_budgets()
{
    const auto sequence = catalan(70);
    const auto found = search_polynomial_recurrence<Field>(sequence, 10, 4,
        {.max_matrix_entries = 366, .max_guesses = 2, .search_threads = 4});
    require(found && found->recurrence.degree() == 1);
    // One degree fits in the matrix budget and the next does not.
    for (const std::size_t threads : {1, 4})
    {
        try
        {
            (void)search_polynomial_recurrence<Field>(sequence, 10, 4,
                {.max_matrix_entries = 243, .search_threads = threads});
            require(false);
        }
        catch (const std::length_error &)
        {
        }
        try
        {
            (void)search_polynomial_recurrence<Field>(sequence, 10, 4,
                {.max_guesses = 1, .search_threads = threads});
            require(false);
        }
        catch (const std::length_error &)
        {
        }
    }
    try
    {
        (void)search_polynomial_recurrence<Field>(sequence, 10, 4, {.search_threads = 0});
        require(false);
    }
    catch (const std::invalid_argument &)
    {
    }
}

void check_fast_term_and_poles()
{
    const PolynomialRecurrence<Field> geometric({{Field{-3}}, {Field{1}}});
    const Field one[]{Field{1}};
    constexpr auto huge = std::numeric_limits<std::uint64_t>::max();
    require(geometric.term(one, huge) == Field{3}.pow(huge));

    const PolynomialRecurrence<Field> consecutive({{Field{-2}, Field{-1}}, {Field{1}, Field{1}}});
    constexpr std::uint64_t far = 1'000'000;
    require(polynomial_recurrence_term_fast(consecutive, one, far) == Field{far + 1});
    require(consecutive.generate(one, 0).empty());
    require(consecutive.term(one, 0) == Field{1});
    try
    {
        (void)consecutive.generate({}, 1);
        require(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        (void)polynomial_recurrence_term_fast(consecutive, one, Field::modulus);
        require(false);
    }
    catch (const RecurrencePole &error)
    {
        require(error.recurrence_index() == Field::modulus - 1);
    }

    const PolynomialRecurrence<Field> two_poles({{Field{-1}}, {Field{6}, Field{-5}, Field{1}}});
    try
    {
        (void)polynomial_recurrence_term_fast(two_poles, one, 30);
        require(false);
    }
    catch (const RecurrencePole &error)
    {
        require(error.recurrence_index() == 2);
    }

    using Small = PrimeField<5>;
    const PolynomialRecurrence<Small> inverse_index({{Small{-1}}, {Small{1}, Small{1}}});
    const Small seed[]{Small{1}};
    require(inverse_index.term(seed, 4) == Small{4});
    try
    {
        (void)inverse_index.term(seed, 5);
        require(false);
    }
    catch (const RecurrencePole &error)
    {
        require(error.recurrence_index() == 4);
    }
    const Small extended_seed[]{Small{1}, Small{1}, Small{3}, Small{1}, Small{4}, Small{2}};
    require(inverse_index.term(extended_seed, 6) == Small{2});
}

void check_random_recurrences()
{
    std::mt19937 rng(17);
    for (int test = 0; test < 30; ++test)
    {
        const auto random = [&] { return Field(rng() % 100 + 1); };
        const auto a = random(), b = random(), c = random(), d = random();
        std::vector<Field> sequence{random(), random()};
        for (std::size_t n = 0; n < 160; ++n)
        {
            const Field x(n);
            sequence.push_back((a + b * x) * sequence[n] + (c + d * x) * sequence[n + 1]);
        }
        const auto prefix = std::span<const Field>(sequence).first(50);
        const auto fit = guess_polynomial_recurrence<Field>(prefix, 2, 1);
        require(fit && fit->assurance == Assurance::empirically_verified);
        require(fit->recurrence.generate(prefix, sequence.size()) == sequence);
        require(polynomial_recurrence_term_fast(fit->recurrence, prefix, sequence.size() - 1) == sequence.back());
    }
}
}

int main()
{
    check_known_sequence(catalan(100), 1, 1);
    check_known_sequence(motzkin(100), 2, 1);
    check_known_sequence(apery(100), 2, 3);
    check_validation();
    check_search_budgets();
    check_fast_term_and_poles();
    check_random_recurrences();
}
