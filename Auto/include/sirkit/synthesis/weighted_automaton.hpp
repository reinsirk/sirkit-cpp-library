// SPDX-License-Identifier: CC0-1.0
// 数学的参考: https://maspypy.com/ecottea_dp_estimate_method
// 数学的参考: https://doi.org/10.1145/337244.337257
// 数学的参考: https://www.cs.ox.ac.uk/james.worrell/MA-learning.pdf
// recover_weighted_automaton<Field>(alphabet, state_bound, oracle, options):
// 語の評価を照会し、Hankel行列の基底から線形表現を求める。評価関数は純粋関数とする。
// assume_state_boundを指定する場合は、未知の表現の次元がstate_bound以下であることが前提。
// random_suffix_trialsで列を乱択できる。この場合はassume_state_boundを指定できない。
// oracle_threads>1は各Hankel行の未照会の語を並列に評価する。オラクルは並行呼び出しに対応すること。
// 予算超過はlength_error。照会と得られた表現が矛盾する場合はdomain_error。
// PrimeFieldの表現はserialize_weighted_automaton / deserialize_weighted_automatonで往復できる。
// emit_weighted_automaton_cpp: 標準C++の重み付き評価関数sirkit_synthesized::weighted_evaluateを出力する。

#ifndef SIRKIT_SYNTHESIS_WEIGHTED_AUTOMATON_HPP
#define SIRKIT_SYNTHESIS_WEIGHTED_AUTOMATON_HPP

#include <Math/Gaussian_Elimination.cpp>
#include <String/String_Radix_Order.cpp>

#include "assurance.hpp"
#include "field.hpp"
#include "oracle_batch.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <locale>
#include <random>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sirkit::synthesis {

namespace weighted_detail {

using SymbolTable = std::array<std::size_t, static_cast<std::size_t>(UCHAR_MAX) + 1>;

inline SymbolTable index_alphabet(std::string_view alphabet)
{
    SymbolTable indices;
    indices.fill(std::string_view::npos);
    for (std::size_t i = 0; i < alphabet.size(); ++i)
    {
        auto &entry = indices[static_cast<unsigned char>(alphabet[i])];
        if (entry != std::string_view::npos)
            throw std::invalid_argument("weighted automaton: duplicate alphabet symbols");
        entry = i;
    }
    return indices;
}

template<class Field>
void advance_state(std::span<const Field> state, const Matrix<Field> &matrix, std::span<Field> next)
{
    std::fill(next.begin(), next.end(), Field{0});
    for (std::size_t i = 0; i < state.size(); ++i)
    {
        if (state[i] == Field{0})
            continue;
        const auto row = matrix.row(i);
        for (std::size_t j = 0; j < next.size(); ++j)
            next[j] += state[i] * row[j];
    }
}

template<class Field>
[[nodiscard]] Field weighted_output(std::span<const Field> state, std::span<const Field> final)
{
    Field result{0};
    for (std::size_t i = 0; i < state.size(); ++i)
        result += state[i] * final[i];
    return result;
}

} // namespace weighted_detail

template<class Field>
class WeightedAutomaton
{
public:
    WeightedAutomaton(std::string alphabet, std::vector<Field> initial,
                      std::vector<Matrix<Field>> transitions, std::vector<Field> final)
        : alphabet_(std::move(alphabet)), indices_(weighted_detail::index_alphabet(alphabet_)),
          initial_(std::move(initial)), transitions_(std::move(transitions)), final_(std::move(final))
    {
        if (initial_.size() != final_.size() || alphabet_.size() != transitions_.size())
            throw std::invalid_argument("weighted automaton: mismatched shape");
        for (const auto &matrix : transitions_)
            if (matrix.rows() != state_count() || matrix.cols() != state_count())
                throw std::invalid_argument("weighted automaton: mismatched transition dimensions");
    }

