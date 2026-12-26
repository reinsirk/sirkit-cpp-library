// SPDX-License-Identifier: CC0-1.0
// 整数列の自動DP。例: recover_array_dp<Field>(polynomial_values(), brute)
// brute は空列も含め std::span<const std::int64_t> を受け取り、素数法の Field を返す。
// polynomial_values() は検算で次数を推定する。自動推定では列ごとに max_degree まで試す。
// finite_values({-1, 2, 9}) は有限集合、polynomial_values(d) は次数 d 以下の遷移を仮定する。
// 複数列は polynomial_values<2>({1, 1}) のように指定し、各項を std::array<std::int64_t, 2> にする。
// result.automaton.evaluate(values) で評価し、render_array_dp_header で提出用の評価器を出力する。
// 検算は経験的な一致のみ。補間では負数も照会する。並列時は同時呼び出しが可能な brute を使う。
#pragma once

#include "render_header.hpp"
#include "weighted_automaton.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace sirkit::synthesis
{
struct ArrayDpOptions
{
    std::size_t max_oracle_calls = 1'000'000;
    std::size_t oracle_threads = 1;
    std::size_t max_query_length = 12;
    std::size_t verification_queries = 16;
    std::uint64_t seed = 0;
    std::size_t max_degree = 8;
};

template <std::size_t K>
class ArrayDpDomain
{
    static_assert(K >= 1);

public:
    using value_type = std::conditional_t<K == 1, std::int64_t, std::array<std::int64_t, K>>;

    static auto coordinates(value_type &value)
    {
        if constexpr (K == 1)
            return std::span<std::int64_t, 1>(&value, 1);
        else
            return std::span(value);
    }

    explicit ArrayDpDomain(std::initializer_list<value_type> items)
    {
        if (items.size() == 0 || items.size() > 256)
            throw std::invalid_argument("array DP: expected 1 to 256 symbols");
        for (auto item : items)
        {
            if (std::find(samples_.begin(), samples_.end(), item) != samples_.end())
                throw std::invalid_argument("array DP: duplicate symbol");
            samples_.push_back(item);
        }
    }

    explicit ArrayDpDomain(std::array<std::size_t, K> degrees) : polynomial_(true)
    {
        std::size_t count = 1;
        for (std::size_t axis = 0; axis < K; ++axis)
        {
            if (degrees[axis] >= 256 / count)
                throw std::invalid_argument("array DP: sample grid exceeds 256 symbols");
            widths_[axis] = degrees[axis] + 1;
            count *= widths_[axis];
        }
        samples_.resize(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            auto index = i;
            for (std::size_t axis = 0; axis < K; ++axis)
            {
                coordinates(samples_[i])[axis] = index % widths_[axis];
                index /= widths_[axis];
            }
        }
    }

    [[nodiscard]] bool polynomial() const { return polynomial_; }
    [[nodiscard]] const auto &widths() const { return widths_; }
    [[nodiscard]] std::span<const value_type> samples() const { return samples_; }

private:
    bool polynomial_ = false;
    std::array<std::size_t, K> widths_{};
    std::vector<value_type> samples_;
};

template <std::size_t K = 1>
[[nodiscard]] auto finite_values(std::initializer_list<typename ArrayDpDomain<K>::value_type> values)
{
    return ArrayDpDomain<K>(values);
}

template <std::size_t K>
[[nodiscard]] auto polynomial_values(std::array<std::size_t, K> degrees)
{
    return ArrayDpDomain<K>(degrees);
}

[[nodiscard]] inline auto polynomial_values(std::size_t degree)
{
    return polynomial_values<1>({degree});
}

// Keep the search request distinct from a fitted domain, including degree zero.
template <std::size_t K>
struct AutoPolynomialValues
{
    using value_type = typename ArrayDpDomain<K>::value_type;
};

template <std::size_t K = 1>
[[nodiscard]] constexpr AutoPolynomialValues<K> polynomial_values()
{
    return {};
}

template <class Field, std::size_t K>
class ArrayDp
{
    using Domain = ArrayDpDomain<K>;

public:
    using value_type = typename Domain::value_type;

    ArrayDp(const Domain &domain, const WeightedAutomaton<Field> &model)
        : domain_(domain), initial_(model.initial().begin(), model.initial().end()),
          final_(model.final().begin(), model.final().end())
    {
        const auto symbols = domain.samples().size();
        if (model.transitions().size() != symbols)
            throw std::invalid_argument("array DP: unexpected alphabet size");
        for (const auto &matrix : model.transitions())
            coefficients_.insert(coefficients_.end(), matrix.values().begin(), matrix.values().end());
        if (!domain.polynomial()) return;

        // Equally spaced Newton interpolation. Entries at digit j become
        // coefficients of x(x-1)...(x-j+1). Apply this along each grid axis.
        const auto area = state_count() * state_count();
        std::size_t stride = 1;
        for (const auto width : domain.widths())
        {
            for (std::size_t order = 1; order < width; ++order)
            {
                const Field inverse = Field{1} / Field(order);
                for (std::size_t i = symbols; i-- > 0;)
                    if (i / stride % width >= order)
                        for (std::size_t j = i * area; j < (i + 1) * area; ++j)
                            coefficients_[j] = (coefficients_[j] - coefficients_[j - stride * area]) * inverse;
            }
            stride *= width;
        }
    }

    [[nodiscard]] std::size_t state_count() const { return initial_.size(); }
    [[nodiscard]] const Domain &domain() const { return domain_; }
    [[nodiscard]] std::span<const Field> initial() const { return initial_; }
    [[nodiscard]] std::span<const Field> final() const { return final_; }
    [[nodiscard]] std::span<const Field> coefficients() const { return coefficients_; }

    [[nodiscard]] Field evaluate(std::span<const value_type> values) const
    {
        const auto n = state_count();
        auto state = initial_;
        std::vector<Field> next(n), weights(domain_.samples().size());
        for (auto item : values)
        {
            std::fill(next.begin(), next.end(), Field{0});
            const auto apply = [&](std::size_t symbol, Field factor) {
                for (std::size_t i = 0; i < n; ++i)
                {
                    const auto value = state[i] * factor;
                    for (std::size_t j = 0; j < n; ++j)
                        next[j] += value * coefficients_[(symbol * n + i) * n + j];
                }
            };
            if (!domain_.polynomial())
            {
                const auto symbols = domain_.samples();
                const auto found = std::find(symbols.begin(), symbols.end(), item);
                if (found == symbols.end())
                    throw std::invalid_argument("array DP: unknown symbol");
                apply(found - symbols.begin(), Field{1});
            }
            else
            {
                weights[0] = Field{1};
                std::size_t stride = 1;
                for (std::size_t axis = 0; axis < K; ++axis)
                {
                    const Field x(Domain::coordinates(item)[axis]);
                    const auto end = stride * domain_.widths()[axis];
                    for (std::size_t j = stride; j < end; ++j)
                        weights[j] = weights[j - stride] * (x - Field(j / stride - 1));
                    stride = end;
                }
                for (std::size_t j = 0; j < weights.size(); ++j)
                    if (weights[j] != Field{0}) apply(j, weights[j]);
            }
            state.swap(next);
        }
        return weighted_detail::weighted_output<Field>(state, final_);
    }

private:
    Domain domain_;
    std::vector<Field> initial_, final_, coefficients_;
};

template <class Field, std::size_t K>
struct ArrayDpRecovery
{
    ArrayDp<Field, K> automaton;
    Assurance assurance;
    std::size_t oracle_calls;
    std::size_t maximum_query_length;
};

namespace array_dp_detail
{
template <weighted_detail::Modular Field, std::size_t K, class Oracle>
[[nodiscard]] ArrayDpRecovery<Field, K> learn(
    const ArrayDpDomain<K> &domain, Oracle &brute, const ArrayDpOptions &options)
{
    using Domain = ArrayDpDomain<K>;
    using Item = typename Domain::value_type;
    const auto modulus = weighted_detail::modulus<Field>();
    if (!detail::prime_modulus(modulus))
        throw std::invalid_argument("array DP: expected a prime modulus");
    for (const auto width : domain.widths())
        if (width > modulus) throw std::invalid_argument("array DP: degree must be below the modulus");

    std::string alphabet;
    for (std::size_t i = 0; i < domain.samples().size(); ++i)
        alphabet.push_back(static_cast<char>(i));
    const auto decode = [&](std::string_view word) {
        std::vector<Item> input;
        input.reserve(word.size());
        for (unsigned char index : word)
            input.push_back(domain.samples()[index]);
        return std::invoke(brute, std::span<const Item>(input));
    };
    auto learned = recover_weighted_automaton<Field>(alphabet, decode,
        {.max_oracle_calls = options.max_oracle_calls, .seed = options.seed,
         .oracle_threads = options.oracle_threads, .max_query_length = options.max_query_length});
    return {ArrayDp<Field, K>(domain, learned.automaton), learned.assurance,
            learned.oracle_calls, learned.maximum_query_length};
}

// Each candidate sees the same probes. Replay the seed and retain only the answers.
// Only a disagreement triggers a retry. Errors from brute must reach the caller.
template <class Field, std::size_t K, class Oracle>
bool matches(ArrayDpRecovery<Field, K> &result, Oracle &brute, const ArrayDpOptions &options,
             std::vector<Field> &answers)
{
    using Domain = ArrayDpDomain<K>;
    if (!result.automaton.domain().polynomial() || options.max_query_length == 0)
        return true;
    if (options.verification_queries - answers.size() > options.max_oracle_calls - result.oracle_calls)
        throw std::length_error("array DP: verification exceeds oracle call budget");
    std::mt19937_64 random(options.seed);
    const auto limit = std::min<std::size_t>(options.max_query_length, 12);
    for (std::size_t trial = 0; trial < options.verification_queries; ++trial)
    {
        std::vector<typename Domain::value_type> input(1 + trial % limit);
        for (auto &item : input)
            for (auto &x : Domain::coordinates(item))
                x = trial == 0 ? -1 : static_cast<std::int64_t>(random() % 513) - 256;
        if (trial == answers.size())
        {
            answers.push_back(std::invoke(brute, std::span<const typename Domain::value_type>(input)));
            ++result.oracle_calls;
            result.maximum_query_length = std::max(result.maximum_query_length, input.size());
        }
        if (result.automaton.evaluate(input) != answers[trial])
            return false;
    }
    return true;
}
} // namespace array_dp_detail

template <weighted_detail::Modular Field, std::size_t K, class Oracle>
[[nodiscard]] ArrayDpRecovery<Field, K> recover_array_dp(
    const ArrayDpDomain<K> &domain, Oracle &&brute, ArrayDpOptions options = {})
{
    auto result = array_dp_detail::learn<Field>(domain, brute, options);
    std::vector<Field> answers;
    if (!array_dp_detail::matches(result, brute, options, answers))
        throw std::domain_error("array DP: interpolation failed verification");
    return result;
}

template <weighted_detail::Modular Field, std::size_t K, class Oracle>
[[nodiscard]] ArrayDpRecovery<Field, K> recover_array_dp(
    AutoPolynomialValues<K>, Oracle &&brute, ArrayDpOptions options = {})
{
    if (options.verification_queries == 0 || options.max_query_length == 0)
        throw std::invalid_argument("array DP: automatic degree search requires nonempty verification inputs");

    // A grid uses product(degree[i]+1) symbols, at least 1 + sum(degree[i]).
    const std::size_t modulus = weighted_detail::modulus<Field>();
    const auto cap = std::min({options.max_degree, modulus - 1, std::size_t{255}});
    std::array<std::size_t, K> degrees{};
    std::vector<Field> answers;
    std::size_t calls = 0, longest = 0;
    std::optional<ArrayDpRecovery<Field, K>> accepted;
    const auto search = [&](auto &self, std::size_t axis, std::size_t remaining,
                            std::size_t grid_size) -> bool {
        if (axis == K)
        {
            auto budget = options;
            budget.max_oracle_calls -= calls;
            auto result = array_dp_detail::learn<Field>(polynomial_values(degrees), brute, budget);
            result.oracle_calls += calls;
            result.maximum_query_length = std::max(longest, result.maximum_query_length);
            if (array_dp_detail::matches(result, brute, options, answers))
            {
                accepted.emplace(std::move(result));
                return true;
            }
            calls = result.oracle_calls;
            longest = result.maximum_query_length;
            return false;
        }
        const auto later = (K - axis - 1) * cap;
        const auto first = remaining > later ? remaining - later : 0;
        const auto last = std::min({remaining, cap, 256 / grid_size - 1});
        for (auto d = first; d <= last; ++d)
        {
            degrees[axis] = d;
            if (self(self, axis + 1, remaining - d, grid_size * (d + 1)))
                return true;
        }
        return false;
    };
    for (std::size_t sum = 0; sum <= std::min<std::size_t>(255, K * cap); ++sum)
        if (search(search, 0, sum, 1))
            return std::move(*accepted);
    throw std::domain_error("array DP: no verified polynomial within max_degree and the 256-symbol grid");
}

template <class Field, std::size_t K>
void render_array_dp_header(int argc, char **argv, const ArrayDp<Field, K> &model)
{
    const auto numbers = [](const auto &range) {
        std::string result;
        for (const auto &value : range)
            result += std::to_string(weighted_detail::residue(value)) + ",";
        return result;
    };
    std::string symbols, widths;
    for (auto item : model.domain().samples())
    {
        if constexpr (K > 1) symbols += "{";
        for (const auto x : ArrayDpDomain<K>::coordinates(item))
            symbols += x == std::numeric_limits<std::int64_t>::min() ?
                "(-9223372036854775807LL-1)," : std::to_string(x) + "LL,";
        if constexpr (K > 1) symbols += "},";
    }
    for (auto width : model.domain().widths())
        widths += std::to_string(width) + ",";
    render_header(argc, argv, {{"DIM", std::to_string(K)},
                               {"POLYNOMIAL", model.domain().polynomial() ? "1" : "0"},
                               {"MOD", std::to_string(weighted_detail::modulus<Field>())},
                               {"WIDTHS", widths},
                               {"SYMBOLS", symbols},
                               {"COUNT", std::to_string(model.domain().samples().size())},
                               {"STATES", std::to_string(model.state_count())},
                               {"INITIAL", numbers(model.initial())},
                               {"FINAL", numbers(model.final())},
                               {"COEFFICIENTS", numbers(model.coefficients())}});
}
} // namespace sirkit::synthesis
