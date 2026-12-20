// SPDX-License-Identifier: CC0-1.0
// Fit once from small examples, then answer queries from stdin.
#include <sirkit/synthesis/dfa.hpp>
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/greedy.hpp>
#include <sirkit/synthesis/incremental.hpp>
#include <sirkit/synthesis/monoid.hpp>
#include <sirkit/synthesis/recurrence.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace sirkit::synthesis;
using Field = PrimeField<998244353>;
using Int = std::int64_t;

bool has_query()
{
    if (!std::cin.eof()) std::cin >> std::ws;
    return !std::cin.eof();
}

void weighted()
{
    const auto count = [](std::string_view s) {
        Field result = 0;
        for (std::size_t i = 0; i < s.size(); ++i)
            for (std::size_t j = i + 1; j < s.size(); ++j)
                if (s[i] == 'a' && s[j] == 'b') result += 1;
        return result;
    };
    const auto model = recover_weighted_automaton<Field>("ab", 3, count, {.assume_state_bound = true});
    std::string word;
    while (has_query())
    {
        std::cin >> std::quoted(word);
        std::cout << model.automaton.evaluate(word).value() << '\n';
    }
}

void dfa()
{
    const auto model = learn_bounded_dfa("01", 4, [](std::string_view s) {
        return s.find("101") != std::string_view::npos;
    });
    std::string word;
    while (has_query())
    {
        std::cin >> std::quoted(word);
        std::cout << model.automaton.accepts(word) << '\n';
    }
}

void recurrence()
{
    std::vector<Field> terms{0, 1};
    for (int i = 2; i < 16; ++i) terms.push_back(terms[i - 1] + terms[i - 2]);
    const auto fit = guess_polynomial_recurrence<Field>(terms, 2, 0, {.holdout_terms = 5}).value();
    const std::array<Field, 2> initial{0, 1};
    std::uint64_t n;
    while (has_query())
    {
        std::cin >> n;
        std::cout << fit.recurrence.term(initial, n).value() << '\n';
    }
}

void sparse()
{
    const auto fit = interpolate_sparse<Field>(1000, 3, [](Field x) {
        return 3 - 2 * x + 7 * x.pow(1000);
    }, {.assume_bounds = true}).value();
    Int x;
    while (has_query())
    {
        std::cin >> x;
        std::cout << fit.evaluate(Field(x)).value() << '\n';
    }
}

void monoid()
{
    const auto best = [](std::span<const Int> a) {
        std::optional<Int> answer;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            Int sum = 0;
            for (Int x : a.subspan(i))
            {
                sum += x;
                if (!answer || sum > *answer) answer = sum;
            }
        }
        return answer;
    };
    const std::vector<std::vector<Int>> train{{}, {-8, -2, -5}, {4, -1, 3, -8}};
    const std::vector<std::vector<Int>> check{{-7, 3, 4, -2}};
    const auto fit = synthesize_interval_monoid(best, train, check).value();
    with_interval_monoid(fit.kind, []<class M> {
        std::size_t n;
        while (has_query())
        {
            std::cin >> n;
            auto node = M::e();
            for (std::size_t i = 0; i < n; ++i)
            {
                Int x;
                std::cin >> x;
                node = M::op(node, M::lift(x));
            }
            auto value = M::extract(node);
            if (value) std::cout << *value << '\n';
            else std::cout << "empty\n";
        }
    });
}

void incremental()
{
    const std::vector<std::vector<Field>> train{{}, {1}, {8}, {-5, 1}, {2, 3, 4}};
    const std::vector<std::vector<Field>> check{{2, 4, 6}};
    const auto fit = synthesize_incremental<Field>(train, check, [](std::span<const Field> a) {
        Field sum = 0;
        for (auto x : a) sum += x;
        return sum;
    }).value();
    IncrementalWindow<Field> window(fit.model);
    while (has_query())
    {
        std::string op;
        std::cin >> op;
        if (op == "pop") (void)window.pop_front();
        else
        {
            Int x;
            std::cin >> x;
            if (op == "push") window.push_back(x);
            else if (op == "slide") window.slide(x);
            else throw std::invalid_argument("unknown window operation");
        }
        const Field sum = window.value().value();
        std::cout << sum.value() << '\n';
    }
}

void greedy()
{
    using Job = GreedyItem<2>;
    const auto cost = [](std::span<const Job> jobs) {
        std::uint64_t time = 0, total = 0;
        for (auto [duration, weight] : jobs)
        {
            time += duration;
            total += time * weight;
        }
        return total;
    };
    const std::array pairs{std::array{Job{1, 1}, Job{2, 10}}, std::array{Job{2, 3}, Job{3, 4}},
                           std::array{Job{2, 2}, Job{3, 4}}};
    const std::vector<std::vector<Job>> check{{{9, 2}, {2, 3}, {5, 7}}};
    const auto fit = synthesize_greedy_order<2>(pairs, check, cost).value();
    while (has_query())
    {
        std::size_t n;
        std::cin >> n;
        std::vector<Job> jobs(n);
        for (auto &[duration, weight] : jobs) std::cin >> duration >> weight;
        std::sort(jobs.begin(), jobs.end(), fit.order);
        std::cout << cost(jobs) << '\n';
    }
}
} // namespace

int main(int argc, char **argv)
try
{
    if (argc != 2) return 2;
    std::cin.exceptions(std::ios::failbit | std::ios::badbit);
    const std::string_view name = argv[1];
    if (name == "weighted") weighted();
    else if (name == "dfa") dfa();
    else if (name == "recurrence") recurrence();
    else if (name == "sparse") sparse();
    else if (name == "monoid") monoid();
    else if (name == "incremental") incremental();
    else if (name == "greedy") greedy();
    else return 2;
}
catch (const std::exception &error)
{
    std::cerr << argv[1] << ": " << error.what() << '\n';
    return 1;
}
