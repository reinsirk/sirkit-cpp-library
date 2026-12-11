// SPDX-License-Identifier: CC0-1.0
// Mathematical references: Ben-Or and Tiwari, STOC 1988, https://doi.org/10.1145/62212.62241
// Massey, IEEE TIT 1969, https://doi.org/10.1109/TIT.1969.1054260
#ifndef SIRKIT_SYNTHESIS_SPARSE_INTERPOLATION_HPP
#define SIRKIT_SYNTHESIS_SPARSE_INTERPOLATION_HPP

#include "assurance.hpp"
#include "oracle_batch.hpp"

#include <Math/Berlekamp_Massey.cpp>
#include <Math/Modular_Arithmetic.cpp>
#include <Math/Polynomial_Factorization.cpp>
#include <Math/Primitive_Root.cpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sirkit::synthesis
{
struct SparseInterpolationOptions
{
    bool assume_bounds = false;
    std::size_t verification_queries = 0;
    std::uint64_t seed = 0;
    std::size_t max_oracle_calls = 1024;
    std::size_t max_terms = 128;
    std::size_t max_baby_steps = 65'536;
    std::size_t oracle_threads = 1;
};

template <class Field>
struct SparseTerm
{
    std::vector<std::uint32_t> exponents;
    Field coefficient;
};

template <class Field>
struct SparseInterpolationResult
{
    std::vector<SparseTerm<Field>> terms;
    std::size_t variable_count = 0;
    Assurance assurance = Assurance::unverified;
    std::size_t oracle_calls = 0;
    std::size_t verification_calls = 0;

    [[nodiscard]] Field evaluate(std::span<const Field> point) const
    {
        if (point.size() != variable_count)
        {
            throw std::invalid_argument("interpolate_sparse: point dimension mismatch");
        }
        Field result{0};
        for (const auto &term : terms)
        {
            if (term.exponents.size() != point.size())
            {
                throw std::invalid_argument("interpolate_sparse: term dimension mismatch");
            }
            auto value = term.coefficient;
            for (std::size_t axis = 0; axis < point.size(); ++axis)
            {
                value *= point[axis].pow(term.exponents[axis]);
            }
            result += value;
        }
        return result;
    }

    [[nodiscard]] Field evaluate(Field point) const
    {
        return evaluate(std::span<const Field>(&point, 1));
    }
};

namespace detail
{
// Reuse the same bounded baby-step table for every root. The geometric curve
// uses a generator, so every residue encodes at most one exponent in the box.
template <class Field>
class SparseExponentDecoder
{
public:
    SparseExponentDecoder(Field generator, std::uint64_t capacity, std::size_t max_baby_steps)
        : capacity_(capacity), width_(1)
    {
        while (std::uint64_t{width_} * width_ < capacity_)
        {
            ++width_;
        }
        if (width_ > max_baby_steps)
        {
            throw std::length_error("interpolate_sparse: baby-step budget exceeded");
        }
        baby_steps_.reserve(width_);
        Field power{1};
        for (std::uint32_t step = 0; step < width_; ++step)
        {
            baby_steps_.emplace(power.value(), step);
            power *= generator;
        }
        inverse_stride_ = Field{1} / power;
    }

    [[nodiscard]] std::optional<std::uint32_t> decode(Field root) const
    {
        for (std::uint64_t offset = 0; offset < capacity_; offset += width_)
        {
            const auto step = baby_steps_.find(root.value());
            if (step != baby_steps_.end() && offset + step->second < capacity_)
            {
                return static_cast<std::uint32_t>(offset + step->second);
            }
            root *= inverse_stride_;
        }
        return std::nullopt;
    }

private:
    std::uint64_t capacity_;
    std::uint32_t width_;
    Field inverse_stride_{1};
    std::unordered_map<std::uint32_t, std::uint32_t> baby_steps_;
};

template <class Field>
[[nodiscard]] std::vector<Field> sparse_characteristic(const std::vector<Field> &samples)
{
    const auto recurrence = ::sirkit::BerlekampMassey(samples);
    std::vector<Field> characteristic(recurrence.size() + 1, Field{0});
    characteristic.back() = Field{1};
    for (std::size_t offset = 0; offset < recurrence.size(); ++offset)
    {
        characteristic[recurrence.size() - 1 - offset] = Field{0} - recurrence[offset];
    }
    return characteristic;
}

template <class Field>
[[nodiscard]] std::optional<std::vector<Field>> sparse_nonzero_roots(const std::vector<Field> &characteristic, std::uint64_t seed)
{
    const auto order = characteristic.size() - 1;
    if (order == 0)
    {
        return std::vector<Field>{};
    }
    if (characteristic.front() == Field{0})
    {
        return std::nullopt;
    }
    if (order == 1)
    {
        return std::vector<Field>{Field{0} - characteristic.front()};
    }
    if (order == 2 && Field::modulus != 2)
    {
        const Field linear = characteristic[1];
        const Field discriminant = linear * linear - Field{4} * characteristic[0];
        const auto square_root = ::sirkit::ModSqrt(discriminant.value(), Field::modulus);
        if (!square_root || *square_root == 0)
            return std::nullopt;
        const Field half{(std::uint64_t{Field::modulus} + 1) / 2};
        const Field root{*square_root};
        return std::vector<Field>{(root - linear) * half, (Field{0} - root - linear) * half};
    }
    std::vector<std::uint32_t> coefficients;
    coefficients.reserve(characteristic.size());
    for (const auto coefficient : characteristic)
    {
        coefficients.push_back(coefficient.value());
    }
    const auto factors = ::sirkit::factor_polynomial(coefficients, Field::modulus, seed);
    if (factors.factors.size() != order)
    {
        return std::nullopt;
    }
    std::vector<Field> roots;
    roots.reserve(order);
    for (const auto &factor : factors.factors)
    {
        if (factor.multiplicity != 1 || factor.coefficients.size() != 2)
        {
            return std::nullopt;
        }
        roots.push_back(Field{0} - Field{factor.coefficients.front()});
    }
    return roots;
}

template <class Field>
[[nodiscard]] Field sparse_coefficient(Field root, const std::vector<Field> &characteristic, const std::vector<Field> &samples)
{
    // Evaluate the functional z^k -> samples[k] on the Lagrange polynomial
    // characteristic(z) / ((z-root) * characteristic'(root)).
    Field quotient_coefficient{0};
    Field numerator{0};
    Field denominator{0};
    for (std::size_t power = characteristic.size() - 1; power > 0; --power)
    {
        quotient_coefficient = characteristic[power] + root * quotient_coefficient;
        numerator += samples[power - 1] * quotient_coefficient;
        denominator = root * denominator + quotient_coefficient;
    }
    return numerator / denominator;
}

[[nodiscard]] inline std::vector<std::uint32_t> sparse_decode_monomial(std::uint32_t code, std::span<const std::uint32_t> degree_bounds)
{
    std::vector<std::uint32_t> exponents;
    exponents.reserve(degree_bounds.size());
    for (const auto degree : degree_bounds)
    {
        const auto radix = degree + 1;
        exponents.push_back(code % radix);
        code /= radix;
    }
    return exponents;
}

inline void sparse_increment_point(std::vector<std::uint32_t> &digits, std::uint32_t modulus)
{
    for (auto &digit : digits)
    {
        if (digit < modulus - 1)
        {
            ++digit;
            return;
        }
        digit = 0;
    }
}

template <class Field, class Oracle>
[[nodiscard]] bool sparse_verify(SparseInterpolationResult<Field> &result, Oracle &oracle, const SparseInterpolationOptions &options,
                                 const std::set<std::vector<std::uint32_t>> &training_points)
{
    if (options.verification_queries == 0)
    {
        return true;
    }
    std::mt19937_64 engine(options.seed);
    std::uniform_int_distribution<std::uint32_t> residue(0, Field::modulus - 1);
    std::vector<std::uint32_t> digits(result.variable_count);
    for (auto &digit : digits)
    {
        digit = residue(engine);
    }
    const auto initial = digits;
    std::vector<Field> point(digits.size());
    // Visit each field tuple at most once. Excluding training tuples keeps the
    // checks disjoint even if the geometric evaluation points cycle.
    do
    {
        if (!training_points.contains(digits))
        {
            for (std::size_t axis = 0; axis < digits.size(); ++axis)
            {
                point[axis] = Field{digits[axis]};
            }
            ++result.oracle_calls;
            ++result.verification_calls;
            if (!(result.evaluate(std::span<const Field>(point)) == std::invoke(oracle, std::span<const Field>(point))))
            {
                return false;
            }
            if (result.verification_calls == options.verification_queries)
            {
                return true;
            }
        }
        sparse_increment_point(digits, Field::modulus);
    }
    while (digits != initial);
    throw std::length_error("interpolate_sparse: insufficient unused verification points");
}
} // namespace detail

// Interpolate over an exact prime field. Formal exponents must lie in the
// inclusive degree box and the product of its radices must be at most p-1.
// A returned model is proved under caller-asserted term/degree bounds. Without
// that assertion, validation determines whether the model has empirical evidence.
// Return nullopt on inconsistency, invalid_argument on a colliding degree box,
// and length_error when a configured budget or the validation domain is exhausted.
template <class Field, class Oracle>
[[nodiscard]] std::optional<SparseInterpolationResult<Field>> interpolate_sparse(
    std::span<const std::uint32_t> degree_bounds, std::size_t term_bound, Oracle &&oracle,
    SparseInterpolationOptions options = {})
{
    static_assert(Field::modulus >= 2, "interpolate_sparse requires a prime field");
    if (options.oracle_threads == 0)
    {
        throw std::invalid_argument("interpolate_sparse: oracle_threads must be positive");
    }
    std::uint64_t capacity = 1;
    for (const auto degree : degree_bounds)
    {
        const auto radix = std::uint64_t{degree} + 1;
        if (capacity > (std::uint64_t{Field::modulus} - 1) / radix)
        {
            throw std::invalid_argument("interpolate_sparse: degree box collides modulo p-1");
        }
        capacity *= radix;
    }
    const auto limit = std::min<std::uint64_t>(term_bound, capacity);
    const auto sample_count = 2 * limit;
    // The first coordinate uses g itself. With zero variables there is only
    // one input. In either case, sample queries beyond the period are redundant.
    const std::uint64_t period = degree_bounds.empty() ? 1 : Field::modulus - 1;
    const auto query_count = std::min(sample_count, period);
    if (limit > options.max_terms || sample_count > std::numeric_limits<std::size_t>::max() ||
        query_count > options.max_oracle_calls || options.verification_queries > options.max_oracle_calls - query_count)
    {
        throw std::length_error("interpolate_sparse: sample or term budget exceeded");
    }
    SparseInterpolationResult<Field> result;
    result.variable_count = degree_bounds.size();
    std::set<std::vector<std::uint32_t>> training_points;
    if (limit != 0)
    {
        static const std::uint64_t primitive_root = ::sirkit::primitive_root(Field::modulus);
        const Field generator{primitive_root};
        std::vector<Field> point(degree_bounds.size(), Field{1});
        std::vector<Field> ratio;
        ratio.reserve(degree_bounds.size());
        std::uint64_t multiplier = 1;
        for (const auto degree : degree_bounds)
        {
            ratio.push_back(generator.pow(multiplier));
            multiplier *= std::uint64_t{degree} + 1;
        }
        std::vector<Field> samples;
        samples.reserve(static_cast<std::size_t>(sample_count));
        const auto batch_size = std::min(static_cast<std::size_t>(query_count),
                                         std::max(std::size_t{64}, options.oracle_threads));
        std::vector<std::vector<Field>> batch;
        detail::OracleWorkers workers;
        if (options.oracle_threads > 1) batch.reserve(batch_size);
        for (std::uint64_t index = 0; index < query_count; ++index)
        {
            if (options.verification_queries != 0)
            {
                std::vector<std::uint32_t> digits;
                digits.reserve(point.size());
                for (const auto value : point)
                {
                    digits.push_back(value.value());
                }
                training_points.insert(std::move(digits));
            }
            if (options.oracle_threads == 1)
            {
                samples.push_back(std::invoke(oracle, std::span<const Field>(point)));
            }
            else
            {
                batch.push_back(point);
                if (batch.size() == batch_size || index + 1 == query_count)
                {
                    const auto values = detail::evaluate_batch(std::span<const std::vector<Field>>(batch),
                        [&](const std::vector<Field> &input) -> Field {
                            return std::invoke(oracle, std::span<const Field>(input));
                        }, {.threads = options.oracle_threads, .max_inputs = options.max_oracle_calls}, &workers);
                    samples.insert(samples.end(), values.begin(), values.end());
                    batch.clear();
                }
            }
            for (std::size_t axis = 0; axis < point.size(); ++axis)
            {
                point[axis] *= ratio[axis];
            }
        }
        result.oracle_calls += static_cast<std::size_t>(query_count);
        for (std::uint64_t index = query_count; index < sample_count; ++index)
        {
            samples.push_back(samples[static_cast<std::size_t>(index % query_count)]);
        }
        const auto characteristic = detail::sparse_characteristic(samples);
        if (characteristic.size() - 1 > limit)
        {
            return std::nullopt;
        }
        const auto roots = detail::sparse_nonzero_roots(characteristic, options.seed);
        if (!roots)
        {
            return std::nullopt;
        }
        std::vector<Field> recovered(samples.size(), Field{0});
        if (!roots->empty())
        {
            const detail::SparseExponentDecoder<Field> decoder(generator, capacity, options.max_baby_steps);
            result.terms.reserve(roots->size());
            for (const auto root : *roots)
            {
                const auto code = decoder.decode(root);
                if (!code)
                {
                    return std::nullopt;
                }
                const auto coefficient = detail::sparse_coefficient(root, characteristic, samples);
                if (coefficient == Field{0})
                {
                    return std::nullopt;
                }
                result.terms.push_back({detail::sparse_decode_monomial(*code, degree_bounds), coefficient});
                auto value = coefficient;
                for (auto &term : recovered)
                {
                    term += value;
                    value *= root;
                }
            }
        }
        if (recovered != samples)
        {
            return std::nullopt;
        }
        std::ranges::sort(result.terms, {}, &SparseTerm<Field>::exponents);
    }
    if (!detail::sparse_verify(result, oracle, options, training_points))
    {
        return std::nullopt;
    }
    result.assurance = options.assume_bounds ? Assurance::proven
                      : result.verification_calls != 0 ? Assurance::empirically_verified
                                                        : Assurance::unverified;
    return result;
}

template <class Field, class Oracle>
[[nodiscard]] std::optional<SparseInterpolationResult<Field>> interpolate_sparse(
    std::uint32_t degree_bound, std::size_t term_bound, Oracle &&oracle, SparseInterpolationOptions options = {})
{
    return interpolate_sparse<Field>(std::span<const std::uint32_t>(&degree_bound, 1), term_bound,
                                     [&](std::span<const Field> point) { return std::invoke(oracle, point.front()); }, options);
}
} // namespace sirkit::synthesis
#endif
