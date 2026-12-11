// SPDX-License-Identifier: CC0-1.0
// Mathematical reference: D. Angluin, Learning Regular Sets from Queries and Counterexamples (1987).
// https://doi.org/10.1016/0890-5401(87)90052-6
#pragma once

#include "assurance.hpp"

#include <array>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sirkit::synthesis {

class Dfa {
public:
    Dfa(std::string alphabet, std::vector<std::vector<std::size_t>> transitions, std::vector<bool> accepting)
        : alphabet_(std::move(alphabet)), transitions_(std::move(transitions)), accepting_(std::move(accepting))
    {
        positions_.fill(alphabet_.size());
        for (std::size_t index = 0; index < alphabet_.size(); ++index) {
            auto& position = positions_[static_cast<unsigned char>(alphabet_[index])];
            if (position != alphabet_.size()) throw std::invalid_argument("duplicate symbol in DFA alphabet");
            position = index;
        }
        if (transitions_.empty() || accepting_.size() != transitions_.size()) {
            throw std::invalid_argument("invalid DFA state count");
        }
        for (const auto& row : transitions_) {
            if (row.size() != alphabet_.size()) throw std::invalid_argument("invalid DFA transition width");
            for (const auto target : row) {
                if (target >= state_count()) throw std::invalid_argument("invalid DFA destination");
            }
        }
    }

    [[nodiscard]] std::string_view alphabet() const { return alphabet_; }
    [[nodiscard]] std::size_t state_count() const { return transitions_.size(); }
    [[nodiscard]] const auto& transitions() const { return transitions_; }
    [[nodiscard]] const auto& accepting() const { return accepting_; }

    [[nodiscard]] bool accepts(std::string_view word) const
    {
        std::size_t state = 0;
        for (const unsigned char symbol : word) {
            const auto position = positions_[symbol];
            if (position == alphabet_.size()) throw std::invalid_argument("symbol outside DFA alphabet");
            state = transitions_[state][position];
        }
        return accepting_[state];
    }

    void write_dot(std::ostream& output) const
    {
        output << "digraph DFA {\n  rankdir=LR;\n  start [shape=point];\n  start -> 0;\n";
        for (std::size_t state = 0; state < state_count(); ++state) {
            output << "  " << state << " [shape=" << (accepting_[state] ? "doublecircle" : "circle") << "];\n";
            for (std::size_t symbol = 0; symbol < alphabet_.size(); ++symbol) {
                output << "  " << state << " -> " << transitions_[state][symbol] << " [label=\"byte "
                       << static_cast<unsigned int>(static_cast<unsigned char>(alphabet_[symbol])) << "\"];\n";
            }
        }
        output << "}\n";
    }

private:
    std::string alphabet_;
    std::vector<std::vector<std::size_t>> transitions_;
    std::vector<bool> accepting_;
    std::array<std::size_t, 256> positions_{};
};

struct DfaLearningOptions {
    std::size_t max_states = 256;
    std::size_t max_oracle_calls = 1'000'000;
    std::size_t max_word_length = 128;
    std::size_t max_table_cells = 1'000'000;
    bool exact_equivalence = false;
};

struct DfaLearningResult {
    Dfa automaton;
    Assurance assurance;
    std::size_t oracle_calls;
    std::size_t equivalence_calls;
    std::size_t maximum_query_length;
};