    [[nodiscard]] std::size_t state_count() const noexcept { return initial_.size(); }
    [[nodiscard]] std::string_view alphabet() const noexcept { return alphabet_; }
    [[nodiscard]] std::span<const Field> initial() const noexcept { return initial_; }
    [[nodiscard]] std::span<const Field> final() const noexcept { return final_; }
    [[nodiscard]] std::span<const Matrix<Field>> transitions() const noexcept { return transitions_; }

    [[nodiscard]] Field evaluate(std::string_view word) const
    {
        auto state = initial_;
        std::vector<Field> next(state_count(), Field{0});
        for (const char letter : word)
        {
            const auto index = indices_[static_cast<unsigned char>(letter)];
            if (index == std::string_view::npos)
                throw std::invalid_argument("weighted automaton: word contains a symbol outside the alphabet");
            weighted_detail::advance_state<Field>(state, transitions_[index], next);
            state.swap(next);
        }
        return weighted_detail::weighted_output<Field>(state, final_);
    }

private:
    std::string alphabet_;
    weighted_detail::SymbolTable indices_;
    std::vector<Field> initial_;
    std::vector<Matrix<Field>> transitions_;
    std::vector<Field> final_;
};

struct WeightedRecoveryOptions
{
    bool assume_state_bound = false;
    std::size_t max_oracle_calls = 1'000'000;
    std::size_t max_suffixes = 100'000;
    std::size_t max_word_bytes = 16'000'000;
    std::size_t max_matrix_elements = 4'000'000;
    std::size_t random_suffix_trials = 0;
    std::uint64_t seed = 0;
    std::span<const std::string_view> validation_words = {};
    std::size_t oracle_threads = 1;
};

template<class Field>
struct WeightedRecovery
{
    WeightedAutomaton<Field> automaton;
    Assurance assurance;
    std::size_t oracle_calls;
    std::size_t maximum_query_length;
};

