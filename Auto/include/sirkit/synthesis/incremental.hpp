// SPDX-License-Identifier: CC0-1.0
// Mathematical reference: Wang et al., From Batch to Stream (2024), §4.
// https://doi.org/10.1145/3656418
// Learn a polynomial in (count, sum, sum of squares), optionally divided by count or count squared.
// synthesize_incremental uses only training samples for fitting, then checks distinct holdout inputs.
// IncrementalWindow maintains the fitted summary for FIFO insertion, removal and replacement.
#pragma once

#include "assurance.hpp"
#include "oracle_batch.hpp"
#include <Math/Gaussian_Elimination.cpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <deque>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sirkit::synthesis {

struct IncrementalOptions
{
    unsigned max_numerator_degree = 2;
    unsigned max_denominator_power = 2;
    std::size_t max_samples = 4'096;
    std::size_t max_sample_values = 1'000'000;
    std::size_t oracle_threads = 1;
};

template<class Field>
struct IncrementalTerm
{
    std::array<unsigned, 3> powers; // Count, sum, sum of squares.
    Field coefficient;
};

template<class Field>
class IncrementalWindow;

namespace incremental_detail {

using Powers = std::array<unsigned, 3>;

inline constexpr std::array<Powers, 10> kBasis{{
    {0, 0, 0},
    {1, 0, 0}, {0, 1, 0}, {0, 0, 1},
    {2, 0, 0}, {1, 1, 0}, {1, 0, 1}, {0, 2, 0}, {0, 1, 1}, {0, 0, 2},
}};

template<class Field>
Field monomial(const std::array<Field, 3> &values, const Powers &powers)
{
    Field result{1};
    for (std::size_t i = 0; i < powers.size(); ++i)
        for (unsigned exp = 0; exp < powers[i]; ++exp)
            result *= values[i];
    return result;
}

template<class Field>
Field count_power(Field count, unsigned power)
{
    if (power == 0) return Field{1};
    return power == 1 ? count : count * count;
}

} // namespace incremental_detail

template<class Field>
class IncrementalModel
{
public:
    IncrementalModel(std::vector<IncrementalTerm<Field>> terms, unsigned denominator_power,
                     std::optional<Field> empty_value = {})
        : terms_(std::move(terms)), denominator_power_(denominator_power), empty_value_(empty_value)
    {
        if (denominator_power_ > 2)
            throw std::invalid_argument("incremental model: denominator power exceeds two");
        for (const auto &term : terms_)
        {
            const auto [n, sum, squares] = term.powers;
            if (n > 2 || sum > 2 || squares > 2 || n + sum + squares > 2)
                throw std::invalid_argument("incremental model: numerator degree exceeds two");
            use_sum_ |= sum != 0;
            use_squares_ |= squares != 0;
        }
    }

    [[nodiscard]] std::span<const IncrementalTerm<Field>> terms() const { return terms_; }
    [[nodiscard]] unsigned denominator_power() const { return denominator_power_; }

    [[nodiscard]] std::optional<Field> evaluate(std::span<const Field> input) const
    {
        Field sum{0};
        Field squares{0};
        if (use_sum_ || use_squares_)
        {
            for (const auto value : input)
            {
                if (use_sum_) sum += value;
                if (use_squares_) squares += value * value;
            }
        }
        return evaluate_summary(input.size(), sum, squares);
    }

private:
    friend class IncrementalWindow<Field>;

    [[nodiscard]] std::optional<Field> evaluate_summary(std::size_t size, Field sum, Field squares) const
    {
        if (size == 0) return empty_value_;
        const Field count{size};
        const Field denominator = incremental_detail::count_power(count, denominator_power_);
        if (denominator == Field{0})
            throw std::domain_error("incremental model: window length is a pole in the field");
        const std::array values{count, sum, squares};
        Field numerator{0};
        for (const auto &term : terms_)
            numerator += term.coefficient * incremental_detail::monomial(values, term.powers);
        return denominator_power_ == 0 ? numerator : numerator / denominator;
    }

    std::vector<IncrementalTerm<Field>> terms_;
    unsigned denominator_power_;
    std::optional<Field> empty_value_;
    bool use_sum_ = false;
    bool use_squares_ = false;
};

template<class Field>
class IncrementalWindow
{
public:
    explicit IncrementalWindow(IncrementalModel<Field> model) : model_(std::move(model)) {}

    [[nodiscard]] std::size_t size() const { return queue_.size(); }
    [[nodiscard]] std::optional<Field> value() const { return model_.evaluate_summary(size(), sum_, squares_); }

