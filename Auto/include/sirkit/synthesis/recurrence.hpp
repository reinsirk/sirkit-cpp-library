// SPDX-License-Identifier: CC0-1.0
// Mathematical references:
// Kauers and Koutschan, Guessing with Little Data, §1.
// https://www.algebra.uni-linz.ac.at/people/mkauers/publications/kauers22.pdf
// Bostan, Gaudry and Schost, Linear Recurrences with Polynomial Coefficients, §1.
// https://specfun.inria.fr/bostan/publications/BoGaSc07.pdf
// API: fit with guess_polynomial_recurrence or search_polynomial_recurrence.
// PolynomialRecurrence stores sum_j p_j(n) a[n+j] = 0 and generates terms from a supplied prefix.

#ifndef SIRKIT_SYNTHESIS_RECURRENCE_HPP
#define SIRKIT_SYNTHESIS_RECURRENCE_HPP

#include "sirkit/synthesis/assurance.hpp"
#include "sirkit/synthesis/field.hpp"
#include "sirkit/synthesis/oracle_batch.hpp"
#include "Math/Gaussian_Elimination.cpp"
#include "Math/Linear_Recurrence.cpp"
#include "Math/Polynomial_Matrix_Product.cpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sirkit::synthesis
{
namespace detail
{
template <class Field>
void trim_polynomial(std::vector<Field> &p)
{
    while (!p.empty() && p.back() == Field{0})
    {
        p.pop_back();
    }
}

template <class Field>
Field evaluate_polynomial(const std::vector<Field> &p, Field x)
{
    Field result{0};
    for (auto it = p.rbegin(); it != p.rend(); ++it)
    {
        result = result * x + *it;
    }
    return result;
}

template <class Field>
void divide_polynomial_in_place(std::vector<Field> &numerator, const std::vector<Field> &divisor,
                                std::vector<Field> *quotient)
{
    const Field inverse = Field{1} / divisor.back();
    while (numerator.size() >= divisor.size())
    {
        const std::size_t shift = numerator.size() - divisor.size();
        const Field ratio = numerator.back() * inverse;
        if (quotient != nullptr)
        {
            (*quotient)[shift] = ratio;
        }
        for (std::size_t i = 0; i < divisor.size(); ++i)
        {
            numerator[shift + i] -= ratio * divisor[i];
        }
        trim_polynomial(numerator);
    }
}

template <class Field>
void remove_polynomial_content(std::vector<std::vector<Field>> &coefficients)
{
    auto divisor = coefficients.back();
    for (std::size_t j = 0; j + 1 < coefficients.size() && divisor.size() > 1; ++j)
    {
        auto remainder = coefficients[j];
        while (!remainder.empty())
        {
            divide_polynomial_in_place(divisor, remainder, static_cast<std::vector<Field> *>(nullptr));
            divisor.swap(remainder);
        }
    }
    if (divisor.size() <= 1)
    {
        return;
    }
    for (auto &p : coefficients)
    {
        if (p.empty())
        {
            continue;
        }
        std::vector<Field> quotient(p.size() - divisor.size() + 1, Field{0});
        divide_polynomial_in_place(p, divisor, &quotient);
        p = std::move(quotient);
    }
}
}

class RecurrencePole : public std::domain_error
{
public:
    explicit RecurrencePole(std::uint64_t recurrence_index)
        : std::domain_error("recurrence leading coefficient vanishes at index " + std::to_string(recurrence_index)),
          recurrence_index_(recurrence_index)
    {
    }

    [[nodiscard]] std::uint64_t recurrence_index() const noexcept
    {
        return recurrence_index_;
    }

private:
    std::uint64_t recurrence_index_;
};

template <class Field>
class PolynomialRecurrence
{
public:
    explicit PolynomialRecurrence(std::vector<std::vector<Field>> coefficients)
        : coefficients_(std::move(coefficients))
    {
        for (auto &p : coefficients_)
        {
            detail::trim_polynomial(p);
        }
        if (coefficients_.size() < 2 || coefficients_.back().empty())
        {
            throw std::invalid_argument("a positive-order recurrence needs a nonzero leading polynomial");
        }
        const Field inverse = Field{1} / coefficients_.back().back();
        for (auto &p : coefficients_)
        {
            degree_ = std::max(degree_, p.size());
            for (Field &coefficient : p)
            {
                coefficient *= inverse;
            }
        }
        --degree_;
    }

    [[nodiscard]] std::size_t order() const noexcept
    {
        return coefficients_.size() - 1;
    }

    [[nodiscard]] std::size_t degree() const noexcept
    {
        return degree_;
    }

    [[nodiscard]] const std::vector<std::vector<Field>> &coefficients() const noexcept
    {
        return coefficients_;
    }

    [[nodiscard]] std::vector<Field> generate(std::span<const Field> initial, std::size_t count) const
    {
        const auto prefix = initial.first(std::min(initial.size(), count));
        std::vector<Field> sequence(prefix.begin(), prefix.end());
        if (sequence.size() == count)
        {
            return sequence;
        }
        require_initial_terms(initial);
        sequence.reserve(count);
        while (sequence.size() < count)
        {
            const std::size_t n = sequence.size() - order();
            sequence.push_back(next(n, [&](std::size_t j) { return sequence[n + j]; }));
        }
        return sequence;
    }

    [[nodiscard]] Field term(std::span<const Field> initial, std::uint64_t index) const
    {
        if (index < initial.size())
        {
            return initial[static_cast<std::size_t>(index)];
        }
        require_initial_terms(initial);
        const std::size_t start = initial.size() - order();
        const auto tail = initial.last(order());
        if (degree() == 0)
        {
            std::vector<Field> coefficients(order(), Field{0});
            for (std::size_t j = 0; j < order(); ++j)
            {
                if (!coefficients_[j].empty())
                {
                    coefficients[order() - 1 - j] = Field{0} - coefficients_[j].front();
                }
            }
            return ::sirkit::LinearRecurrenceTerm<Field>(std::vector<Field>(tail.begin(), tail.end()),
                                                         coefficients, index - start);
        }

        std::vector<Field> ring(tail.begin(), tail.end());
        std::size_t oldest = 0;
        for (std::uint64_t k = initial.size();; ++k)
        {
            const auto n = k - order();
            const Field value = next(n, [&](std::size_t j) { return ring[(oldest + j) % order()]; });
            if (k == index)
            {
                return value;
            }
            ring[oldest] = value;
            oldest = (oldest + 1) % order();
        }
    }

private:
    std::vector<std::vector<Field>> coefficients_;
    std::size_t degree_ = 0;

    void require_initial_terms(std::span<const Field> initial) const
    {
        if (initial.size() < order())
        {
            throw std::invalid_argument("a recurrence needs at least order() terms to generate a new term");
        }
    }

    template <class Getter>
    Field next(std::uint64_t n, Getter get) const
    {
        const Field x(n);
        const Field denominator = detail::evaluate_polynomial(coefficients_.back(), x);
        if (denominator == Field{0})
        {
            throw RecurrencePole(n);
        }
        Field numerator{0};
        for (std::size_t j = 0; j < order(); ++j)
        {
            numerator -= detail::evaluate_polynomial(coefficients_[j], x) * get(j);
        }
        return denominator == Field{1} ? numerator : numerator / denominator;
    }
};

struct RecurrenceOptions
{
    std::size_t holdout_terms = 8;
    std::size_t max_matrix_entries = 1U << 20;
    std::size_t max_guesses = 128;
    std::size_t search_threads = 1;
};

template <class Field>
struct RecurrenceGuess
{
    PolynomialRecurrence<Field> recurrence;
    Assurance assurance;
    std::size_t training_equations;
    std::size_t holdout_equations;
    std::size_t holdout_predictions;
};

namespace detail
{
template <class Field>
std::optional<std::size_t> validate_recurrence(const PolynomialRecurrence<Field> &recurrence,
                                               std::span<const Field> sequence, std::size_t begin, std::size_t end)
{
    std::size_t predictions = 0;
    const auto &coefficients = recurrence.coefficients();
    for (std::size_t n = begin; n < end; ++n)
    {
        const Field x(n);
        Field residual{0};
        for (std::size_t j = 0; j < recurrence.order(); ++j)
        {
            residual += evaluate_polynomial(coefficients[j], x) * sequence[n + j];
        }
        const Field leading = evaluate_polynomial(coefficients.back(), x);
        residual += leading * sequence[n + recurrence.order()];
        if (residual != Field{0})
        {
            return std::nullopt;
        }
        if (leading != Field{0})
        {
            ++predictions;
        }
    }
    return predictions;
}

template <class Field>
std::optional<PolynomialRecurrence<Field>> fit_recurrence(std::span<const Field> sequence, std::size_t order,
                                                         std::size_t degree, std::size_t max_matrix_entries)
{
    const std::size_t rows = sequence.size() - order;
    const std::size_t block = degree + 1;
    const std::size_t columns = (order + 1) * block;
    if (rows > max_matrix_entries / columns)
    {
        throw std::length_error("recurrence system exceeds max_matrix_entries");
    }
    const auto make_system = [&](std::size_t row_count) {
        ::sirkit::Matrix<Field> system(row_count, columns);
        std::vector<Field> powers(block, Field{1});
        for (std::size_t n = 0; n < row_count; ++n)
        {
            const Field x(n);
            for (std::size_t k = 1; k < block; ++k)
                powers[k] = powers[k - 1] * x;
            auto row = system.row(n);
            for (std::size_t j = 0; j <= order; ++j)
                for (std::size_t k = 0; k < block; ++k)
                    row[j * block + k] = sequence[n + j] * powers[k];
        }
        return system;
    };
    // A full-rank subsystem rules out a nonzero recurrence on all samples.
    if (rows / columns >= 4 &&
        ::sirkit::GaussianElimination(make_system(2 * columns)).rank() == columns)
    {
        return std::nullopt;
    }
    const auto elimination = ::sirkit::GaussianElimination(make_system(rows), true);
    const auto &pivots = elimination.pivot_columns;
    // A free variable outside the leading block leaves that entire block zero.
    for (std::size_t free = order * block; free < columns; ++free)
    {
        if (std::binary_search(pivots.begin(), pivots.end(), free))
        {
            continue;
        }
        std::vector<std::vector<Field>> coefficients(order + 1, std::vector<Field>(block, Field{0}));
        coefficients[order][free % block] = Field{1};
        for (std::size_t row = 0; row < pivots.size(); ++row)
        {
            const auto pivot = pivots[row];
            coefficients[pivot / block][pivot % block] = Field{0} - elimination.matrix(row, free);
        }
        for (auto &p : coefficients)
        {
            trim_polynomial(p);
        }
        remove_polynomial_content(coefficients);
        PolynomialRecurrence<Field> candidate(std::move(coefficients));
        // Cancelling a factor can expose equations that it had made vacuous.
        if (validate_recurrence(candidate, sequence, 0, rows).value_or(0) > 0)
        {
            return candidate;
        }
    }
    return std::nullopt;
}
}

template <class Field>
[[nodiscard]] std::optional<RecurrenceGuess<Field>> guess_polynomial_recurrence(
    std::span<const Field> sequence, std::size_t order, std::size_t degree, RecurrenceOptions options = {})
{
    if (order == 0)
    {
        throw std::invalid_argument("recurrence order must be positive");
    }
    if (options.holdout_terms >= sequence.size() || order >= sequence.size() - options.holdout_terms)
    {
        return std::nullopt;
    }
    const std::size_t training_size = sequence.size() - options.holdout_terms;
    const std::size_t training_equations = training_size - order;
    if (degree >= training_equations / (order + 1))
    {
        return std::nullopt;
    }
    auto recurrence = detail::fit_recurrence(sequence.first(training_size), order, degree, options.max_matrix_entries);
    if (!recurrence)
    {
        return std::nullopt;
    }
    auto predictions = detail::validate_recurrence(*recurrence, sequence, training_equations, sequence.size() - order);
    if (!predictions)
    {
        return std::nullopt;
    }
    const auto assurance = *predictions == 0 ? Assurance::unverified : Assurance::empirically_verified;
    return RecurrenceGuess<Field>{std::move(*recurrence), assurance, training_equations,
                                  options.holdout_terms, *predictions};
}

template <class Field>
[[nodiscard]] std::optional<RecurrenceGuess<Field>> search_polynomial_recurrence(
    std::span<const Field> sequence, std::size_t max_order, std::size_t max_degree, RecurrenceOptions options = {})
{
    if (options.search_threads == 0)
        throw std::invalid_argument("recurrence search needs at least one thread");
    if (options.holdout_terms >= sequence.size())
    {
        return std::nullopt;
    }
    std::size_t remaining = options.max_guesses;
    const auto training_size = sequence.size() - options.holdout_terms;
    detail::OracleWorkers workers;
    for (std::size_t order = 1; order <= max_order && order < training_size; ++order)
    {
        const auto block_limit = (training_size - order) / (order + 1);
        if (block_limit == 0)
        {
            break;
        }
        const auto degree_count = std::min(max_degree, block_limit - 1) + 1;
        for (std::size_t degree = 0; degree < degree_count;)
        {
            if (remaining == 0)
            {
                throw std::length_error("recurrence search exceeds max_guesses");
            }
            // Bound the total number of matrix entries in simultaneous fits.
            // Constant and linear order-one recurrences are common. Try them
            // before starting workers or speculatively constructing larger systems.
            const auto threads = order == 1 && degree < 2 ? std::size_t{1} : options.search_threads;
            const auto batch_limit = std::min({threads, remaining, degree_count - degree});
            auto available = options.max_matrix_entries / (training_size - order) / (order + 1);
            std::size_t batch_size = 0;
            while (batch_size < batch_limit && degree + batch_size + 1 <= available)
            {
                available -= degree + batch_size + 1;
                ++batch_size;
            }
            if (batch_size <= 1)
            {
                --remaining;
                if (auto result = guess_polynomial_recurrence(sequence, order, degree++, options))
                    return result;
                continue;
            }
            struct Candidate
            {
                std::optional<RecurrenceGuess<Field>> guess;
                std::exception_ptr error;
            };
            std::vector<std::size_t> degrees(batch_size);
            for (std::size_t i = 0; i < batch_size; ++i)
                degrees[i] = degree + i;
            auto results = detail::evaluate_batch(std::span<const std::size_t>(degrees),
                [&](std::size_t candidate_degree) -> Candidate {
                    try {
                        return {guess_polynomial_recurrence(sequence, order, candidate_degree, options), {}};
                    } catch (...) {
                        return {{}, std::current_exception()};
                    }
                }, {.threads = batch_size, .max_inputs = batch_size}, &workers);
            // Select the same first success or exception as the sequential search.
            for (auto &result : results)
            {
                if (result.error) std::rethrow_exception(result.error);
                if (result.guess) return std::move(result.guess);
            }
            degree += batch_size;
            remaining -= batch_size;
        }
    }
    return std::nullopt;
}

// Uses polynomial matrix products over F_998244353. The recurrence may have degree at most 256.
[[nodiscard]] inline PrimeField<998244353> polynomial_recurrence_term_fast(
    const PolynomialRecurrence<PrimeField<998244353>> &recurrence,
    std::span<const PrimeField<998244353>> initial, std::uint64_t index)
{
    using Field = PrimeField<998244353>;
    if (recurrence.degree() == 0 || index < initial.size())
    {
        return recurrence.term(initial, index);
    }
    const std::size_t r = recurrence.order();
    if (initial.size() < r)
    {
        throw std::invalid_argument("a recurrence needs at least order() terms to generate a new term");
    }
    if (recurrence.degree() > 256)
    {
        throw std::length_error("fast recurrence evaluation supports degree at most 256");
    }

    using Polynomial = std::vector<std::int64_t>;
    using Matrix = std::vector<std::vector<Polynomial>>;
    const auto &p = recurrence.coefficients();
    const auto lift = [](const std::vector<Field> &coefficients, bool negate) {
        Polynomial result;
        result.reserve(coefficients.size());
        for (const Field x : coefficients)
        {
            const auto value = static_cast<std::int64_t>(x.value());
            result.push_back(negate ? -value : value);
        }
        return result;
    };
    const auto denominator = lift(p.back(), false);
    Matrix matrix(r + 1, std::vector<Polynomial>(r + 1));
    for (std::size_t j = 0; j + 1 < r; ++j)
    {
        matrix[j + 1][j] = denominator;
    }
    for (std::size_t j = 0; j < r; ++j)
    {
        matrix[j][r - 1] = lift(p[j], true);
    }
    matrix[r][r] = denominator;

    const std::uint64_t start = initial.size() - r;
    const auto first = static_cast<std::int64_t>(start % Field::modulus);
    const std::uint64_t count = index - initial.size() + 1;
    const auto product = ::sirkit::polynomial_matrix_interval_product(matrix, first, count);
    if (product[r][r] == 0)
    {
        // The first pole is within one period. A prefix product is zero exactly
        // when that prefix contains at least one pole.
        const Matrix scalar{{denominator}};
        std::uint64_t low = 1;
        std::uint64_t high = std::min(count, std::uint64_t{Field::modulus});
        while (low < high)
        {
            const auto mid = low + (high - low) / 2;
            if (::sirkit::polynomial_matrix_interval_product(scalar, first, mid)[0][0] == 0)
            {
                high = mid;
            }
            else
            {
                low = mid + 1;
            }
        }
        throw RecurrencePole(start + low - 1);
    }
    Field result{0};
    const auto tail = initial.last(r);
    for (std::size_t j = 0; j < r; ++j)
    {
        result += tail[j] * Field{product[j][r - 1]};
    }
    return result / Field{product[r][r]};
}
}

#endif