namespace weighted_detail {

template<class Field>
[[nodiscard]] bool verify_samples(const WeightedAutomaton<Field> &model, const SymbolTable &indices,
                                  const std::unordered_map<std::string, Field> &samples,
                                  std::size_t maximum_length, std::size_t max_matrix_elements)
{
    const auto rank = model.state_count();
    if (rank == 0)
        return std::ranges::all_of(samples, [](const auto &sample) { return sample.second == Field{0}; });

    if (samples.size() < 64 || maximum_length >= max_matrix_elements / rank)
    {
        std::vector<Field> state(rank), next(rank);
        for (const auto &[word, expected] : samples)
        {
            std::ranges::copy(model.initial(), state.begin());
            for (const unsigned char symbol : word)
            {
                advance_state<Field>(state, model.transitions()[indices[symbol]], next);
                state.swap(next);
            }
            if (weighted_output<Field>(state, model.final()) != expected)
                return false;
        }
        return true;
    }

    // Adjacent words in lexical order reuse the states of their common prefix.
    std::vector<std::string_view> words;
    std::vector<const Field*> expected;
    words.reserve(samples.size());
    expected.reserve(samples.size());
    for (const auto &[word, value] : samples)
    {
        words.emplace_back(word);
        expected.push_back(&value);
    }
    const auto order = ::sirkit::string_radix_order(std::span<const std::string_view>(words), model.alphabet());
    std::vector<Field> states((maximum_length + 1) * rank);
    auto at_depth = [&](std::size_t depth) { return std::span<Field>(states).subspan(depth * rank, rank); };
    std::ranges::copy(model.initial(), states.begin());
    std::string_view previous;
    for (const auto index : order)
    {
        const auto word = words[index];
        const auto shared = std::ranges::mismatch(previous, word).in2 - word.begin();
        for (auto depth = static_cast<std::size_t>(shared); depth < word.size(); ++depth)
        {
            const auto symbol = static_cast<unsigned char>(word[depth]);
            advance_state<Field>(at_depth(depth), model.transitions()[indices[symbol]], at_depth(depth + 1));
        }
        if (weighted_output<Field>(at_depth(word.size()), model.final()) != *expected[index])
            return false;
        previous = word;
    }
    return true;
}

inline void charge_words(std::size_t &remaining_bytes, std::size_t bytes)
{
    if (bytes > remaining_bytes)
        throw std::length_error("weighted automaton: word storage budget exceeded");
    remaining_bytes -= bytes;
}

inline std::vector<std::string> sample_suffixes(std::string_view alphabet, std::size_t bound,
                                                std::size_t limit, const WeightedRecoveryOptions &options,
                                                std::size_t &remaining_bytes)
{
    if (alphabet.empty() || bound < 2)
        return std::vector<std::string>(1);
    std::unordered_set<std::string> sampled{std::string{}};
    std::mt19937_64 rng(options.seed);
    std::uniform_int_distribution<std::size_t> length(1, bound - 1);
    std::uniform_int_distribution<std::size_t> symbol(0, alphabet.size() - 1);
    for (std::size_t trial = 0; trial < options.random_suffix_trials && sampled.size() < limit; ++trial)
    {
        const auto size = length(rng);
        if (size > options.max_word_bytes)
            throw std::length_error("weighted automaton: sampled suffix exceeds storage budget");
        std::string word(size, '\0');
        for (char &letter : word)
            letter = alphabet[symbol(rng)];
        if (!sampled.contains(word))
        {
            charge_words(remaining_bytes, size);
            sampled.insert(std::move(word));
        }
    }
    std::vector<std::string> suffixes;
    suffixes.reserve(sampled.size());
    while (!sampled.empty())
        suffixes.push_back(std::move(sampled.extract(sampled.begin()).value()));
    std::sort(suffixes.begin(), suffixes.end());
    return suffixes;
}

inline std::vector<std::string> make_suffixes(std::string_view alphabet, std::size_t bound,
                                              const WeightedRecoveryOptions &options,
                                              std::size_t &remaining_bytes)
{
    const auto limit = std::min({options.max_oracle_calls, options.max_suffixes,
                                 options.max_matrix_elements});
    if (limit == 0)
        throw std::length_error("weighted automaton: suffix budget does not allow the empty word");
    if (options.random_suffix_trials != 0)
        return sample_suffixes(alphabet, bound, limit, options, remaining_bytes);
    std::vector<std::string> suffixes(1);
    for (std::size_t i = 0; i < suffixes.size() && suffixes[i].size() + 1 < bound; ++i)
    {
        for (const char letter : alphabet)
        {
            if (suffixes.size() == limit)
                throw std::length_error("weighted automaton: suffix budget exceeded");
            charge_words(remaining_bytes, suffixes[i].size() + 1);
            auto child = suffixes[i] + letter;
            suffixes.push_back(std::move(child));
        }
    }
    return suffixes;
}

// Row operations preserve the span of the original rows and the selected submatrix rank.
template<class Field>
class RowBasis
{
public:
    bool insert(std::vector<Field> row, std::size_t rank_bound)
    {
        for (std::size_t i = 0; i < pivots.size(); ++i)
        {
            const auto pivot = pivots[i];
            const auto factor = row[pivot];
            if (factor == Field{0})
                continue;
            for (std::size_t j = pivot; j < row.size(); ++j)
                row[j] -= factor * rows_[i][j];
        }
        const auto it = std::find_if(row.begin(), row.end(), [](const Field &value) { return value != Field{0}; });
        if (it == row.end())
            return false;
        if (pivots.size() == rank_bound)
            throw std::domain_error("weighted automaton: sampled rank exceeds the state bound");
        const auto pivot = static_cast<std::size_t>(it - row.begin());
        const auto inverse = Field{1} / *it;
        if (*it * inverse != Field{1})
            throw std::domain_error("weighted automaton: non-invertible nonzero pivot");
        for (std::size_t j = pivot; j < row.size(); ++j)
            row[j] *= inverse;
        pivots.push_back(pivot);
        rows_.push_back(std::move(row));
        return true;
    }

    void release_rows() noexcept { rows_.clear(); }
    std::vector<std::size_t> pivots;

private:
    std::vector<std::vector<Field>> rows_;
};

} // namespace weighted_detail

