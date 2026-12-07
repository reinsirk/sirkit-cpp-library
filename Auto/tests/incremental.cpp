// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/incremental.hpp>

#include <cassert>
#include <random>

namespace {

using namespace sirkit::synthesis;
using Field = PrimeField<998244353>;
using Samples = std::vector<std::vector<Field>>;

Samples samples(std::mt19937 &random, std::size_t count)
{
    Samples result;
    for (std::size_t i = 0; i < count; ++i)
    {
        std::vector<Field> input(1 + random() % 9);
        for (auto &value : input) value = int(random() % 129) - 64;
        result.push_back(std::move(input));
    }
    return result;
}

Field sum(std::span<const Field> values)
{
    Field result;
    for (const auto value : values) result += value;
    return result;
}

Field variance(std::span<const Field> values)
{
    if (values.empty()) return 0;
    const Field count{values.size()};
    const Field mean = sum(values) / count;
    Field centered_squares;
    for (const auto value : values)
        centered_squares += (value - mean) * (value - mean);
    return centered_squares / count;
}

template<class Exception, class Callback>
void check_throws(Callback callback)
{
    bool caught = false;
    try { callback(); }
    catch (const Exception &) { caught = true; }
    assert(caught);
}

void learn_sum()
{
    const Samples train{{}, {1}, {9}, {-5, 1}, {1}};
    const Samples test{{1}, {20, 15, 2}, {20, 15, 2}};
    auto oracle_calls = 0;
    const auto guessed = synthesize_incremental<Field>(train, test, [&](std::span<const Field> values) {
        ++oracle_calls;
        return sum(values);
    });
    assert(guessed && guessed->assurance == Assurance::empirically_verified);
    assert(guessed->oracle_calls == 5 && oracle_calls == 5);
    assert(guessed->training_samples == 4 && guessed->holdout_samples == 1);
    assert(guessed->model.denominator_power() == 0);
    const auto terms = guessed->model.terms();
    assert(terms.size() == 1);
    assert((terms.front().powers == std::array<unsigned, 3>{0, 1, 0}));
    assert(terms.front().coefficient == Field(1));
    assert(guessed->model.evaluate({}) == Field(0));

    IncrementalWindow<Field> window(guessed->model);
    assert(window.value() == Field(0) && !window.pop_front());
    check_throws<std::out_of_range>([&] { window.slide(3); });
    window.push_back(-2);
    window.push_back(8);
    assert(window.value() == Field(6));
    assert(window.pop_front() == Field(-2));
    window.slide(12);
    assert(window.size() == 1 && window.value() == Field(12));
    assert(window.pop_front() == Field(12) && window.value() == Field(0));
}

void learn_variance_and_polynomial()
{
    std::mt19937 random(614938);
    const auto train = samples(random, 128);
    const auto test = samples(random, 77);

    const auto fitted_variance = synthesize_incremental<Field>(train, test, variance);
    assert(fitted_variance && fitted_variance->assurance == Assurance::empirically_verified);
    assert(fitted_variance->model.denominator_power() == 2 && fitted_variance->model.terms().size() == 2);
    assert(!fitted_variance->model.evaluate({}));
    for (const auto &sample : test)
        assert(fitted_variance->model.evaluate(sample) == variance(sample));

    const auto parallel = synthesize_incremental<Field>(train, test, variance, {.oracle_threads = 3});
    assert(parallel && parallel->assurance == fitted_variance->assurance);
    assert(parallel->oracle_calls == fitted_variance->oracle_calls);
    assert(parallel->holdout_samples == fitted_variance->holdout_samples);
    assert(parallel->model.denominator_power() == fitted_variance->model.denominator_power());
    const auto serial_terms = fitted_variance->model.terms();
    const auto parallel_terms = parallel->model.terms();
    assert(serial_terms.size() == parallel_terms.size());
    for (std::size_t i = 0; i < serial_terms.size(); ++i)
    {
        assert(serial_terms[i].powers == parallel_terms[i].powers);
        assert(serial_terms[i].coefficient == parallel_terms[i].coefficient);
    }

    IncrementalWindow<Field> window(fitted_variance->model);
    std::deque<Field> reference;
    for (std::size_t i = 0; i < 300; ++i)
    {
        const Field new_value{int(random() % 129) - 64};
        const auto action = random() % 3;
        if (reference.empty() || action == 0)
        {
            window.push_back(new_value);
            reference.push_back(new_value);
        }
        else if (action == 1)
        {
            assert(window.pop_front() == reference.front());
            reference.pop_front();
        }
        else
        {
            window.slide(new_value);
            reference.pop_front();
            reference.push_back(new_value);
        }
        assert(window.size() == reference.size());
        if (reference.empty()) assert(!window.value());
        else assert(window.value() == variance(std::vector<Field>(reference.begin(), reference.end())));
    }

    const auto polynomial = [](std::span<const Field> values) {
        Field squares;
        for (const auto value : values) squares += value * value;
        const Field count{values.size()};
        const auto total = sum(values);
        return Field(3) + Field(2) * total + Field(5) * squares + Field(7) * count * total
             + Field(11) * total * squares;
    };
    const auto fitted_polynomial = synthesize_incremental<Field>(train, test, polynomial);
    assert(fitted_polynomial && fitted_polynomial->model.denominator_power() == 0);
    assert(fitted_polynomial->model.terms().size() == 5);
    for (const auto &sample : samples(random, 33))
        assert(fitted_polynomial->model.evaluate(sample) == polynomial(sample));
}

void check_holdout_and_limits()
{
    const Samples train{{0}, {0, 0}};
    auto oracle_calls = 0;
    const auto oracle = [&](std::span<const Field> input) {
        ++oracle_calls;
        return sum(input);
    };
    const auto unverified = synthesize_incremental<Field>(train, train, oracle);
    assert(unverified && unverified->assurance == Assurance::unverified && unverified->holdout_samples == 0);
    assert(unverified->oracle_calls == 2 && oracle_calls == 2);
    assert(unverified->model.terms().empty());
    const Samples different{{1}};
    assert(!synthesize_incremental<Field>(train, different, oracle));

    oracle_calls = 0;
    check_throws<std::length_error>([&] {
        (void)synthesize_incremental<Field>(train, different, oracle, {.max_samples = 2});
    });
    check_throws<std::length_error>([&] {
        (void)synthesize_incremental<Field>(train, different, oracle, {.max_sample_values = 3});
    });
    check_throws<std::invalid_argument>([&] {
        (void)synthesize_incremental<Field>(train, {}, oracle, {.max_numerator_degree = 3});
    });
    check_throws<std::invalid_argument>([&] {
        (void)synthesize_incremental<Field>(train, {}, oracle, {.oracle_threads = 0});
    });
    assert(oracle_calls == 0);
    assert(!synthesize_incremental<Field>({}, {}, oracle));

    const auto first = [](std::span<const Field> input) { return input.front(); };
    const Samples reversed{{1, 2}, {2, 1}};
    assert(!synthesize_incremental<Field>(reversed, {}, first));
    check_throws<std::invalid_argument>([] { (void)IncrementalModel<Field>({}, 3); });
    check_throws<std::invalid_argument>([] { (void)IncrementalModel<Field>({{{1, 1, 1}, 1}}, 0); });
}

void check_prime_field_poles()
{
    using Small = PrimeField<5>;
    const std::vector<std::vector<Small>> train{{1}, {1, 1}, {1, 1, 1}, {1, 1, 1, 1}};
    const std::vector<std::vector<Small>> test{{0, 0, 0, 0}};
    const auto reciprocal_length = [](std::span<const Small> input) { return Small(1) / Small(input.size()); };
    const auto guessed = synthesize_incremental<Small>(train, test, reciprocal_length);
    assert(guessed && guessed->model.denominator_power() == 1);
    IncrementalWindow<Small> window(guessed->model);
    for (int i = 0; i < 5; ++i) window.push_back(i);
    assert(window.size() == 5);
    check_throws<std::domain_error>([&] { (void)window.value(); });
    assert(window.pop_front() == Small(0));
    assert(window.value() == Small(4));

    const std::vector<std::vector<Small>> poles{{0, 0, 0, 0, 0}};
    assert(!synthesize_incremental<Small>(train, poles, reciprocal_length));
}

} // namespace

int main()
{
    learn_sum();
    learn_variance_and_polynomial();
    check_holdout_and_limits();
    check_prime_field_poles();
}
