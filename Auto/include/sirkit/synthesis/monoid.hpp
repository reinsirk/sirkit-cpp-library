// SPDX-License-Identifier: CC0-1.0
// Mathematical reference (lifting and composition): https://arxiv.org/abs/2202.12193
// API: synthesize_interval_monoid fits a bounded grammar of interval summaries.
// IntervalMonoid<K> supplies Node, e, lift, op, and extract for each supported rule.
// with_interval_monoid dispatches a learned kind to those compile-time operations.

#ifndef SIRKIT_SYNTHESIS_MONOID_HPP
#define SIRKIT_SYNTHESIS_MONOID_HPP

#include "sirkit/synthesis/assurance.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sirkit::synthesis {

enum class IntervalMonoidKind {
    sum,
    minimum,
    maximum,
    max_subarray,
    max_subarray_with_empty,
    longest_equal_run,
    balanced_parentheses,
};

namespace interval_monoid_detail {

[[nodiscard]] inline constexpr std::int64_t add(std::int64_t a, std::int64_t b)
{
    if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
        (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b)) {
        throw std::overflow_error("interval monoid: sum is outside int64_t");
    }
    return a + b;
}

template<bool Min>
struct ExtremumMonoid {
    using Node = std::optional<std::int64_t>;

    [[nodiscard]] static constexpr Node e() { return std::nullopt; }
    [[nodiscard]] static constexpr Node lift(std::int64_t x) { return x; }
    [[nodiscard]] static constexpr Node op(Node a, Node b)
    {
        if (!a) return b;
        if (!b) return a;
        if constexpr (Min) return std::min(*a, *b);
        else return std::max(*a, *b);
    }
    [[nodiscard]] static constexpr Node extract(Node x) { return x; }
};

struct SubarraySums {
    std::int64_t total = 0;
    std::int64_t prefix = 0;
    std::int64_t suffix = 0;
    std::int64_t best = 0;
    friend constexpr bool operator==(SubarraySums, SubarraySums) = default;
};

[[nodiscard]] inline constexpr SubarraySums join(SubarraySums a, SubarraySums b)
{
    return {
        add(a.total, b.total),
        std::max(a.prefix, add(a.total, b.prefix)),
        std::max(b.suffix, add(a.suffix, b.total)),
        std::max({a.best, b.best, add(a.suffix, b.prefix)}),
    };
}

} // namespace interval_monoid_detail

template<IntervalMonoidKind Kind>
struct IntervalMonoid;

template<>
struct IntervalMonoid<IntervalMonoidKind::sum> {
    using Node = std::int64_t;

    [[nodiscard]] static constexpr Node e() { return 0; }
    [[nodiscard]] static constexpr Node lift(std::int64_t x) { return x; }
    [[nodiscard]] static constexpr Node op(Node a, Node b) { return interval_monoid_detail::add(a, b); }
    [[nodiscard]] static constexpr std::optional<std::int64_t> extract(Node x) { return x; }
};

template<>
struct IntervalMonoid<IntervalMonoidKind::minimum> : interval_monoid_detail::ExtremumMonoid<true> {};

template<>
struct IntervalMonoid<IntervalMonoidKind::maximum> : interval_monoid_detail::ExtremumMonoid<false> {};

template<>
struct IntervalMonoid<IntervalMonoidKind::max_subarray> {
    using Node = std::optional<interval_monoid_detail::SubarraySums>;

    [[nodiscard]] static constexpr Node e() { return std::nullopt; }
    [[nodiscard]] static constexpr Node lift(std::int64_t x)
    {
        return interval_monoid_detail::SubarraySums{x, x, x, x};
    }
    [[nodiscard]] static constexpr Node op(Node a, Node b)
    {
        if (!a) return b;
        if (!b) return a;
        return interval_monoid_detail::join(*a, *b);
    }
    [[nodiscard]] static constexpr std::optional<std::int64_t> extract(Node x)
    {
        if (!x) return std::nullopt;
        return x->best;
    }
};

template<>
struct IntervalMonoid<IntervalMonoidKind::max_subarray_with_empty> {
    using Node = interval_monoid_detail::SubarraySums;

