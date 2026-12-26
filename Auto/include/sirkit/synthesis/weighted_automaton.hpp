// SPDX-License-Identifier: CC0-1.0
// 数学的参考: https://maspypy.com/ecottea_dp_estimate_method
// 数学的参考: https://doi.org/10.1145/337244.337257
// 数学的参考: https://www.cs.ox.ac.uk/james.worrell/MA-learning.pdf
// recover_weighted_automaton<Field>(alphabet, oracle, options = {})
//   上限を1から自動探索。長さ4以下の短い語と長さ5〜12の乱択語、validation_wordsで検証。
//   空でないアルファベットでは経験的な一致。assume_state_boundとrandom_suffix_trialsは使えない。
// recover_weighted_automaton<Field>(alphabet, state_bound, oracle, options = {})
// 例: 「a の後に b がある位置の組」を数える関数 brute から評価器を作る。
// auto r = recover_weighted_automaton<Field>("ab", 3, brute);
// r.automaton.evaluate("aabbb") は Field(6)。Field は例として sirkit::ModInt998244353。
// alphabet (string_view): 入力に使える1バイト文字を重複なく並べる。例は "ab"。
// state_bound (size_t): 各文字で線形に更新できる状態の成分数の上限。
//   例は (定数1, a の個数, ab の組数) の3成分。文字列が長くても3で足りる。
// oracle: 空文字列を含む各語を string_view で受け取り、答えを Field で返す関数。
// options (WeightedRecoveryOptions): 省略時は照会した語でのみ一致を確認。
//   validation_words に追加の照合用の語を渡せる。実行例は Auto/README.md を参照。
// 語の評価を照会し、Hankel行列の基底から線形表現を求める。評価関数は純粋関数とする。
// assume_state_boundを指定する場合は、未知の表現の次元がstate_bound以下であることが前提。
// random_suffix_trialsで列を乱択できる。この場合はassume_state_boundを指定できない。
// oracle_threads>1は各Hankel行の未照会の語を並列に評価する。オラクルは並行呼び出しに対応すること。
// max_query_length は愚直解に渡す1語の長さの上限（既定は無制限）。自動検証は上限内の語だけを使う。
// 学習やvalidation_wordsで上限を超える語が必要なら、その語を渡す前にlength_error。
// 予算超過はlength_error。照会と得られた表現が矛盾する場合はdomain_error。
// 素数法のSirkit ModInt・ACL modint・Fraction・符号付き整数は保存と読み込みに対応。
// serialize_weighted_automaton(model) で保存し、deserialize_weighted_automaton<T>(text) で読み込む。
// 整数指定時はFractionで復元して整数基底に変換。中間値や評価の積和が範囲外ならoverflow_error。
// emit_weighted_automaton_cpp: Fraction版のみMath/Fraction.cppが必要。評価関数sirkit_synthesized::weighted_evaluateを出力する。

#ifndef SIRKIT_SYNTHESIS_WEIGHTED_AUTOMATON_HPP
#define SIRKIT_SYNTHESIS_WEIGHTED_AUTOMATON_HPP

#include <Math/Fraction.cpp>
#include <Math/Gaussian_Elimination.cpp>
#include <String/String_Radix_Order.cpp>

#include "assurance.hpp"
#include "field.hpp"
#include "oracle_batch.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <charconv>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <concepts>
#include <functional>
#include <locale>
#include <optional>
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

template<class T>
T add_product(T sum, T a, T b)
{
    if constexpr (std::signed_integral<T>)
    {
        constexpr auto lo = std::numeric_limits<T>::min();
        constexpr auto hi = std::numeric_limits<T>::max();
        if ((a > 0 && (b > hi / a || b < lo / a)) ||
            (a < 0 && ((b > 0 && a < lo / b) || (b < 0 && a < hi / b))))
            throw std::overflow_error("weighted automaton: product out of range");
        const auto product = a * b;
        if ((product > 0 && sum > hi - product) || (product < 0 && sum < lo - product))
            throw std::overflow_error("weighted automaton: sum out of range");
        return static_cast<T>(sum + product);
    }
    else
    {
        sum += a * b;
        return sum;
    }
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
            next[j] = add_product(next[j], state[i], row[j]);
    }
}

