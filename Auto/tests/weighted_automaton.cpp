// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

using Field = sirkit::synthesis::PrimeField<101>;
using sirkit::synthesis::Assurance;
using sirkit::synthesis::deserialize_weighted_automaton;
using sirkit::synthesis::emit_weighted_automaton_cpp;
using sirkit::synthesis::recover_weighted_automaton;
using sirkit::synthesis::serialize_weighted_automaton;
using sirkit::synthesis::WeightedAutomaton;
using sirkit::synthesis::WeightedRecoveryOptions;

void check(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

template<class Exception, class Test>
void check_throws(Test test, const char *message)
{
    try
    {
        test();
    }
    catch (const Exception &)
    {
        return;
    }
    throw std::runtime_error(message);
}

void check_query_length_limit()
{
    const auto empty_only = recover_weighted_automaton<Field>("ab", [](std::string_view word) {
        check(word.empty(), "zero limit allows only the empty word");
        return Field{0};
    }, {.max_query_length = 0});
    check(empty_only.oracle_calls == 1 && empty_only.maximum_query_length == 0,
          "zero query length is a real limit");

    for (std::size_t trials : {0, 1})
    {
        check_throws<std::length_error>([&] {
            (void)recover_weighted_automaton<Field>("a", 2, [](std::string_view) -> Field {
                throw std::runtime_error("oversized suffix must be rejected before querying");
            }, {.random_suffix_trials = trials, .max_query_length = 0});
        }, "both full and sampled suffixes respect the query length limit");
    }

    const auto capped = recover_weighted_automaton<Field>("ab", [](std::string_view word) {
        check(word.size() <= 2, "short validation word exceeds limit");
        return Field{1};
    }, {.max_query_length = 2});
    check(capped.oracle_calls == 7 && capped.maximum_query_length == 2,
          "validate every binary word up to the inclusive limit");

    const auto length = recover_weighted_automaton<int>("a", [](std::string_view word) {
        check(word.size() <= 6, "random validation word exceeds limit");
        return static_cast<int>(word.size());
    }, {.max_query_length = 6});
    check(length.oracle_calls == 7 && length.maximum_query_length == 6 &&
          length.automaton.evaluate("aaaaaaaa") == 8, "limit applies only to training and validation");

    const auto oracle = [](std::string_view word) {
        check(word.size() <= 2, "oversized training word reached the oracle");
        return Field(word.size());
    };
    for (std::size_t threads : {1, 3})
    {
        const WeightedRecoveryOptions options{.oracle_threads = threads, .max_query_length = 2};
        // Recovering the length needs two states and the query "aaa".
        check_throws<std::length_error>([&] {
            (void)recover_weighted_automaton<Field>("a", 2, oracle, options);
        }, "explicit bound must not bypass the query length limit");
        check_throws<std::length_error>([&] {
            (void)recover_weighted_automaton<Field>("a", oracle, options);
        }, "automatic retry must not bypass the query length limit");
    }

    const std::array<std::string_view, 1> extra{"aaa"};
    check_throws<std::length_error>([&] {
        (void)recover_weighted_automaton<Field>("a", [](std::string_view word) {
            check(word.size() <= 2, "oversized validation word reached the oracle");
            return Field{1};
        }, {.validation_words = extra, .max_query_length = 2});
    }, "reject oversized explicit validation words rather than dropping them");
}

int main()
{
    check_query_length_limit();
    WeightedRecoveryOptions exact;
    exact.assume_state_bound = true;

    const auto count_subsequences = [](std::string_view word) -> Field {
        std::size_t count = 0;
        for (std::size_t i = 0; i < word.size(); ++i)
            for (std::size_t j = i + 1; j < word.size(); ++j)
                for (std::size_t k = j + 1; k < word.size(); ++k)
                    count += word[i] == 'a' && word[j] == 'b' && word[k] == 'a';
        return Field(count);
    };
    std::unordered_set<std::string> seen;
    auto inferred = recover_weighted_automaton<Field>("ab", [&](std::string_view word) {
        check(seen.emplace(word).second, "cache samples across bounds");
        return count_subsequences(word);
    });
    check(inferred.oracle_calls == seen.size() && inferred.maximum_query_length == 12 &&
          inferred.assurance == Assurance::empirically_verified && inferred.automaton.state_count() == 4 &&
          inferred.automaton.evaluate("ababaa") == count_subsequences("ababaa"), "automatic recovery");
    check(seen.contains("abba") && seen.contains("aba"), "automatic short validation words");
    auto parallel = recover_weighted_automaton<Field>("ab", count_subsequences, {.oracle_threads = 3});
    check(parallel.oracle_calls == inferred.oracle_calls &&
          serialize_weighted_automaton(parallel.automaton) == serialize_weighted_automaton(inferred.automaton),
          "automatic parallel recovery");
    auto length = recover_weighted_automaton<std::int64_t>("a", [](std::string_view word) {
        return static_cast<int>(word.size());
    });
    check(length.automaton.evaluate("aaaaaaa") == 7, "automatic integer recovery");
    check(recover_weighted_automaton<Field>("", count_subsequences).assurance == Assurance::proven,
          "empty alphabet has one word");
    check_throws<std::invalid_argument>([&] {
        (void)recover_weighted_automaton<Field>("ab", count_subsequences, exact);
    }, "cannot assume inferred bound");
    check_throws<std::invalid_argument>([&] {
        (void)recover_weighted_automaton<Field>("ab", count_subsequences, {.random_suffix_trials = 1});
    }, "automatic search needs nested suffix sets");
    check_throws<std::length_error>([&] {
        (void)recover_weighted_automaton<Field>("ab", count_subsequences,
                                                {.max_oracle_calls = inferred.oracle_calls - 1});
    }, "total oracle budget");
    check_throws<std::length_error>([&] {
        (void)recover_weighted_automaton<Field>("ab", count_subsequences, {.max_suffixes = 1});
    }, "automatic suffix budget");
    check_throws<std::domain_error>([&] {
        (void)recover_weighted_automaton<Field>("ab", [](std::string_view) -> Field {
            throw std::domain_error("user oracle");
        });
    }, "propagate oracle failures");
    const std::array<std::string_view, 1> extra{"aaaaaaaaaaaaa"};
    auto length_threshold = [](std::string_view s) { return Field(s.size() >= 13); };
    check(recover_weighted_automaton<Field>("a", length_threshold).automaton.state_count() == 0,
          "finite validation can miss a late change");
    check(recover_weighted_automaton<Field>("a", length_threshold, {.validation_words = extra})
              .automaton.evaluate("aaaaaaaaaaaaaa") == Field(1), "extra validation triggers another trial");
    const auto patterns = recover_weighted_automaton<Field>("ab", 4, count_subsequences, exact);
    check(patterns.automaton.state_count() == 4, "aba subsequences should have rank four");
    check(patterns.assurance == Assurance::proven, "dimension assumption should certify the model");
    for (const std::string_view word : {"", "a", "ab", "aba", "ababa", "aaababbababbabababbaaa"})
        check(patterns.automaton.evaluate(word) == count_subsequences(word), "subsequence count mismatch");
    check(patterns.maximum_query_length <= 7, "query horizon for dimension four");
    check(patterns.oracle_calls < 255, "dimension four should use fewer calls than full depth-seven enumeration");

    const std::string first_holdout(512, 'a');
    const auto second_holdout = first_holdout + "ba";
    const auto third_holdout = first_holdout + "bb";
    const std::array<std::string_view, 3> related_words{second_holdout, first_holdout, third_holdout};
    const auto count_aba = [](std::string_view word) {
        Field a{}, ab{}, aba{};
        for (const char symbol : word) {
            if (symbol == 'a') {
                aba += ab;
                a += 1;
            } else {
                ab += a;
            }
        }
        return aba;
    };
    auto verification = exact;
    verification.validation_words = related_words;
    const auto shared = recover_weighted_automaton<Field>("ab", 6, count_aba, verification);
    verification.max_matrix_elements = 1024; // Fits the model and basis but not the prefix state stack.
    const auto rolling = recover_weighted_automaton<Field>("ab", 6, count_aba, verification);
    check(shared.oracle_calls > 64 && shared.oracle_calls == rolling.oracle_calls,
          "verification must use every sample with or without a prefix state stack");
    check(serialize_weighted_automaton(shared.automaton) == serialize_weighted_automaton(rolling.automaton),
          "verification strategy must not affect the recovered model");
    verification = exact;
    verification.validation_words = related_words;
    check_throws<std::domain_error>([&] {
        (void)recover_weighted_automaton<Field>("ab", 6, [&](std::string_view word) {
            return count_aba(word) + Field(word == third_holdout);
        }, verification);
    }, "prefix sharing must still validate previously unknown words");

    // The shortest nonzero value can occur at the full observation depth.
    const auto singleton = [](std::string_view word) { return Field(word == "abba" ? 1 : 0); };
    const auto delayed = recover_weighted_automaton<Field>("ab", 5, singleton, exact);
    check(delayed.automaton.state_count() == 5, "singleton language should have rank five");
    check(delayed.automaton.evaluate("abba") == Field{1}, "full-horizon witness not observed");
    check(delayed.automaton.evaluate("abbaa") == Field{0}, "singleton output after full witness");
    check(delayed.automaton.evaluate("aabb") == Field{0}, "matrices must preserve symbol order");

    const auto zero = [](std::string_view) { return Field{0}; };
    const auto empty = recover_weighted_automaton<Field>("ab", 0, zero, exact);
    check(empty.automaton.state_count() == 0 && empty.oracle_calls == 1, "zero-dimensional model");
    check(empty.automaton.evaluate("abab") == Field{0}, "zero model value");
    const auto empty_alphabet = recover_weighted_automaton<Field>("", 5, [](std::string_view) { return Field{9}; });
    check(empty_alphabet.assurance == Assurance::proven, "empty alphabet has a single possible word");
    check(empty_alphabet.automaton.evaluate("") == Field{9}, "empty alphabet oracle value");
    check_throws<std::invalid_argument>([&] { (void)empty.automaton.evaluate("c"); }, "invalid evaluate symbol");
    check_throws<std::invalid_argument>([&] { (void)recover_weighted_automaton<Field>("aba", 1, zero); },
                                       "repeat alphabet symbol");
    check_throws<std::domain_error>([&] {
        (void)recover_weighted_automaton<Field>("a", 0, [](std::string_view) { return Field{1}; });
    }, "nonzero series outside the state bound");

    const std::string binary_alphabet("\0\xff", 2);
    const auto binary = [](std::string_view word) {
        Field value{3};
        for (const char letter : word)
            value *= Field(letter == '\0' ? 5 : 7);
        return value;
    };
    const auto byte_model = recover_weighted_automaton<Field>(binary_alphabet, 1, binary, exact);
    const std::string byte_word("\xff\0\xff\0\0", 5);
    check(byte_model.automaton.evaluate(byte_word) == binary(byte_word), "alphabet values are bytes");
    const auto saved_model = serialize_weighted_automaton(byte_model.automaton);
    const auto loaded = deserialize_weighted_automaton<101>(saved_model);
    check(loaded.alphabet() == binary_alphabet, "serialization preserves binary alphabet");
    check(loaded.evaluate(byte_word) == binary(byte_word), "serialization round trip");
    check(serialize_weighted_automaton(loaded) == saved_model, "serialized format is canonical");
    const auto header = emit_weighted_automaton_cpp(loaded);
    const auto preamble = header.substr(0, header.find("#include"));
    check(preamble.find("sirkit::synthesis::emit_weighted_automaton_cpp") != std::string::npos &&
          preamble.find("Auto/include/sirkit/synthesis/weighted_automaton.hpp") != std::string::npos &&
          preamble.find("fixed C++ template") != std::string::npos &&
          preamble.find("Model: states=1, symbols=2.") != std::string::npos, "generated header provenance");
    check(header == emit_weighted_automaton_cpp(byte_model.automaton), "deterministic header");
    check(header.find(" weighted_evaluate(std::string_view word)") != std::string::npos,
          "C++ code should export the standalone evaluator");
    check_throws<std::invalid_argument>([&] { (void)deserialize_weighted_automaton<103>(saved_model); },
                                       "serialized field mismatch");
    check_throws<std::invalid_argument>([&] { (void)deserialize_weighted_automaton<101>(saved_model + "1"); },
                                       "serialized trailing content");
    check_throws<std::invalid_argument>([&] {
        (void)deserialize_weighted_automaton<101>("SIRKIT_WEIGHTED_AUTOMATON_V1 101 0 1 1 -5");
    }, "serialized negative residue");
    check_throws<std::invalid_argument>([&] {
        (void)deserialize_weighted_automaton<101>("SIRKIT_WEIGHTED_AUTOMATON_V1 101 1 1 33 1 1");
    }, "serialized truncated matrix");
    check_throws<std::length_error>([&] { (void)deserialize_weighted_automaton<101>(saved_model, 3); },
                                   "serialized allocation budget");

    const auto inconsistent = [](std::string_view word) { return Field(word.size() < 2 ? 1 : 0); };
    const auto empirical = recover_weighted_automaton<Field>("a", 1, inconsistent);
    check(empirical.assurance == Assurance::empirically_verified, "finite samples are not a proof");
    const std::array<std::string_view, 1> witnesses{"aa"};
    WeightedRecoveryOptions holdout;
    holdout.validation_words = witnesses;
    check_throws<std::domain_error>([&] { (void)recover_weighted_automaton<Field>("a", 1, inconsistent, holdout); },
                                   "holdout mismatch must reject candidate");
    const std::array<std::string_view, 1> invalid_witness{"b"};
    holdout.validation_words = invalid_witness;
    check_throws<std::invalid_argument>([&] { (void)recover_weighted_automaton<Field>("a", 1, zero, holdout); },
                                       "holdout must use the alphabet");
    WeightedRecoveryOptions budget;
    budget.max_oracle_calls = 1;
    check_throws<std::length_error>([&] { (void)recover_weighted_automaton<Field>("ab", 2, zero, budget); },
                                   "preflight against oracle budget");
    const auto constant = [](std::string_view) { return Field{1}; };
    check_throws<std::length_error>([&] { (void)recover_weighted_automaton<Field>("ab", 1, constant, budget); },
                                   "online oracle call budget");
    budget = {};
    budget.max_word_bytes = 0;
    check_throws<std::length_error>([&] { (void)recover_weighted_automaton<Field>("ab", 1, constant, budget); },
                                   "word storage budget");
    budget = {};
    budget.max_matrix_elements = 2;
    check_throws<std::length_error>([&] { (void)recover_weighted_automaton<Field>("ab", 1, constant, budget); },
                                   "matrix storage budget");

    WeightedRecoveryOptions sampled;
    sampled.random_suffix_trials = 12;
    sampled.seed = 42;
    const auto tentative = recover_weighted_automaton<Field>("ab", 8, constant, sampled);
    const auto repeated = recover_weighted_automaton<Field>("ab", 8, constant, sampled);
    check(tentative.assurance == Assurance::empirically_verified, "random columns do not certify recovery");
    check(tentative.oracle_calls <= 3 * 13, "only sampled columns are queried");
    check(tentative.oracle_calls == repeated.oracle_calls &&
              serialize_weighted_automaton(tentative.automaton) == serialize_weighted_automaton(repeated.automaton),
          "sampling should repeat with the same seed");
    sampled.assume_state_bound = true;
    check_throws<std::invalid_argument>([&] { (void)recover_weighted_automaton<Field>("ab", 8, constant, sampled); },
                                       "sampling cannot use the deterministic certificate");

    std::mt19937 rng(8675309);
    for (std::size_t states = 1; states <= 4; ++states)
        for (int repeat = 0; repeat < 8; ++repeat)
        {
            std::vector<Field> initial(states), output(states);
            std::vector<sirkit::Matrix<Field>> matrices(2, sirkit::Matrix<Field>(states, states));
            for (auto &entry : initial)
                entry = Field(rng() % 7);
            for (auto &entry : output)
                entry = Field(rng() % 7);
            for (auto &matrix : matrices)
                for (auto &entry : matrix.values())
                    entry = Field(rng() % 7);
            const WeightedAutomaton<Field> original("ab", initial, matrices, output);
            std::size_t actual_calls = 0;
            const auto learned = recover_weighted_automaton<Field>("ab", states, [&](std::string_view word) {
                ++actual_calls;
                return original.evaluate(word);
            }, exact);
            check(learned.oracle_calls == actual_calls, "call count must track cache misses");
            check(learned.automaton.state_count() <= states, "original dimension is an upper bound");
            for (int sample = 0; sample < 25; ++sample)
            {
                std::string word(sample, 'a');
                for (auto &letter : word)
                    letter = (rng() % 2 == 0) ? 'a' : 'b';
                check(learned.automaton.evaluate(word) == original.evaluate(word), "random exact model mismatch");
            }
        }
}