    [[nodiscard]] static constexpr Node e() { return {}; }
    [[nodiscard]] static constexpr Node lift(std::int64_t x)
    {
        const auto best = std::max<std::int64_t>(0, x);
        return {x, best, best, best};
    }
    [[nodiscard]] static constexpr Node op(Node a, Node b) { return interval_monoid_detail::join(a, b); }
    [[nodiscard]] static constexpr std::optional<std::int64_t> extract(Node x) { return x.best; }
};

template<>
struct IntervalMonoid<IntervalMonoidKind::longest_equal_run> {
    struct Node {
        std::int64_t size = 0;
        std::int64_t first = 0;
        std::int64_t last = 0;
        std::int64_t prefix = 0;
        std::int64_t suffix = 0;
        std::int64_t best = 0;
        friend constexpr bool operator==(Node, Node) = default;
    };

    [[nodiscard]] static constexpr Node e() { return {}; }
    [[nodiscard]] static constexpr Node lift(std::int64_t x) { return {1, x, x, 1, 1, 1}; }
    [[nodiscard]] static constexpr Node op(Node a, Node b)
    {
        if (a.size == 0) return b;
        if (b.size == 0) return a;
        const auto size = interval_monoid_detail::add(a.size, b.size);
        auto best = std::max(a.best, b.best);
        auto prefix = a.prefix;
        auto suffix = b.suffix;
        if (a.last == b.first) {
            best = std::max(best, a.suffix + b.prefix);
            if (a.prefix == a.size) prefix += b.prefix;
            if (b.suffix == b.size) suffix += a.suffix;
        }
        return {size, a.first, b.last, prefix, suffix, best};
    }
    [[nodiscard]] static constexpr std::optional<std::int64_t> extract(Node x) { return x.best; }
};

template<>
struct IntervalMonoid<IntervalMonoidKind::balanced_parentheses> {
    struct Node {
        std::int64_t total = 0;
        std::int64_t minimum_prefix = 0;
        friend constexpr bool operator==(Node, Node) = default;
    };

    [[nodiscard]] static constexpr Node e() { return {}; }
    [[nodiscard]] static constexpr Node lift(std::int64_t x)
    {
        if (x != 1 && x != -1) throw std::invalid_argument("interval monoid: parentheses must be +1 or -1");
        return {x, std::min<std::int64_t>(0, x)};
    }
    [[nodiscard]] static constexpr Node op(Node a, Node b)
    {
        using interval_monoid_detail::add;
        return {add(a.total, b.total), std::min(a.minimum_prefix, add(a.total, b.minimum_prefix))};
    }
    [[nodiscard]] static constexpr std::optional<std::int64_t> extract(Node x)
    {
        return x.total == 0 && x.minimum_prefix == 0;
    }
};

// callback.template operator()<M>() must have a common result type for every rule.
template<class Callback>
decltype(auto) with_interval_monoid(IntervalMonoidKind kind, Callback&& callback)
{
    using Kind = IntervalMonoidKind;
    switch (kind) {
    case Kind::sum: return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::sum>>();
    case Kind::minimum: return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::minimum>>();
    case Kind::maximum: return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::maximum>>();
    case Kind::max_subarray:
        return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::max_subarray>>();
    case Kind::max_subarray_with_empty:
        return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::max_subarray_with_empty>>();
    case Kind::longest_equal_run:
        return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::longest_equal_run>>();
    case Kind::balanced_parentheses:
        return std::forward<Callback>(callback).template operator()<IntervalMonoid<Kind::balanced_parentheses>>();
    }
    throw std::invalid_argument("interval monoid: unknown rule");
}

struct IntervalMonoidOptions {
    std::size_t max_samples = 4096;
    std::size_t max_input_elements = 1'000'000;
};

struct IntervalMonoidSynthesis {
    IntervalMonoidKind kind;
    Assurance assurance;
    std::size_t oracle_calls;
    std::size_t training_matches;
    std::size_t holdout_cases;
};

namespace interval_monoid_detail {

using Sample = std::span<const std::int64_t>;

struct SampleLess {
    bool operator()(Sample a, Sample b) const
    {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
    }
};

struct Observation {
    Sample input;
    std::optional<std::int64_t> output;
};

[[nodiscard]] inline bool matches(IntervalMonoidKind kind, std::span<const Observation> examples)
{
    return with_interval_monoid(kind, [&]<class Monoid> {
        using Kind = IntervalMonoidKind;
        for (const auto& example : examples) {
            auto state = Monoid::e();
            try {
                for (const auto x : example.input) {
                    if (kind == Kind::balanced_parentheses && x != 1 && x != -1) return false;
                    state = Monoid::op(state, Monoid::lift(x));
                }
            } catch (const std::overflow_error&) {
                return false;
            }
            if (Monoid::extract(state) != example.output) return false;
        }
        return true;
    });
}

} // namespace interval_monoid_detail

