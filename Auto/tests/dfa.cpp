// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/dfa.hpp>
#include <sirkit/synthesis/field.hpp>

#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <sstream>

using namespace sirkit::synthesis;

std::optional<std::string> difference(const Dfa& target, const Dfa& hypothesis)
{
    assert(target.alphabet() == hypothesis.alphabet());
    struct StatePair {
        std::size_t target;
        std::size_t hypothesis;
        std::string word;
    };
    const auto width = hypothesis.state_count();
    std::vector<bool> seen(target.state_count() * width);
    seen[0] = true;
    std::vector<StatePair> queue{{0, 0, {}}};
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const auto [target_state, hypothesis_state, word] = queue[i];
        if (target.accepting()[target_state] != hypothesis.accepting()[hypothesis_state]) return word;
        for (std::size_t symbol = 0; symbol < target.alphabet().size(); ++symbol) {
            const auto left = target.transitions()[target_state][symbol];
            const auto right = hypothesis.transitions()[hypothesis_state][symbol];
            if (!seen[left * width + right]) {
                seen[left * width + right] = true;
                queue.push_back({left, right, word + target.alphabet()[symbol]});
            }
        }
    }
    return std::nullopt;
}

int main()
{
    using Field = PrimeField<4'294'967'291>;
    static_assert(Field(-1).value() == Field::modulus - 1);
    static_assert(Field(std::numeric_limits<std::int64_t>::min())
                  + Field(std::uint64_t{1} << 63) == Field(0));
    static_assert(Field(-2) * Field(-3) == Field(6));
    static_assert(Field(-1) + Field(-1) == Field(-2));
    static_assert(Field(-1) / Field(-1) == Field(1));
    static_assert(PrimeField<2>(1).pow(0) == PrimeField<2>(1));
    try {
        (void)(Field(1) / Field(0));
        assert(false);
    } catch (const std::domain_error&) {}

    const auto only_word = [](std::string_view word) { return word == "baaa"; };
    const auto bounded = learn_bounded_dfa("ab", 6, only_word);
    assert(bounded.assurance == Assurance::proven && bounded.automaton.state_count() == 6);
    assert(bounded.automaton.accepts("baaa") && !bounded.automaton.accepts("baa"));
    assert(bounded.maximum_query_length == 10);
    std::ostringstream dot;
    bounded.automaton.write_dot(dot);
    assert(dot.str().find("digraph DFA") == 0 && dot.str().find("label=\"byte 97\"") != std::string::npos);

    const auto all_words = [](std::string_view) { return true; };
    assert(learn_bounded_dfa("", 1, all_words).automaton.accepts(""));
    assert(learn_bounded_dfa("x", 2, all_words).automaton.state_count() == 1);
    const auto long_unary = learn_bounded_dfa("x", 32, [](std::string_view word) {
        return word.size() % 2 == 0;
    });
    assert(long_unary.automaton.state_count() == 2);
    assert(long_unary.maximum_query_length == 32 && long_unary.oracle_calls == 33);
    assert(long_unary.automaton.accepts(std::string(32, 'x')));
    assert(!long_unary.automaton.accepts(std::string(31, 'x')));

    // The template needs six bytes to verify its four-state DFA.
    for (std::size_t limit : {0, 5, 6}) {
        auto contains = [limit](std::string_view word) {
            assert(word.size() <= limit);
            return word.find("101") != std::string_view::npos;
        };
        try {
            const auto result = learn_bounded_dfa("01", 4, contains, {.max_word_length = limit});
            assert(limit == 6 && result.maximum_query_length == 6);
            assert(result.automaton.accepts("000000101"));
            assert(!result.automaton.accepts("000000100"));
        } catch (const std::length_error&) {
            assert(limit < 6);
        }
    }

    const auto truncated = learn_dfa("ab", only_word, [](const Dfa&) { return std::optional<std::string>{}; });
    assert(truncated.assurance == Assurance::unverified && !truncated.automaton.accepts("baaa"));

    try {
        (void)learn_bounded_dfa("aa", 2, all_words);
        assert(false);
    } catch (const std::invalid_argument&) {}
    try {
        (void)learn_bounded_dfa("ab", 6, only_word, {.max_oracle_calls = 5});
        assert(false);
    } catch (const std::length_error&) {}
    try {
        (void)learn_bounded_dfa("ab", 6, only_word, {.max_table_cells = 1});
        assert(false);
    } catch (const std::length_error&) {}
    try {
        (void)learn_dfa("ab", all_words, [](const Dfa&) { return std::optional<std::string>{"abba"}; });
        assert(false);
    } catch (const std::invalid_argument&) {}
    try {
        (void)bounded.automaton.accepts("c");
        assert(false);
    } catch (const std::invalid_argument&) {}

    std::mt19937 random(49050);
    for (std::size_t trial = 0; trial < 100; ++trial) {
        const std::size_t count = 1 + random() % 8;
        std::vector<std::vector<std::size_t>> transitions(count, std::vector<std::size_t>(3));
        std::vector<bool> accepting(count);
        for (std::size_t state = 0; state < count; ++state) {
            accepting[state] = (random() % 2 == 0);
            for (auto& next : transitions[state]) next = random() % count;
        }
        const Dfa target("abc", std::move(transitions), std::move(accepting));
        const auto learned = learn_dfa("abc", [&](std::string_view word) { return target.accepts(word); },
            [&](const Dfa& candidate) { return difference(target, candidate); }, {.exact_equivalence = true});
        assert(!difference(target, learned.automaton));
        assert(learned.assurance == Assurance::proven && learned.automaton.state_count() <= count);
    }
}