template<class Field, class Oracle>
[[nodiscard]] WeightedRecovery<Field> recover_weighted_automaton(
    std::string_view alphabet, std::size_t state_bound, Oracle &&oracle,
    WeightedRecoveryOptions options = {})
{
    const auto indices = weighted_detail::index_alphabet(alphabet);
    if (options.oracle_threads == 0)
        throw std::invalid_argument("weighted automaton: oracle_threads must be positive");
    if (options.assume_state_bound && options.random_suffix_trials != 0)
        throw std::invalid_argument("weighted automaton: sampled suffixes cannot certify recovery");
    for (const auto word : options.validation_words)
        for (const char letter : word)
            if (indices[static_cast<unsigned char>(letter)] == std::string_view::npos)
                throw std::invalid_argument("weighted automaton: validation word contains an invalid symbol");
    auto remaining_bytes = options.max_word_bytes;
    const auto suffixes = weighted_detail::make_suffixes(alphabet, state_bound, options, remaining_bytes);
    std::unordered_map<std::string, Field> cache;
    // The empty-prefix row asks for every suffix before any other row.
    if (suffixes.size() > 32)
        cache.reserve(std::min(suffixes.size(), options.max_oracle_calls));
    std::size_t maximum_query_length = 0;
    const auto remember = [&](std::string word, Field value) {
        maximum_query_length = std::max(maximum_query_length, word.size());
        cache.emplace(std::move(word), value);
    };
    const auto query = [&](std::string word) -> Field {
        auto [entry, inserted] = cache.try_emplace(std::move(word), Field{0});
        if (!inserted)
            return entry->second;
        if (cache.size() > options.max_oracle_calls)
            throw std::length_error("weighted automaton: oracle call budget exceeded");
        const auto &key = entry->first;
        weighted_detail::charge_words(remaining_bytes, key.size());
        const Field value = std::invoke(oracle, std::string_view(key));
        entry->second = value;
        maximum_query_length = std::max(maximum_query_length, key.size());
        return value;
    };

    std::vector<std::string> prefixes;
    weighted_detail::RowBasis<Field> basis;
    detail::OracleWorkers workers;
    const auto try_prefix = [&](std::string prefix) {
        if (prefixes.size() >= options.max_matrix_elements / suffixes.size())
            throw std::length_error("weighted automaton: row-basis budget exceeded");
        std::vector<Field> row;
        row.reserve(suffixes.size());
        if (options.oracle_threads == 1)
        {
            for (const auto &suffix : suffixes)
                row.push_back(query(prefix + suffix));
        }
        else
        {
            // Suffixes are distinct, so the concatenated words in this row are distinct as well.
            std::vector<std::string> missing;
            std::vector<std::size_t> positions;
            for (const auto &suffix : suffixes)
            {
                auto word = prefix + suffix;
                const auto found = cache.find(word);
                if (found != cache.end())
                {
                    row.push_back(found->second);
                    continue;
                }
                if (missing.size() == options.max_oracle_calls - cache.size())
                    throw std::length_error("weighted automaton: oracle call budget exceeded");
                weighted_detail::charge_words(remaining_bytes, word.size());
                positions.push_back(row.size());
                missing.push_back(std::move(word));
                row.emplace_back(0);
            }
            const auto values = detail::evaluate_batch(std::span<const std::string>(missing),
                [&](const std::string &word) -> Field { return std::invoke(oracle, std::string_view(word)); },
                {.threads = options.oracle_threads, .max_inputs = options.max_oracle_calls}, &workers);
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                row[positions[i]] = values[i];
                remember(std::move(missing[i]), values[i]);
            }
        }
        if (basis.insert(std::move(row), state_bound))
        {
            weighted_detail::charge_words(remaining_bytes, prefix.size());
            prefixes.push_back(std::move(prefix));
        }
    };
    try_prefix("");
    // Extend only independent prefixes. Full observation separates reachable states modulo
    // indistinguishability under the state-bound assumption.
    for (std::size_t i = 0; i < prefixes.size(); ++i)
        for (const char letter : alphabet)
            try_prefix(prefixes[i] + letter);
    basis.release_rows();

    const auto rank = prefixes.size();
    if (rank != 0 && rank > (options.max_matrix_elements / (alphabet.size() + 6)) / rank)
        throw std::length_error("weighted automaton: transition matrix budget exceeded");
    Matrix<Field> hankel(rank, rank);
    std::vector<Field> initial(rank, Field{0});
    std::vector<Field> final(rank, Field{0});
    if (rank != 0)
        initial[0] = Field{1}; // The empty prefix is the first basis element for a nonzero model.
    for (std::size_t i = 0; i < rank; ++i)
    {
        final[i] = query(prefixes[i]);
        for (std::size_t j = 0; j < rank; ++j)
            hankel(i, j) = query(prefixes[i] + suffixes[basis.pivots[j]]);
    }
    const auto inverse = MatrixInverse(hankel);
    if (!inverse)
        throw std::logic_error("weighted automaton: singular selected Hankel submatrix");
    std::vector<Matrix<Field>> transitions;
    transitions.reserve(alphabet.size());
    for (const char letter : alphabet)
    {
        Matrix<Field> shifted(rank, rank);
        for (std::size_t i = 0; i < rank; ++i)
        {
            const auto prefix = prefixes[i] + letter;
            for (std::size_t j = 0; j < rank; ++j)
                shifted(i, j) = query(prefix + suffixes[basis.pivots[j]]);
        }
        transitions.push_back(shifted * *inverse);
    }
    WeightedAutomaton<Field> model(std::string(alphabet), std::move(initial),
                                   std::move(transitions), std::move(final));
    for (const auto word : options.validation_words)
        query(std::string(word));
    if (!weighted_detail::verify_samples(model, indices, cache, maximum_query_length, options.max_matrix_elements))
        throw std::domain_error("weighted automaton: model disagrees with an oracle sample");

    const auto assurance = options.assume_state_bound || alphabet.empty() ? Assurance::proven
                                                                          : Assurance::empirically_verified;
    return {std::move(model), assurance, cache.size(), maximum_query_length};
}