// Choose the first training match in increasing summary size. The holdout never
// changes the chosen rule: it can only confirm or reject it. Duplicate samples
// of the same group are evaluated once, and overlap between groups is rejected.
template<class Oracle>
[[nodiscard]] std::optional<IntervalMonoidSynthesis> synthesize_interval_monoid(
    Oracle&& oracle, std::span<const std::vector<std::int64_t>> training,
    std::span<const std::vector<std::int64_t>> holdout = {}, IntervalMonoidOptions options = {})
{
    using namespace interval_monoid_detail;
    using Kind = IntervalMonoidKind;
    if (training.empty()) throw std::invalid_argument("interval monoid: training samples are required");
    if (training.size() > options.max_samples || holdout.size() > options.max_samples - training.size()) {
        throw std::length_error("interval monoid: sample budget exceeded");
    }
    auto remaining = options.max_input_elements;
    for (const auto group : {training, holdout}) {
        for (const auto& sample : group) {
            if (sample.size() > remaining) throw std::length_error("interval monoid: element budget exceeded");
            remaining -= sample.size();
        }
    }

    std::set<Sample, SampleLess> training_keys;
    std::set<Sample, SampleLess> holdout_keys;
    for (const auto& sample : training) training_keys.emplace(sample);
    for (const auto& sample : holdout) {
        if (training_keys.contains(sample)) throw std::invalid_argument("interval monoid: holdout overlaps training");
        holdout_keys.emplace(sample);
    }
    const auto observe = [&](const auto& keys) {
        std::vector<Observation> observations;
        observations.reserve(keys.size());
        for (const auto input : keys) observations.push_back({input, std::invoke(oracle, input)});
        return observations;
    };
    const auto training_examples = observe(training_keys);
    constexpr std::array rules{
        Kind::sum, Kind::minimum, Kind::maximum, Kind::balanced_parentheses,
        Kind::max_subarray_with_empty, Kind::max_subarray, Kind::longest_equal_run,
    };
    std::optional<Kind> best;
    std::size_t count = 0;
    for (const auto rule : rules) {
        if (!matches(rule, training_examples)) continue;
        if (!best) best = rule;
        ++count;
    }
    if (!best) return std::nullopt;

    const auto holdout_examples = observe(holdout_keys);
    if (!matches(*best, holdout_examples)) return std::nullopt;
    const auto assurance = holdout_examples.empty() ? Assurance::unverified : Assurance::empirically_verified;
    return IntervalMonoidSynthesis{
        *best, assurance, training_examples.size() + holdout_examples.size(), count, holdout_examples.size(),
    };
}