    void push_back(Field value)
    {
        queue_.push_back(value);
        if (model_.use_sum_) sum_ += value;
        if (model_.use_squares_) squares_ += value * value;
    }

    [[nodiscard]] std::optional<Field> pop_front()
    {
        if (queue_.empty()) return std::nullopt;
        const auto value = queue_.front();
        queue_.pop_front();
        if (model_.use_sum_) sum_ -= value;
        if (model_.use_squares_) squares_ -= value * value;
        return value;
    }

    // Append before removal so a failed allocation preserves the old window.
    void slide(Field value)
    {
        if (queue_.empty()) throw std::out_of_range("incremental window: cannot slide an empty window");
        push_back(value);
        (void)pop_front();
    }

private:
    IncrementalModel<Field> model_;
    std::deque<Field> queue_;
    Field sum_{0};
    Field squares_{0};
};

template<class Field>
struct IncrementalGuess
{
    IncrementalModel<Field> model;
    Assurance assurance;
    std::size_t oracle_calls;
    std::size_t training_samples;
    std::size_t holdout_samples;
};

namespace incremental_detail {

struct Shape
{
    unsigned variables;
    unsigned numerator;
    unsigned denominator;

    [[nodiscard]] auto score() const
    {
        // Normalization by the count uses the count even if the numerator does not.
        const unsigned count_bit = denominator == 0 ? 0U : 1U;
        return std::tuple{std::popcount(variables | count_bit), numerator + denominator,
                          denominator, numerator, variables};
    }

    [[nodiscard]] bool admits(const Powers &power) const
    {
        const auto [a, b, c] = power;
        const unsigned used = (a != 0 ? 1U : 0U) | (b != 0 ? 2U : 0U) | (c != 0 ? 4U : 0U);
        return (used & variables) == used && a + b + c <= numerator;
    }
};

inline std::vector<Shape> shapes(const IncrementalOptions &options)
{
    std::vector<Shape> result;
    for (unsigned variables = 0; variables < 8; ++variables)
    {
        const unsigned max_numerator = variables == 0 ? 0 : options.max_numerator_degree;
        for (unsigned numerator = 0; numerator <= max_numerator; ++numerator)
            for (unsigned denominator = 0; denominator <= options.max_denominator_power; ++denominator)
                result.push_back({variables, numerator, denominator});
    }
    std::ranges::sort(result, {}, &Shape::score);
    return result;
}

template<class Field>
struct SpanHash
{
    std::size_t operator()(std::span<const Field> input) const
    {
        std::size_t hash = input.size();
        for (const auto value : input)
            hash ^= value.value() + std::size_t{0x9e3779b9} + (hash << 6) + (hash >> 2);
        return hash;
    }
};

template<class Field>
struct SpanEqual
{
    bool operator()(std::span<const Field> lhs, std::span<const Field> rhs) const
    {
        return std::ranges::equal(lhs, rhs);
    }
};

template<class Field>
struct Observation
{
    std::array<Field, kBasis.size()> features;
    Field count;
    Field expected;
};

template<class Field>
Observation<Field> observation(std::span<const Field> input, Field expected)
{
    const Field count{input.size()};
    Field sum{0};
    Field squares{0};
    for (const auto value : input)
    {
        sum += value;
        squares += value * value;
    }
    Observation<Field> row{{}, count, expected};
    const std::array values{count, sum, squares};
    for (std::size_t i = 0; i < kBasis.size(); ++i)
        row.features[i] = monomial(values, kBasis[i]);
    return row;
}

template<class Field>
std::optional<IncrementalModel<Field>> fit(
    const std::vector<Observation<Field>> &training, std::optional<Field> empty_value,
    const IncrementalOptions &options)
{
    const bool has_zero_count = std::ranges::any_of(training, [](const auto &row) {
        return row.count == Field{0};
    });
    for (const auto &shape : shapes(options))
    {
        std::vector<std::size_t> columns;
        for (std::size_t i = 0; i < kBasis.size(); ++i)
            if (shape.admits(kBasis[i])) columns.push_back(i);
        if (shape.denominator != 0 && has_zero_count)
            continue;

        const auto rhs_value = [&](const auto &sample) {
            return sample.expected * count_power(sample.count, shape.denominator);
        };
        const auto solve_prefix = [&](std::size_t count) {
            Matrix<Field> system(count, columns.size());
            std::vector<Field> rhs;
            rhs.reserve(count);
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto &sample = training[i];
                auto row = system.row(i);
                for (std::size_t column = 0; column < columns.size(); ++column)
                    row[column] = sample.features[columns[column]];
                rhs.push_back(rhs_value(sample));
            }
            return SolveLinearSystem(system, rhs);
        };

        // An inconsistent prefix rejects the shape. If the prefix gives a
        // unique solution, checking the remaining equations suffices.
        const auto prefix = std::min(training.size(), 2 * columns.size());
        auto solved = solve_prefix(prefix);
        if (!solved) continue;
        if (prefix < training.size())
        {
            if (solved->pivot_columns.size() != columns.size())
            {
                solved = solve_prefix(training.size());
                if (!solved) continue;
            }
            else if (!std::ranges::all_of(std::span(training).subspan(prefix), [&](const auto &sample) {
                Field value{0};
                for (std::size_t i = 0; i < columns.size(); ++i)
                    value += sample.features[columns[i]] * solved->particular[i];
                return value == rhs_value(sample);
            }))
                continue;
        }
        std::vector<IncrementalTerm<Field>> terms;
        for (std::size_t i = 0; i < columns.size(); ++i)
            if (solved->particular[i] != Field{0})
                terms.push_back({kBasis[columns[i]], solved->particular[i]});
        return IncrementalModel<Field>(std::move(terms), shape.denominator, empty_value);
    }
    return std::nullopt;
}

} // namespace incremental_detail