namespace weighted_detail {

inline constexpr std::string_view kWeightedFormat = "SIRKIT_WEIGHTED_AUTOMATON_V1";

inline std::uint64_t read_unsigned(std::istream &input)
{
    std::string token;
    if (!(input >> token))
        throw std::invalid_argument("weighted automaton: truncated model");
    std::uint64_t value;
    const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), value);
    if (error != std::errc{} || end != token.data() + token.size())
        throw std::invalid_argument("weighted automaton: invalid unsigned integer");
    return value;
}

} // namespace weighted_detail

template<std::uint32_t Mod>
[[nodiscard]] std::string serialize_weighted_automaton(const WeightedAutomaton<PrimeField<Mod>> &model)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << weighted_detail::kWeightedFormat << ' ' << Mod << ' '
        << model.alphabet().size() << ' ' << model.state_count() << '\n';
    for (const char letter : model.alphabet())
        out << static_cast<unsigned int>(static_cast<unsigned char>(letter)) << ' ';
    out << '\n';
    const auto write_values = [&](auto values) {
        for (const auto value : values)
            out << value.value() << ' ';
        out << '\n';
    };
    write_values(model.initial());
    write_values(model.final());
    for (const auto &transition : model.transitions())
        write_values(transition.values());
    return out.str();
}

