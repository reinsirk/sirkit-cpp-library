// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/recurrence.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>
#include <Math/Polynomial.cpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {

using Field = sirkit::synthesis::PrimeField<998244353>;
using Clock = std::chrono::steady_clock;

template<class Operation>
std::int64_t median_time(Operation operation)
{
    std::array<std::int64_t, 9> times{};
    for (auto& time : times) {
        const auto begin = Clock::now();
        operation();
        time = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

void weighted_measurement()
{
    using namespace sirkit::synthesis;
    const auto brute = [](std::string_view word) {
        Field count = 0;
        for (std::size_t i = 0; i < word.size(); ++i) {
            for (std::size_t j = i + 1; j < word.size(); ++j) {
                if (word[i] == 'a' && word[j] == 'b') count += 1;
            }
        }
        return count;
    };
    std::cout << "weighted,state_bound,states,oracle_calls,full_enumeration_calls,max_word_length,median_ns\n";
    for (const std::size_t bound : {3, 5, 7, 10}) {
        std::size_t calls = 0;
        std::size_t states = 0;
        std::size_t max_length = 0;
        const auto time = median_time([&] {
            const auto result = recover_weighted_automaton<Field>("ab", bound, brute, {.assume_state_bound = true});
            if (result.automaton.evaluate("aaabb") != Field(6)) throw std::logic_error("weighted benchmark mismatch");
            calls = result.oracle_calls;
            states = result.automaton.state_count();
            max_length = result.maximum_query_length;
        });
        const auto exhaustive_calls = (std::uint64_t{1} << (bound * 2)) - 1;
        std::cout << "weighted," << bound << ',' << states << ',' << calls << ',' << exhaustive_calls
                  << ',' << max_length << ',' << time << '\n';
    }
}

void sparse_measurement()
{
    using namespace sirkit::synthesis;
    std::cout << "sparse,degree,sparse_calls,dense_calls,sparse_ns,dense_ns\n";
    for (const std::uint32_t degree : {32, 512, 8192}) {
        const auto polynomial = [&](Field x) { return 7 + Field(5) * x.pow(degree); };
        std::vector<std::uint32_t> points(degree + 1);
        std::iota(points.begin(), points.end(), 0);
        std::size_t calls = 0;
        const auto sparse_time = median_time([&] {
            const auto result = interpolate_sparse<Field>(degree, 2, polynomial, {.assume_bounds = true});
            if (!result || result->evaluate(Field(3)) != polynomial(Field(3))) {
                throw std::logic_error("sparse benchmark mismatch");
            }
            calls = result->oracle_calls;
        });
        const auto dense_time = median_time([&] {
            std::vector<std::uint32_t> values;
            values.reserve(points.size());
            for (const auto x : points) values.push_back(polynomial(Field(x)).value());
            const auto result = sirkit::PolynomialInterpolate(points, values);
            if (result[0] != 7 || result[degree] != 5 ||
                std::any_of(result.coefficients().begin() + 1, result.coefficients().begin() + degree, [](auto coefficient) {
                    return coefficient != 0;
                })) {
                throw std::logic_error("dense benchmark mismatch");
            }
        });
        std::cout << "sparse," << degree << ',' << calls << ',' << points.size()
                  << ',' << sparse_time << ',' << dense_time << '\n';
    }
}

void recurrence_measurement()
{
    using namespace sirkit::synthesis;
    const PolynomialRecurrence<Field> factorial({{Field(-1), Field(-1)}, {Field(1)}});
    const std::array initial{Field(1)};
    std::cout << "recurrence,index,successive_ns,matrix_product_ns\n";
    for (const std::uint64_t index : {100, 10'000, 100'000}) {
        Field value;
        const auto time = median_time([&] { value = factorial.term(initial, index); });
        const auto fast_time = median_time([&] {
            if (polynomial_recurrence_term_fast(factorial, initial, index) != value) {
                throw std::logic_error("recurrence benchmark mismatch");
            }
        });
        std::cout << "recurrence," << index << ',' << time << ',' << fast_time << '\n';
    }
}

} // namespace

int main()
{
    weighted_measurement();
    sparse_measurement();
    recurrence_measurement();
}