template<class Field>
[[nodiscard]] Field weighted_output(std::span<const Field> state, std::span<const Field> final)
{
    Field result{0};
    for (std::size_t i = 0; i < state.size(); ++i)
        result = add_product(result, state[i], final[i]);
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
    std::size_t max_query_length = std::numeric_limits<std::size_t>::max();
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

inline void check_query_length(std::size_t length, const WeightedRecoveryOptions &options)
{
    if (length > options.max_query_length)
        throw std::length_error("weighted automaton: max_query_length exceeded");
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
        check_query_length(size, options);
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
    if (!alphabet.empty() && bound > 0)
        check_query_length(bound - 1, options);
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

struct CandidateMismatch : std::domain_error
{
    using std::domain_error::domain_error;
};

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
            throw CandidateMismatch("weighted automaton: sampled rank exceeds the state bound");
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

template<class Field, class Oracle>
WeightedRecovery<Field> recover_candidate(
    std::string_view alphabet, std::size_t state_bound, Oracle &oracle,
    WeightedRecoveryOptions options, std::unordered_map<std::string, Field> &cache)
{
    const auto indices = weighted_detail::index_alphabet(alphabet);
    if (options.oracle_threads == 0)
        throw std::invalid_argument("weighted automaton: oracle_threads must be positive");
    if (options.assume_state_bound && options.random_suffix_trials != 0)
        throw std::invalid_argument("weighted automaton: sampled suffixes cannot certify recovery");
    for (const auto word : options.validation_words)
    {
        check_query_length(word.size(), options);
        for (const char letter : word)
            if (indices[static_cast<unsigned char>(letter)] == std::string_view::npos)
                throw std::invalid_argument("weighted automaton: validation word contains an invalid symbol");
    }
    auto remaining_bytes = options.max_word_bytes;
    const auto suffixes = weighted_detail::make_suffixes(alphabet, state_bound, options, remaining_bytes);
    // The empty-prefix row asks for every suffix before any other row.
    if (suffixes.size() > 32)
        cache.reserve(std::min(suffixes.size(), options.max_oracle_calls));
    std::size_t maximum_query_length = 0;
    for (const auto &sample : cache)
    {
        charge_words(remaining_bytes, sample.first.size());
        maximum_query_length = std::max(maximum_query_length, sample.first.size());
    }
    const auto remember = [&](std::string word, Field value) {
        maximum_query_length = std::max(maximum_query_length, word.size());
        cache.emplace(std::move(word), value);
    };
    const auto query = [&](std::string word) -> Field {
        check_query_length(word.size(), options);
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
                check_query_length(word.size(), options);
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
        throw CandidateMismatch("weighted automaton: model disagrees with an oracle sample");

    const auto assurance = options.assume_state_bound || alphabet.empty() ? Assurance::proven
                                                                          : Assurance::empirically_verified;
    return {std::move(model), assurance, cache.size(), maximum_query_length};
}

} // namespace weighted_detail

template<class Field, class Oracle>
    requires (!std::integral<Field>)
[[nodiscard]] WeightedRecovery<Field> recover_weighted_automaton(
    std::string_view alphabet, std::size_t state_bound, Oracle &&oracle,
    WeightedRecoveryOptions options = {})
{
    std::unordered_map<std::string, Field> cache;
    return weighted_detail::recover_candidate<Field>(alphabet, state_bound, oracle, options, cache);
}

template<class Field, class Oracle>
    requires (!std::integral<Field> && std::invocable<Oracle &, std::string_view>)
[[nodiscard]] WeightedRecovery<Field> recover_weighted_automaton(
    std::string_view alphabet, Oracle &&oracle, WeightedRecoveryOptions options = {})
{
    if (options.assume_state_bound || options.random_suffix_trials)
        throw std::invalid_argument("weighted automaton: automatic search requires exhaustive, empirical recovery");
    (void)weighted_detail::index_alphabet(alphabet);
    // Generate the same validation set for every candidate. Finish building
    // the strings before taking views, including for small-string storage.
    std::vector<std::string> probes(1);
    const auto short_limit = std::min<std::size_t>(4, options.max_query_length);
    for (std::size_t i = 0; i < probes.size() && probes[i].size() < short_limit; ++i)
    {
        if (probes.size() >= 128) break;
        for (char c : alphabet)
        {
            if (i != 0 && probes.size() >= 128) break;
            probes.push_back(probes[i] + c);
        }
    }
    if (!alphabet.empty())
    {
        std::mt19937_64 rng(options.seed);
        for (std::size_t i = 0; i < 32; ++i)
        {
            const auto length = 5 + i % 8;
            if (length > options.max_query_length) continue;
            std::string word(length, '\0');
            for (auto &c : word) c = alphabet[rng() % alphabet.size()];
            probes.push_back(std::move(word));
        }
    }
    std::vector<std::string_view> validation(options.validation_words.begin(), options.validation_words.end());
    for (const auto &word : probes)
    {
        weighted_detail::charge_words(options.max_word_bytes, word.size());
        validation.push_back(word);
    }
    options.validation_words = validation;
    std::unordered_map<std::string, Field> cache;
    for (std::size_t bound = 1; ; ++bound)
    {
        try
        {
            return weighted_detail::recover_candidate<Field>(alphabet, bound, oracle, options, cache);
        }
        catch (const weighted_detail::CandidateMismatch &)
        {
            // A nonempty alphabet needs at least bound suffixes. Other
            // exceptions (including oracle failures) must reach the caller.
            if (alphabet.empty() || bound >= options.max_suffixes)
                throw std::length_error("weighted automaton: automatic search exhausted the suffix budget");
        }
    }
}

namespace weighted_detail {

// The reachable prefix basis need not span the integer lattice. Adjoin one
// fractional successor at a time, keeping the representation equivalent.
template<std::signed_integral Integer>
WeightedAutomaton<Integer> integral_model(const WeightedAutomaton<Fraction> &model)
{
    const auto n = model.state_count();
    std::vector<Fraction> initial(model.initial().begin(), model.initial().end());
    std::vector<Fraction> final(model.final().begin(), model.final().end());
    std::vector<Matrix<Fraction>> matrices(model.transitions().begin(), model.transitions().end());

    // In the selected suffix coordinates each enlargement divides the index
    // by at least two. The initial index is at most n! * (2^63)^n.
    auto remaining = n * (64 + std::bit_width(n));
    for (;;)
    {
        std::vector<Fraction> row;
        for (const auto &matrix : matrices)
        {
            for (std::size_t i = 0; i < n; ++i)
            {
                if (std::ranges::all_of(matrix.row(i), &Fraction::is_integer))
                    continue;
                row.assign(matrix.row(i).begin(), matrix.row(i).end());
                break;
            }
            if (!row.empty()) break;
        }
        if (row.empty()) break;
        if (remaining-- == 0)
            throw std::domain_error("weighted automaton: no integral realization within the index bound");

        // Integer parts already belong to the lattice. Euclidean column
        // operations reduce the new vector to one fractional coordinate.
        for (auto &x : row) x -= x.trunc();
        std::size_t p = 0;
        while (row[p] == 0) ++p;
        for (std::size_t j = p + 1; j < n; ++j)
        {
            auto k = j;
            while (row[k] != 0)
            {
                const auto q = (row[k] / row[p]).trunc();
                row[k] -= q * row[p];
                // B[p] += q B[k], so coordinates transform by the inverse.
                initial[k] -= q * initial[p];
                final[p] += q * final[k];
                for (auto &matrix : matrices)
                    for (std::size_t i = 0; i < n; ++i)
                        matrix(p, i) += q * matrix(k, i);
                for (auto &matrix : matrices)
                    for (std::size_t i = 0; i < n; ++i)
                        matrix(i, k) -= q * matrix(i, p);
                if (row[k] != 0) std::swap(p, k);
            }
        }
        // The reduced numerator is coprime to d, so adjoining it is
        // equivalent to replacing the basis vector B[p] by B[p]/d.
        const Fraction d = row[p].denominator();
        initial[p] *= d;
        final[p] /= d;
        if (!final[p].is_integer())
            throw std::domain_error("weighted automaton: non-integral output");
        for (auto &matrix : matrices)
            for (std::size_t i = 0; i < n; ++i)
                if (i != p)
                {
                    matrix(p, i) /= d;
                    matrix(i, p) *= d;
                }
    }
    const auto convert = [](Fraction x) {
        if (!x.is_integer() || !std::in_range<Integer>(x.numerator()))
            throw std::overflow_error("weighted automaton: coefficient out of range");
        return static_cast<Integer>(x.numerator());
    };
    std::vector<Integer> start(n), output(n);
    std::ranges::transform(initial, start.begin(), convert);
    std::ranges::transform(final, output.begin(), convert);
    std::vector<Matrix<Integer>> result;
    for (const auto &matrix : matrices)
        std::ranges::transform(matrix.values(), result.emplace_back(n, n).values().begin(), convert);
    return {std::string(model.alphabet()), std::move(start), std::move(result), std::move(output)};
}

template<std::signed_integral Integer, class Oracle>
WeightedRecovery<Integer> recover_integer(std::string_view alphabet, std::optional<std::size_t> bound,
                                          Oracle &oracle, WeightedRecoveryOptions options)
{
    static_assert(sizeof(Integer) <= sizeof(std::int64_t));
    auto lift = [&](std::string_view word) {
        const auto value = std::invoke(oracle, word);
        if (!std::in_range<Integer>(value))
            throw std::overflow_error("weighted automaton: oracle value out of range");
        return Fraction(value);
    };
    auto recovered = bound ? recover_weighted_automaton<Fraction>(alphabet, *bound, lift, options)
                           : recover_weighted_automaton<Fraction>(alphabet, lift, options);
    return {integral_model<Integer>(recovered.automaton), recovered.assurance,
            recovered.oracle_calls, recovered.maximum_query_length};
}

} // namespace weighted_detail

template<std::signed_integral Integer, class Oracle>
[[nodiscard]] WeightedRecovery<Integer> recover_weighted_automaton(
    std::string_view alphabet, std::size_t state_bound, Oracle &&oracle,
    WeightedRecoveryOptions options = {})
{
    return weighted_detail::recover_integer<Integer>(alphabet, state_bound, oracle, options);
}

template<std::signed_integral Integer, class Oracle>
    requires std::invocable<Oracle &, std::string_view>
[[nodiscard]] WeightedRecovery<Integer> recover_weighted_automaton(
    std::string_view alphabet, Oracle &&oracle, WeightedRecoveryOptions options = {})
{
    return weighted_detail::recover_integer<Integer>(alphabet, std::nullopt, oracle, options);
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

template<class T>
concept Modular = requires(T x) { T::mod(); x.val(); } ||
                   requires(T x) { T::modulus; x.value(); };

template<class T>
std::uint32_t modulus()
{
    if constexpr (requires { T::mod(); })
        return T::mod();
    else
        return T::modulus;
}

template<Modular T>
auto residue(T x)
{
    if constexpr (requires { x.val(); })
        return x.val();
    else
        return x.value();
}

template<class T>
std::string domain()
{
    if constexpr (Modular<T>)
        return std::to_string(modulus<T>()); // Preserve the V1 prime-field format.
    else if constexpr (std::same_as<T, Fraction>)
        return "fraction64";
    else
    {
        static_assert(std::signed_integral<T> && sizeof(T) <= 8);
        return "i" + std::to_string(std::numeric_limits<T>::digits + 1);
    }
}

inline std::int64_t read_signed(std::istream &input)
{
    std::string token;
    std::int64_t value;
    if (!(input >> token))
        throw std::invalid_argument("weighted automaton: missing integer");
    const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), value);
    if (error != std::errc{} || end != token.data() + token.size())
        throw std::invalid_argument("weighted automaton: invalid signed integer");
    return value;
}

template<class T>
T read_value(std::istream &input)
{
    if constexpr (Modular<T>)
    {
        const auto x = read_unsigned(input);
        if (x >= modulus<T>())
            throw std::invalid_argument("weighted automaton: residue is out of range");
        return T(x);
    }
    else if constexpr (std::same_as<T, Fraction>)
    {
        const auto num = read_signed(input), den = read_signed(input);
        if (den <= 0)
            throw std::invalid_argument("weighted automaton: invalid denominator");
        return Fraction(num, den);
    }
    else
    {
        const auto x = read_signed(input);
        if (!std::in_range<T>(x))
            throw std::invalid_argument("weighted automaton: integer is out of range");
        return static_cast<T>(x);
    }
}

} // namespace weighted_detail