namespace detail {

using DfaRow = std::vector<unsigned char>;

template<class Membership, class Equivalence>
DfaLearningResult learn_dfa_impl(std::string_view alphabet, Membership& membership, Equivalence& equivalent,
                                 const DfaLearningOptions& options, Assurance assurance)
{
    std::array<bool, 256> symbols{};
    for (const unsigned char symbol : alphabet) {
        if (symbols[symbol]) throw std::invalid_argument("duplicate symbol in DFA alphabet");
        symbols[symbol] = true;
    }
    std::unordered_map<std::string, bool> cache;
    std::size_t maximum_length = 0;
    std::size_t equivalence_calls = 0;
    auto ask = [&](const std::string& word) {
        const auto found = cache.find(word);
        if (found != cache.end()) return found->second;
        if (word.size() > options.max_word_length || cache.size() >= options.max_oracle_calls) {
            throw std::length_error("DFA membership query budget exhausted");
        }
        const bool answer = membership(std::string_view(word));
        cache.emplace(word, answer);
        if (maximum_length < word.size()) maximum_length = word.size();
        return answer;
    };

    std::vector<std::string> prefixes(1);
    std::vector<std::string> suffixes(1);
    auto row = [&](const std::string& prefix) {
        DfaRow values;
        values.reserve(suffixes.size());
        for (const auto& suffix : suffixes) values.push_back(ask(prefix + suffix));
        return values;
    };

    const auto alphabet_size = alphabet.size();
    for (;;) {
        if (prefixes.size() > options.max_table_cells / suffixes.size() / (alphabet_size + 1)) {
            throw std::length_error("DFA observation table budget exhausted");
        }
        std::map<DfaRow, std::size_t> classes;
        std::vector<std::size_t> representative;
        std::vector<std::size_t> state_of;
        for (std::size_t i = 0; i < prefixes.size(); ++i) {
            auto [entry, inserted] = classes.try_emplace(row(prefixes[i]), representative.size());
            if (inserted) representative.push_back(i);
            state_of.push_back(entry->second);
        }
        if (representative.size() > options.max_states) throw std::length_error("DFA state budget exhausted");

        // Every one-symbol extension must already have a representative.
        std::vector<std::vector<std::size_t>> transitions(representative.size());
        std::optional<std::string> new_prefix;
        for (std::size_t i = 0; i < representative.size() && !new_prefix; ++i) {
            for (const char symbol : alphabet) {
                std::string word = prefixes[representative[i]] + symbol;
                const auto found = classes.find(row(word));
                if (found == classes.end()) {
                    new_prefix = std::move(word);
                    break;
                }
                transitions[i].push_back(found->second);
            }
        }
        if (new_prefix) {
            prefixes.push_back(std::move(*new_prefix));
            continue;
        }

        // Equal rows must give equal rows after any one-symbol extension.
        std::optional<std::string> new_suffix;
        for (std::size_t i = 0; i < prefixes.size() && !new_suffix; ++i) {
            const auto state = state_of[i];
            if (representative[state] == i) continue;
            for (std::size_t j = 0; j < alphabet_size && !new_suffix; ++j) {
                const char symbol = alphabet[j];
                const auto target = transitions[state][j];
                const auto left = row(prefixes[i] + symbol);
                const auto right = row(prefixes[representative[target]]);
                for (std::size_t k = 0; k < left.size(); ++k) {
                    if (left[k] != right[k]) {
                        new_suffix = symbol + suffixes[k];
                        break;
                    }
                }
            }
        }
        if (new_suffix) {
            suffixes.push_back(std::move(*new_suffix));
            continue;
        }

        std::vector<bool> accepting;
        for (const auto index : representative) accepting.push_back(ask(prefixes[index]));
        Dfa hypothesis(std::string(alphabet), std::move(transitions), std::move(accepting));
        ++equivalence_calls;
        const auto counterexample = equivalent(hypothesis, ask);
        if (!counterexample) {
            return {std::move(hypothesis), assurance, cache.size(), equivalence_calls, maximum_length};
        }
        if (hypothesis.accepts(*counterexample) == ask(*counterexample)) {
            throw std::invalid_argument("DFA equivalence oracle returned a non-counterexample");
        }
        std::string prefix;
        for (const char symbol : *counterexample) {
            prefix += symbol;
            bool known = false;
            for (const auto& existing : prefixes) {
                if (existing == prefix) {
                    known = true;
                    break;
                }
            }
            if (!known) prefixes.push_back(prefix);
        }
    }
}

} // namespace detail

// The equivalence callback receives the hypothesis and returns an optional counterexample.
// Set exact_equivalence only when a successful callback certifies equivalence on all words.
template<class Membership, class Equivalence>
DfaLearningResult learn_dfa(std::string_view alphabet, Membership&& membership, Equivalence&& equivalence,
                            DfaLearningOptions options = {})
{
    auto compare = [&](const Dfa& hypothesis, auto&) { return equivalence(hypothesis); };
    return detail::learn_dfa_impl(alphabet, membership, compare, options,
                                 options.exact_equivalence ? Assurance::proven : Assurance::unverified);
}

// Assurance::proven is conditional on the target having at most state_bound DFA states.
template<class Membership>
DfaLearningResult learn_bounded_dfa(std::string_view alphabet, std::size_t state_bound, Membership&& membership,
                                    DfaLearningOptions options = {})
{
    if (state_bound == 0) throw std::invalid_argument("a DFA must have at least one state");
    if (options.max_states > state_bound) options.max_states = state_bound;
    auto compare = [&](const Dfa& hypothesis, auto& ask) -> std::optional<std::string> {
        if (state_bound - 1 > std::numeric_limits<std::size_t>::max() - (hypothesis.state_count() - 1)) {
            throw std::length_error("DFA distinguishing length overflow");
        }
        const auto length_bound = (state_bound - 1) + (hypothesis.state_count() - 1);
        std::string word;
        const auto& transitions = hypothesis.transitions();
        const auto& accepting = hypothesis.accepting();
        if (accepting[0] != ask(word)) return word;
        if (alphabet.empty()) return std::nullopt;
        struct Level {
            std::size_t digit, state;
        };
        std::array<Level, 16> small;
        std::vector<Level> large;
        for (std::size_t length = 1; length <= length_bound; ++length) {
            if (length > options.max_word_length) throw std::length_error("DFA equivalence word budget exhausted");
            word.assign(length, alphabet.front());
            auto* levels = small.data();
            if (length >= small.size()) {
                large.resize(length + 1);
                levels = large.data();
            }
            levels[0].state = 0;
            for (std::size_t i = 0; i < length; ++i)
                levels[i].digit = 0;
            std::size_t changed = 0;
            for (;;) {
                for (std::size_t i = changed; i < length; ++i)
                    levels[i + 1].state = transitions[levels[i].state][levels[i].digit];
                if (accepting[levels[length].state] != ask(word)) return word;
                changed = length;
                while (changed > 0) {
                    --changed;
                    auto& digit = levels[changed].digit;
                    if (++digit < alphabet.size()) {
                        word[changed] = alphabet[digit];
                        break;
                    }
                    digit = 0;
                    word[changed] = alphabet.front();
                }
                if (changed == 0 && levels[0].digit == 0) break;
            }
            if (length == length_bound) break;
        }
        return std::nullopt;
    };
    return detail::learn_dfa_impl(alphabet, membership, compare, options, Assurance::proven);
}

} // namespace sirkit::synthesis
