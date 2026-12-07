// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/dfa.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>

int main()
{
    using namespace sirkit::synthesis;
    using Clock = std::chrono::steady_clock;
    const auto parity = [](std::string_view word) {
        return (std::count(word.begin(), word.end(), '1') % 2) != 0;
    };
    std::cout << "state_bound,states,oracle_calls,max_word_length,median_ns\n";
    for (const std::size_t bound : {2, 6, 10, 14}) {
        std::array<std::int64_t, 9> times{};
        std::size_t states = 0;
        std::size_t calls = 0;
        std::size_t max_length = 0;
        for (auto& time : times) {
            const auto begin = Clock::now();
            const auto result = learn_bounded_dfa("01", bound, parity);
            time = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
            states = result.automaton.state_count();
            calls = result.oracle_calls;
            max_length = result.maximum_query_length;
        }
        std::sort(times.begin(), times.end());
        std::cout << bound << ',' << states << ',' << calls << ',' << max_length << ',' << times[times.size() / 2] << '\n';
    }
}