template<class Field>
[[nodiscard]] std::string serialize_weighted_automaton(const WeightedAutomaton<Field> &model)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << weighted_detail::kWeightedFormat << ' ' << weighted_detail::domain<Field>() << ' '
        << model.alphabet().size() << ' ' << model.state_count() << '\n';
    for (const char letter : model.alphabet())
        out << static_cast<unsigned int>(static_cast<unsigned char>(letter)) << ' ';
    out << '\n';
    const auto write_values = [&](auto values) {
        for (const auto value : values)
        {
            if constexpr (weighted_detail::Modular<Field>)
                out << weighted_detail::residue(value);
            else if constexpr (std::same_as<Field, Fraction>)
                out << value.numerator() << ' ' << value.denominator();
            else
                out << static_cast<std::int64_t>(value);
            out << ' ';
        }
        out << '\n';
    };
    write_values(model.initial());
    write_values(model.final());
    for (const auto &transition : model.transitions())
        write_values(transition.values());
    return out.str();
}

template<class Field>
[[nodiscard]] WeightedAutomaton<Field> deserialize_weighted_automaton(
    std::string_view text, std::size_t max_elements = 4'000'000)
{
    std::istringstream input{std::string(text)};
    input.imbue(std::locale::classic());
    std::string magic;
    if (!(input >> magic) || magic != weighted_detail::kWeightedFormat)
        throw std::invalid_argument("weighted automaton: unknown model format");
    std::string domain;
    if (!(input >> domain) || domain != weighted_detail::domain<Field>())
        throw std::invalid_argument("weighted automaton: model uses a different coefficient domain");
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
            value = weighted_detail::read_value<Field>(input);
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
[[nodiscard]] WeightedAutomaton<PrimeField<Mod>> deserialize_weighted_automaton(
    std::string_view text, std::size_t max_elements = 4'000'000)
{
    return deserialize_weighted_automaton<PrimeField<Mod>>(text, max_elements);
}

template<class Field>
[[nodiscard]] std::string emit_weighted_automaton_cpp(const WeightedAutomaton<Field> &model)
{
    constexpr bool modular = weighted_detail::Modular<Field>;
    constexpr bool rational = std::same_as<Field, Fraction>;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "// SPDX-License-Identifier: CC0-1.0\n"
        << "// Generated by Sirkit Auto: sirkit::synthesis::emit_weighted_automaton_cpp(model).\n"
        << "// https://github.com/reinsirk/sirkit-cpp-library/blob/main/Auto/include/sirkit/synthesis/weighted_automaton.hpp\n"
        << "// A fixed C++ template embeds the initial vector, per-symbol transition matrices and final vector.\n"
        << "// weighted_evaluate multiplies these in input order. The emitter runs locally without an AI service.\n"
        << "// Model: states=" << model.state_count() << ", symbols=" << model.alphabet().size() << ".\n"
        << "#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <limits>\n"
        << "#include <stdexcept>\n#include <string_view>\n";
    if constexpr (rational) out << "#include <Math/Fraction.cpp>\n";
    const auto type = modular ? "std::uint32_t" : rational ? "sirkit::Fraction" :
        "std::int" + std::to_string(sizeof(Field) * CHAR_BIT) + "_t";
    out << "\nnamespace sirkit_synthesized {\ninline " << type << " weighted_evaluate(std::string_view word)\n{\n"
        << "    using T = " << (modular ? "std::uint64_t" : type) << ";\n"
        << "    constexpr std::size_t n = " << model.state_count() << ";\n";
    if constexpr (modular)
        out << "    constexpr T modulus = " << weighted_detail::modulus<Field>() << "ULL;\n"
            << "    auto add = [](T s, T a, T b) { return (s + a * b) % modulus; };\n";
    else if constexpr (rational)
        out << "    auto add = [](T s, T a, T b) { return s + a * b; };\n";
    else
        out << R"cpp(    auto add = [](T sum, T a, T b) {
        constexpr auto lo = std::numeric_limits<T>::min();
        constexpr auto hi = std::numeric_limits<T>::max();
        if ((a > 0 && (b > hi / a || b < lo / a)) ||
            (a < 0 && ((b > 0 && a < lo / b) || (b < 0 && a < hi / b))))
            throw std::overflow_error("weighted automaton: product out of range");
        const auto product = a * b;
        if ((product > 0 && sum > hi - product) || (product < 0 && sum < lo - product))
            throw std::overflow_error("weighted automaton: sum out of range");
        return static_cast<T>(sum + product);
    };
)cpp";
    const auto integer = [&](std::int64_t x) {
        if (x == std::numeric_limits<std::int64_t>::min())
            out << "(-9223372036854775807LL-1)";
        else
            out << x;
    };
    const auto emit = [&](Field x) {
        if constexpr (modular)
            out << weighted_detail::residue(x);
        else if constexpr (rational)
        {
            out << "T{";
            integer(x.numerator());
            out << ',' << x.denominator() << '}';
        }
        else
            integer(x);
        out << ',';
    };
    out << "    constexpr std::array<unsigned char, " << model.alphabet().size() << "> alphabet{";
    for (const char letter : model.alphabet())
        out << static_cast<unsigned int>(static_cast<unsigned char>(letter)) << ',';
    out << "};\n    std::array<T, n> state{";
    for (const auto value : model.initial())
        emit(value);
    out << "};\n    constexpr std::array<T, n> output{";
    for (const auto value : model.final())
        emit(value);
    out << "};\n    static constexpr std::array<std::array<T, n*n>, alphabet.size()> matrices{{\n";
    for (const auto &transition : model.transitions())
    {
        out << "        {";
        for (const auto value : transition.values())
            emit(value);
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
        std::array<T, n> next{};
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                next[j] = add(next[j], state[i], matrices[index][i*n + j]);
        state = next;
    }
    T result{};
    for (std::size_t i = 0; i < n; ++i)
        result = add(result, state[i], output[i]);
    return )cpp" << (modular ? "static_cast<std::uint32_t>(result)" : "result") << R"cpp(;
}
} // namespace sirkit_synthesized
)cpp";
    return out.str();
}

// Keep calls with an explicit modulus, e.g. serialize_weighted_automaton<101>(m).
template<std::uint32_t Mod>
[[nodiscard]] std::string serialize_weighted_automaton(const WeightedAutomaton<PrimeField<Mod>> &model)
{
    return serialize_weighted_automaton<PrimeField<Mod>>(model);
}

template<std::uint32_t Mod>
[[nodiscard]] std::string emit_weighted_automaton_cpp(const WeightedAutomaton<PrimeField<Mod>> &model)
{
    return emit_weighted_automaton_cpp<PrimeField<Mod>>(model);
}

} // namespace sirkit::synthesis

#endif