// The output is one standalone header with e, lift, op, and extract in
// sirkit_synthesized_interval. It does not contain the search implementation.
[[nodiscard]] inline std::string emit_interval_monoid_cpp(IntervalMonoidKind kind)
{
    using Kind = IntervalMonoidKind;
    constexpr std::array names{
        "sum", "minimum", "maximum", "max_subarray", "max_subarray_with_empty",
        "longest_equal_run", "balanced_parentheses",
    };
    const auto index = static_cast<std::size_t>(kind);
    if (index >= names.size()) throw std::invalid_argument("interval monoid: unknown rule");
    std::string source = R"cpp(// SPDX-License-Identifier: CC0-1.0
// Generated by Sirkit Auto: sirkit::synthesis::emit_interval_monoid_cpp(kind).
// https://github.com/reinsirk/sirkit-cpp-library/blob/main/Auto/include/sirkit/synthesis/monoid.hpp
// The emitter selects a fixed C++ template for the requested interval summary.
// It writes Node, e, lift, op and extract locally without an AI service.
// Rule: sirkit::synthesis::IntervalMonoidKind::)cpp";
    source += names[index];
    source += R"cpp(
#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>

namespace sirkit_synthesized_interval {
using Int = std::int64_t;

inline Int add(Int a, Int b)
{
    if ((b > 0 && a > std::numeric_limits<Int>::max() - b) ||
        (b < 0 && a < std::numeric_limits<Int>::min() - b)) {
        throw std::overflow_error("interval monoid: sum is outside int64_t");
    }
    return a + b;
}

)cpp";
    if (kind == Kind::max_subarray || kind == Kind::max_subarray_with_empty) {
        source += R"cpp(struct SubarraySums { Int total = 0, prefix = 0, suffix = 0, best = 0; };
inline SubarraySums join(SubarraySums a, SubarraySums b)
{
    return {add(a.total, b.total), std::max(a.prefix, add(a.total, b.prefix)),
            std::max(b.suffix, add(a.suffix, b.total)),
            std::max({a.best, b.best, add(a.suffix, b.prefix)})};
}

)cpp";
    }
    switch (kind) {
    case Kind::sum:
        source += R"cpp(using Node = Int;
inline Node e() { return 0; }
inline Node lift(Int x) { return x; }
inline Node op(Node a, Node b) { return add(a, b); }
inline std::optional<Int> extract(Node x) { return x; }
)cpp";
        break;
    case Kind::minimum:
    case Kind::maximum:
        source += R"cpp(using Node = std::optional<Int>;
inline Node e() { return std::nullopt; }
inline Node lift(Int x) { return x; }
inline Node op(Node a, Node b)
{
    if (!a) return b;
    if (!b) return a;
    return std::)cpp";
        source += kind == Kind::minimum ? "min" : "max";
        source += R"cpp((*a, *b);
}
inline std::optional<Int> extract(Node x) { return x; }
)cpp";
        break;
    case Kind::max_subarray:
        source += R"cpp(using Node = std::optional<SubarraySums>;
inline Node e() { return std::nullopt; }
inline Node lift(Int x) { return SubarraySums{x, x, x, x}; }
inline Node op(Node a, Node b)
{
    if (!a) return b;
    if (!b) return a;
    return join(*a, *b);
}
inline std::optional<Int> extract(Node x)
{
    if (!x) return std::nullopt;
    return x->best;
}
)cpp";
        break;
    case Kind::max_subarray_with_empty:
        source += R"cpp(using Node = SubarraySums;
inline Node e() { return {}; }
inline Node lift(Int x)
{
    const auto best = std::max<Int>(0, x);
    return {x, best, best, best};
}
inline Node op(Node a, Node b) { return join(a, b); }
inline std::optional<Int> extract(Node x) { return x.best; }
)cpp";
        break;
    case Kind::longest_equal_run:
        source += R"cpp(struct Node { Int size = 0, first = 0, last = 0, prefix = 0, suffix = 0, best = 0; };
inline Node e() { return {}; }
inline Node lift(Int x) { return {1, x, x, 1, 1, 1}; }
inline Node op(Node a, Node b)
{
    if (a.size == 0) return b;
    if (b.size == 0) return a;
    const auto size = add(a.size, b.size);
    auto best = std::max(a.best, b.best);
    auto prefix = a.prefix;
    auto suffix = b.suffix;
    if (a.last == b.first) {
        best = std::max(best, a.suffix + b.prefix);
        if (a.prefix == a.size) prefix += b.prefix;
        if (b.suffix == b.size) suffix += a.suffix;
    }
    return {size, a.first, b.last, prefix, suffix, best};
}
inline std::optional<Int> extract(Node x) { return x.best; }
)cpp";
        break;
    case Kind::balanced_parentheses:
        source += R"cpp(struct Node { Int total = 0, minimum_prefix = 0; };
inline Node e() { return {}; }
inline Node lift(Int x)
{
    if (x != 1 && x != -1) throw std::invalid_argument("interval monoid: parentheses must be +1 or -1");
    return {x, std::min<Int>(0, x)};
}
inline Node op(Node a, Node b)
{
    return {add(a.total, b.total), std::min(a.minimum_prefix, add(a.total, b.minimum_prefix))};
}
inline std::optional<Int> extract(Node x) { return x.total == 0 && x.minimum_prefix == 0; }
)cpp";
        break;
    }
    source += "\n} // namespace sirkit_synthesized_interval\n";
    return source;
}

} // namespace sirkit::synthesis

#endif
