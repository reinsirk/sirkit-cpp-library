// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/oracle_batch.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <array>
#include <atomic>
#include <barrier>
#include <cassert>
#include <memory>
#include <span>
#include <string>
#include <vector>

using namespace sirkit::synthesis;

int main()
{
    const std::array order{0, 1};
    std::barrier ready{2};
    auto result = evaluate_oracle_batch(std::span{order}, [&](int value) {
        ready.arrive_and_wait();
        return std::make_unique<int>(value + 10);
    }, {.threads = 2});
    assert(result.size() == 2 && *result[0] == 10 && *result[1] == 11);

    const auto bit = [](int value) { return value == 1; };
    assert(evaluate_oracle_batch(std::span{order}, bit, {.threads = 8}) == (std::vector<bool>{false, true}));
    assert(evaluate_oracle_batch(std::span<const int>{}, bit, {.threads = 3}).empty());
    auto error = [](int value) -> int { throw std::runtime_error(std::to_string(value)); };
    try {
        (void)evaluate_oracle_batch(std::span{order}, error, {.threads = 2});
        assert(false);
    } catch (const std::runtime_error& exception) {
        assert(std::string_view(exception.what()) == "0");
    }
    try {
        (void)evaluate_oracle_batch(std::span{order}, bit, {.threads = 0});
        assert(false);
    } catch (const std::invalid_argument&) {}
    try {
        (void)evaluate_oracle_batch(std::span{order}, bit, {.max_inputs = 1});
        assert(false);
    } catch (const std::length_error&) {}

    // A failed batch can be followed by a smaller or larger batch on the same workers.
    detail::OracleWorkers workers;
    try {
        (void)detail::evaluate_batch(std::span{order}, error, {.threads = 2}, &workers);
        assert(false);
    } catch (const std::runtime_error& exception) {
        assert(std::string_view(exception.what()) == "0");
    }
    const std::array larger{0, 1, 2, 3};
    const auto identity = [](int value) { return value; };
    for (int repetition = 0; repetition < 25; ++repetition) {
        assert(detail::evaluate_batch(std::span{larger}, identity, {.threads = 4}, &workers) ==
               (std::vector<int>{0, 1, 2, 3}));
        assert(detail::evaluate_batch(std::span{order}, identity, {.threads = 2}, &workers) ==
               (std::vector<int>{0, 1}));
    }

    using Field = PrimeField<998244353>;
    std::atomic_size_t calls{0};
    auto weighted = [&](std::string_view word) {
        calls.fetch_add(1, std::memory_order_relaxed);
        Field count_a{};
        Field count_ab{};
        for (char ch : word) {
            if (ch == 'a') count_a += 1;
            if (ch == 'b') count_ab += count_a;
        }
        return count_ab;
    };
    const auto serial = recover_weighted_automaton<Field>("ab", 5, weighted, {.assume_state_bound = true});
    assert(calls.exchange(0) == serial.oracle_calls);
    const auto parallel = recover_weighted_automaton<Field>("ab", 5, weighted,
        {.assume_state_bound = true, .oracle_threads = 4});
    assert(calls.exchange(0) == parallel.oracle_calls);
    assert(serial.oracle_calls == parallel.oracle_calls && serial.assurance == parallel.assurance);
    assert(serialize_weighted_automaton(serial.automaton) == serialize_weighted_automaton(parallel.automaton));
    try {
        (void)recover_weighted_automaton<Field>("ab", 5, weighted,
            {.max_oracle_calls = 3, .oracle_threads = 4});
        assert(false);
    } catch (const std::length_error&) {
        assert(calls == 0);
    }
    try {
        (void)recover_weighted_automaton<Field>("ab", 5, weighted, {.oracle_threads = 0});
        assert(false);
    } catch (const std::invalid_argument&) {
        assert(calls == 0);
    }

    auto polynomial = [&](Field x) {
        calls.fetch_add(1, std::memory_order_relaxed);
        return Field(3) * x.pow(700) + 8;
    };
    const auto sparse_serial = interpolate_sparse<Field>(1'000, 65, polynomial,
        {.assume_bounds = true, .verification_queries = 4, .seed = 816});
    assert(sparse_serial && calls.exchange(0) == 134);
    const auto sparse_parallel = interpolate_sparse<Field>(1'000, 65, polynomial,
        {.assume_bounds = true, .verification_queries = 4, .seed = 816, .oracle_threads = 4});
    assert(sparse_parallel && calls.exchange(0) == sparse_parallel->oracle_calls);
    assert(sparse_serial->oracle_calls == sparse_parallel->oracle_calls &&
           sparse_serial->verification_calls == sparse_parallel->verification_calls &&
           sparse_serial->assurance == sparse_parallel->assurance);
    assert(sparse_parallel->terms.size() == sparse_serial->terms.size());
    for (std::size_t i = 0; i < sparse_parallel->terms.size(); ++i) {
        assert(sparse_parallel->terms[i].exponents == sparse_serial->terms[i].exponents);
        assert(sparse_parallel->terms[i].coefficient == sparse_serial->terms[i].coefficient);
    }
    try {
        (void)interpolate_sparse<Field>(1'000, 10, polynomial, {.oracle_threads = 0});
        assert(false);
    } catch (const std::invalid_argument&) {
        assert(calls == 0);
    }
}
