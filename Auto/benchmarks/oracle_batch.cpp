// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

int main()
{
    using namespace sirkit::synthesis;
    using Field = PrimeField<998244353>;
    using Clock = std::chrono::steady_clock;
    constexpr std::array<std::size_t, 3> thread_counts{1, 2, 4};
    std::cout << "repeat_per_symbol,threads,calls,model_states,median_ns\n";

    for (const std::size_t repeat : {1, 64}) {
        const auto oracle = [repeat](std::string_view word) {
            std::string expanded;
            for (char symbol : word) expanded.append(repeat, symbol);
            std::uint64_t count = 0;
            for (std::size_t i = 0; i < expanded.size(); ++i) {
                if (expanded[i] != 'a') continue;
                for (std::size_t j = i + 1; j < expanded.size(); ++j) {
                    if (expanded[j] == 'b') ++count;
                }
            }
            return Field(count);
        };
        std::array<std::array<std::int64_t, 9>, thread_counts.size()> samples{};
        std::array<std::size_t, thread_counts.size()> oracle_calls{};
        std::string canonical_model;
        for (std::size_t repetition = 0; repetition < samples.front().size(); ++repetition) {
            for (std::size_t column = 0; column < thread_counts.size(); ++column) {
                const auto begin = Clock::now();
                const auto recovered = recover_weighted_automaton<Field>("ab", 8, oracle,
                    {.assume_state_bound = true, .oracle_threads = thread_counts[column]});
                samples[column][repetition] =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
                oracle_calls[column] = recovered.oracle_calls;
                const auto encoded = serialize_weighted_automaton(recovered.automaton);
                if (canonical_model.empty()) canonical_model = encoded;
                if (encoded != canonical_model || oracle_calls[column] != oracle_calls.front() ||
                    recovered.automaton.state_count() != 3 ||
                    recovered.automaton.evaluate("aaabb") != Field(6 * repeat * repeat)) {
                    throw std::logic_error("oracle benchmark models differ");
                }
            }
        }
        for (std::size_t column = 0; column < thread_counts.size(); ++column) {
            auto& timings = samples[column];
            std::sort(timings.begin(), timings.end());
            std::cout << repeat << ',' << thread_counts[column] << ',' << oracle_calls[column]
                      << ",3," << timings[timings.size() / 2] << '\n';
        }
    }
}
