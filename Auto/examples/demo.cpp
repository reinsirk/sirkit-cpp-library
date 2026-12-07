// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/dfa.hpp>
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/recurrence.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char** argv)
{
    using namespace sirkit::synthesis;
    using Field = PrimeField<998244353>;

    auto subsequences = [](std::string_view word) {
        Field count = 0;
        for (std::size_t i = 0; i < word.size(); ++i) {
            for (std::size_t j = i + 1; j < word.size(); ++j) {
                if (word[i] == 'a' && word[j] == 'b') count += 1;
            }
        }
        return count;
    };
    const auto weighted = recover_weighted_automaton<Field>("ab", 3, subsequences, {.assume_state_bound = true});
    if (argc == 2 && std::string_view(argv[1]) == "--emit-weighted") {
        std::cout << emit_weighted_automaton_cpp(weighted.automaton);
        return 0;
    }
    if (argc != 1) {
        std::cerr << "usage: auto_demo [--emit-weighted]\n";
        return 2;
    }
    std::cout << "ab subsequences in aabbb: " << weighted.automaton.evaluate("aabbb").value()
              << " (" << weighted.automaton.state_count() << " states)\n";

    std::vector<Field> factorials{1};
    for (int n = 1; n < 16; ++n) factorials.push_back(factorials.back() * n);
    const auto recurrence = guess_polynomial_recurrence<Field>(factorials, 1, 1, {.holdout_terms = 5});
    if (!recurrence) return 1;
    std::cout << "20! mod " << Field::modulus << ": " << recurrence->recurrence.term(std::vector<Field>{1}, 20).value() << '\n';

    const auto polynomial = [](Field x) { return 7 + Field(5) * x.pow(100'000); };
    const auto interpolation = interpolate_sparse<Field>(100'000, 2, polynomial, {.assume_bounds = true});
    if (!interpolation) return 1;
    std::cout << "Sparse interpolation: " << interpolation->terms.size() << " terms, "
              << interpolation->oracle_calls << " queries\n";

    const auto membership = [](std::string_view word) { return word.find("101") != std::string_view::npos; };
    const auto dfa = learn_bounded_dfa("01", 4, membership);
    std::cout << "Substring DFA: " << dfa.automaton.state_count() << " states\n";
}