// Oracle accepts span<const Field>, returning Field. Field provides exact arithmetic and value().
// Empty input has a distinct result only if it was present in training. At least one nonempty
// training sample is required. Holdout rejection does not trigger another fit. oracle_threads > 1
// requires that the oracle is safe to invoke concurrently and yields the same result for each input.
template<class Field, class Oracle>
[[nodiscard]] std::optional<IncrementalGuess<Field>> synthesize_incremental(
    std::span<const std::vector<Field>> training, std::span<const std::vector<Field>> holdout,
    Oracle &&oracle, IncrementalOptions options = {})
{
    if (options.max_numerator_degree > 2 || options.max_denominator_power > 2)
        throw std::invalid_argument("incremental synthesis: supported powers are zero through two");
    if (options.oracle_threads == 0)
        throw std::invalid_argument("incremental synthesis: oracle needs at least one thread");
    if (training.size() > options.max_samples || holdout.size() > options.max_samples - training.size())
        throw std::length_error("incremental synthesis: sample count budget exceeded");
    auto remaining = options.max_sample_values;
    for (const auto group : {training, holdout})
        for (const auto &words : group)
        {
            if (words.size() > remaining)
                throw std::length_error("incremental synthesis: sample length budget exceeded");
            remaining -= words.size();
        }

    using View = std::span<const Field>;
    std::unordered_set<View, incremental_detail::SpanHash<Field>, incremental_detail::SpanEqual<Field>> seen;
    std::vector<View> train_inputs;
    for (const auto &sample : training)
    {
        const View input = sample;
        if (seen.insert(input).second) train_inputs.push_back(input);
    }
    if (std::ranges::all_of(train_inputs, [](const View input) { return input.empty(); }))
        return std::nullopt;
    const OracleBatchOptions batch{options.oracle_threads, options.max_samples};
    const auto train_answers = evaluate_oracle_batch(std::span<const View>(train_inputs), oracle, batch);

    std::vector<incremental_detail::Observation<Field>> observations;
    std::optional<Field> empty_value;
    for (std::size_t i = 0; i < train_inputs.size(); ++i)
    {
        const auto input = train_inputs[i];
        const Field expected = train_answers[i];
        if (input.empty()) empty_value = expected;
        else observations.push_back(incremental_detail::observation(input, expected));
    }

    auto model = incremental_detail::fit(observations, empty_value, options);
    if (!model) return std::nullopt;

    std::vector<View> holdout_inputs;
    std::vector<Field> predictions;
    for (const auto &sample : holdout)
    {
        const View input = sample;
        if (!seen.insert(input).second) continue;
        if (!sample.empty() && model->denominator_power() != 0 && Field{sample.size()} == Field{0})
            return std::nullopt;
        const auto prediction = model->evaluate(input);
        if (!prediction) return std::nullopt;
        holdout_inputs.push_back(input);
        predictions.push_back(*prediction);
    }
    const auto holdout_answers = evaluate_oracle_batch(std::span<const View>(holdout_inputs), oracle, batch);
    for (std::size_t i = 0; i < holdout_inputs.size(); ++i)
        if (predictions[i] != Field{holdout_answers[i]}) return std::nullopt;
    const auto assurance = holdout_inputs.empty() ? Assurance::unverified : Assurance::empirically_verified;
    return IncrementalGuess<Field>{std::move(*model), assurance, seen.size(), train_inputs.size(), holdout_inputs.size()};
}

} // namespace sirkit::synthesis