template<std::uint32_t Mod>
[[nodiscard]] WeightedAutomaton<PrimeField<Mod>> deserialize_weighted_automaton(
    std::string_view text, std::size_t max_elements = 4'000'000)
{
    using Field = PrimeField<Mod>;
    std::istringstream input{std::string(text)};
    input.imbue(std::locale::classic());
    std::string magic;
    if (!(input >> magic) || magic != weighted_detail::kWeightedFormat)
        throw std::invalid_argument("weighted automaton: unknown model format");
    if (weighted_detail::read_unsigned(input) != Mod)
        throw std::invalid_argument("weighted automaton: model uses a different modulus");
    const auto alphabet_size = weighted_detail::read_unsigned(input);
    const auto rank = weighted_detail::read_unsigned(input);
    if (alphabet_size > static_cast<std::uint64_t>(UCHAR_MAX) + 1)
        throw std::invalid_argument("weighted automaton: alphabet exceeds byte domain");
    if (rank > max_elements / 2 ||
        (rank != 0 && alphabet_size != 0 && rank > (max_elements - 2 * rank) / alphabet_size / rank))
        throw std::length_error("weighted automaton: serialized model exceeds element budget");

    std::string alphabet;
    for (std::size_t i = 0; i < alphabet_size; ++i)
    {
        const auto letter = weighted_detail::read_unsigned(input);
        if (letter > UCHAR_MAX)
            throw std::invalid_argument("weighted automaton: invalid byte value");
        alphabet.push_back(static_cast<char>(static_cast<unsigned char>(letter)));
    }
    (void)weighted_detail::index_alphabet(alphabet);
    const auto read_values = [&](std::span<Field> values) {
        for (auto &value : values)
        {
            const auto residue = weighted_detail::read_unsigned(input);
            if (residue >= Mod)
                throw std::invalid_argument("weighted automaton: residue is out of range");
            value = Field(residue);
        }
    };
    const auto size = static_cast<std::size_t>(rank);
    std::vector<Field> initial(size), final(size);
    read_values(initial);
    read_values(final);
    std::vector<Matrix<Field>> transitions;
    for (std::size_t i = 0; i < alphabet_size; ++i)
    {
        Matrix<Field> transition(size, size);
        read_values(transition.values());
        transitions.push_back(std::move(transition));
    }
    std::string trailing;
    if (input >> trailing)
        throw std::invalid_argument("weighted automaton: trailing model content");
    return {std::move(alphabet), std::move(initial), std::move(transitions), std::move(final)};
}

template<std::uint32_t Mod>
[[nodiscard]] std::string emit_weighted_automaton_cpp(const WeightedAutomaton<PrimeField<Mod>> &model)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "// SPDX-License-Identifier: CC0-1.0\n"
        << "#include <array>\n#include <cstddef>\n#include <cstdint>\n"
        << "#include <stdexcept>\n#include <string_view>\n\n"
        << "namespace sirkit_synthesized {\n"
        << "inline std::uint32_t weighted_evaluate(std::string_view word)\n{\n"
        << "    constexpr std::size_t n = " << model.state_count() << ";\n"
        << "    constexpr std::uint64_t modulus = " << Mod << "ULL;\n"
        << "    constexpr std::array<unsigned char, " << model.alphabet().size() << "> alphabet{";
    for (const char letter : model.alphabet())
        out << static_cast<unsigned int>(static_cast<unsigned char>(letter)) << ',';
    out << "};\n    std::array<std::uint64_t, n> state{";
    for (const auto value : model.initial())
        out << value.value() << ',';
    out << "};\n    constexpr std::array<std::uint64_t, n> output{";
    for (const auto value : model.final())
        out << value.value() << ',';
    out << "};\n    static constexpr std::array<std::array<std::uint64_t, n*n>, alphabet.size()> matrices{{\n";
    for (const auto &transition : model.transitions())
    {
        out << "        {";
        for (const auto value : transition.values())
            out << value.value() << ',';
        out << "},\n";
    }
    out << R"cpp(    }};
    for (const unsigned char symbol : word)
    {
        std::size_t index = 0;
        while (index < alphabet.size() && alphabet[index] != symbol)
            ++index;
        if (index == alphabet.size())
            throw std::invalid_argument("weighted automaton: word contains an invalid symbol");
        std::array<std::uint64_t, n> next{};
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                next[j] = (next[j] + state[i] * matrices[index][i*n + j]) % modulus;
        state = next;
    }
    std::uint64_t result = 0;
    for (std::size_t i = 0; i < n; ++i)
        result = (result + state[i] * output[i]) % modulus;
    return static_cast<std::uint32_t>(result);
}
} // namespace sirkit_synthesized
)cpp";
    return out.str();
}

} // namespace sirkit::synthesis

#endif
