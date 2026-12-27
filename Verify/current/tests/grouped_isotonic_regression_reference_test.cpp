// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Grouped_Isotonic_Regression.cpp"
#include "../../../Algorithm/Grouped_Isotonic_Regression.cpp"
#include "../../../Algorithm/Isotonic_Regression.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Model = sirkit::GroupedIsotonicL1;
using Terms = std::vector<Model::Term>;
using I = std::int64_t;
using U = std::uint64_t;
using Groups = std::vector<std::vector<I>>;
constexpr I low = std::numeric_limits<I>::min(), high = std::numeric_limits<I>::max();
constexpr U max_cost = std::numeric_limits<U>::max();

// 小さい値域での独立解。各値を下限にした後半の最小費用をDPで求め、同点なら最小の値から復元する。
Model::Result reference(const Groups &groups, const Terms &terms)
{
    if (terms.empty())
    {
        return {0, {}};
    }
    std::vector<I> choices;
    for (const auto &[id, shift] : terms)
    {
        for (const auto x : groups[id])
        {
            choices.push_back(x + shift);
        }
    }
    std::sort(choices.begin(), choices.end());
    choices.erase(std::unique(choices.begin(), choices.end()), choices.end());
    const auto width = choices.size();
    std::vector dp(terms.size() + 1, std::vector<U>(width));
    std::vector arg(terms.size(), std::vector<std::size_t>(width));
    for (std::size_t i = terms.size(); i-- > 0;)
    {
        const auto [id, shift] = terms[i];
        for (std::size_t j = width; j-- > 0;)
        {
            U cost = dp[i + 1][j];
            for (const I x : groups[id])
            {
                const auto delta = x + shift - choices[j];
                cost += static_cast<U>(delta >= 0 ? delta : -delta);
            }
            dp[i][j] = cost;
            arg[i][j] = j;
            if (j + 1 < width && cost > dp[i][j + 1])
            {
                dp[i][j] = dp[i][j + 1];
                arg[i][j] = arg[i][j + 1];
            }
        }
    }
    std::vector<I> values;
    std::size_t at = 0;
    for (const auto &row : arg)
    {
        at = row[at];
        values.push_back(choices[at]);
    }
    return {dp[0][0], values};
}

void compare(const Model &model, const Terms &terms, const Model::Result &expect)
{
    const auto answer = model.fit(terms);
    assert(answer.cost == expect.cost && model.minimum_cost(terms) == expect.cost);
    assert(answer.values == expect.values);
}

template <class Error, class Fn> void rejects(Fn call)
{
    try
    {
        call();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

void boundaries()
{
    const Model empty;
    assert(empty.size() == 0 && empty.empty());
    compare(empty, {}, {0, {}});
    const Model model(Groups{{high, low}, {low}, {high}, {0}, {1, 2, 3}});
    assert(model.size() == 5 && !model.empty());
    compare(model, {{0}}, {max_cost, {low}});
    compare(model, {{2}, {1}}, {max_cost, {low, low}});
    compare(model, {{1, high}, {2, low}}, {0, {-1, -1}});
    compare(model, {{3, high}, {3, low}}, {max_cost, {low, low}});
    compare(model, {{2}, {2}, {2}, {2}}, {0, {high, high, high, high}});
    compare(model, {{4}, {3, 0}}, {4, {1, 1}});
    compare(model, {{0}, {3, high}}, {max_cost, {low, high}});
    Terms terms(19, {1});
    terms.back() = {2};
    std::vector<I> fit(19, low);
    fit.back() = high;
    compare(model, terms, {0, fit});
    terms.front() = {2};
    compare(model, terms, {max_cost, fit});
    rejects<std::overflow_error>([&] { (void)model.fit(Terms{{1, -1}}); });
    rejects<std::overflow_error>([&] { (void)model.minimum_cost(Terms{{2, 1}}); });
    rejects<std::overflow_error>([&] { (void)model.minimum_cost(Terms{{0}, {0}}); });
    rejects<std::overflow_error>([&] { (void)Model(Groups{{low, low, high, high}}); });
    const Model wide(Groups{{low, low, low, low, low}, {high, high, high, high}, {high, high}, {low, low, low}});
    rejects<std::overflow_error>([&] { (void)wide.minimum_cost(Terms{{1}, {0}}); });
    rejects<std::overflow_error>([&] { (void)wide.fit(Terms{{2}, {3}}); });
    const Model repeated(Groups{{low, low, low}, {high, high, high, high}});
    rejects<std::overflow_error>([&] { (void)repeated.fit(Terms{{1}, {0}}); });
    using sirkit::detail::grouped_isotonic_size;
    assert(grouped_isotonic_size(high - 1, 1) == high);
    rejects<std::length_error>([] { (void)grouped_isotonic_size(high, 1); });
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::invalid_argument>([] { (void)Model(Groups{{}}); });
    rejects<std::out_of_range>([&] { (void)model.fit(Terms{{5}}); });
#endif
    auto copy = model;
    auto moved = std::move(copy);
    assert(copy.empty());
    copy = moved;
    moved = Model{};
    compare(copy, {{4}}, {2, {2}});
    copy = std::move(moved);
    assert(copy.empty() && moved.empty());
}

// 端の組が全体の半数前後を占める。中央値への同点と、途中の1項だけが逆側にある場合を含む。
void dominant_endpoint()
{
    for (const int count : {2, 8, 16, 17, 32})
    {
        for (int size = std::max(1, count - 2); size <= count; ++size)
        {
            Groups groups{{}, {3}};
            for (int i = size; i > 0; --i)
            {
                groups[0].push_back((i - 1) / 2);
            }
            const Model model(groups);
            for (const bool first : {false, true})
            {
                const I shift = first ? 5 : -5;
                const auto edge = first ? 0 : count - 1;
                for (const I gap : {-1, 0, 1})
                {
                    const I level = shift + (first ? 0 : (size - 1) / 2) + gap;
                    Terms terms(count, {1, level - 3});
                    terms[edge] = {0, shift};
                    compare(model, terms, reference(groups, terms));
                    terms[first ? count / 2 : (count - 1) / 2].shift += first ? 2 : -2;
                    compare(model, terms, reference(groups, terms));
                }
            }
        }
    }
}

void many_terms()
{
    const Model single(Groups{{0}});
    std::vector<I> values;
    Terms order;
    for (int i = 0; i < 100000; ++i)
    {
        const I x = (i * 4319LL) % 12587 - 6969;
        values.push_back(x);
        order.push_back({0, x});
    }
    const auto expect = sirkit::isotonic_regression_l1(values);
    compare(single, order, {expect.cost, expect.values});
}

void large_gaps()
{
    const Groups groups{{0}, {-1, 0, 1}, {0, 0}, {-5, 3, 4, 5}};
    const Model model(groups);
    // 境界を更新すると観測値が残らない組と、複数の値が残る組が混在する。
    for (const I gap : {I{1} << 31, (I{1} << 31) + 1, I{1} << 53})
    {
        for (const int pos : {0, 1, 15, 17, 32, 34})
        {
            for (const I shift : {-gap, gap})
            {
                Terms terms;
                for (int i = 0; i < 35; ++i)
                {
                    terms.push_back({static_cast<std::size_t>(i % 4), i == pos ? shift : 3 - i % 7});
                }
                compare(model, terms, reference(groups, terms));
            }
        }
    }
    // 長い列の先頭をまとめて除くとき、求める順位の直前に同値が並ぶ。
    for (int count = 3; count <= 24; ++count)
    {
        Groups sizes{{1}, {5, 5}, std::vector<I>(count, 2)};
        sizes[2][0] = -1;
        const Model skew(sizes);
        for (const Terms &terms : {Terms{{1}, {2}, {0}}, Terms{{1}, {0}, {2, -4}}, Terms{{2, 8}, {1}, {0}}})
        {
            compare(skew, terms, reference(sizes, terms));
        }
    }
}
} // namespace

int main()
{
    boundaries();
    dominant_endpoint();
    many_terms();
    large_gaps();
    // 全ての長さ5の列について、偶数・奇数個の観測と同点を混ぜる。
    const Groups alphabet{{-2}, {2}, {1, -1}, {0, 0, 2}, {-1, 1, 1, -1}};
    const Model pooled(alphabet);
    for (int mask = 0; mask < 3125; ++mask)
    {
        int code = mask;
        Terms terms;
        for (int i = 0; i < 5; ++i)
        {
            terms.push_back({static_cast<std::size_t>(code % 5)});
            code /= 5;
        }
        compare(pooled, terms, reference(alphabet, terms));
    }
    std::mt19937 rng(490);
    for (int test = 0; test < 700; ++test)
    {
        Groups groups(1 + rng() % 11);
        for (auto &group : groups)
        {
            group.resize(1 + rng() % 16);
            for (auto &x : group)
            {
                x = static_cast<int>(rng() % 41) - 20;
            }
        }
        const Model model(groups);
        for (const auto k : {1u, 2u, 7u, 15u, 16u, 17u, 18u, 29u})
        {
            Terms terms;
            for (unsigned i = 0; i < k; ++i)
            {
                terms.push_back({rng() % groups.size(), static_cast<int>(rng() % 15) - 7});
            }
            compare(model, terms, reference(groups, terms));
        }
    }
    // 順位3を探すとき、左の2番目を捨てると中央値そのものを失う。
    compare(Model(Groups{{1, 1, 1, 1}, {0}}), {{0}, {1}}, {1, {1, 1}});
    // 公開例と同じ観測を再利用し、平行移動ごとに別の値を選ぶ。
    const Model example(Groups{{9, 7, 8}, {0, 2}, {4}});
    compare(example, {{0, -3}, {1}, {2}}, {9, {4, 4, 4}});
    compare(example, {{1}, {1, 3}, {0}}, {6, {0, 3, 8}});
    // 併合の区切りと二分探索の境目。部分列だけPAVAを適用したときの同点処理も確認する。
    for (const int n : {15, 16, 17, 32, 33, 128})
    {
        Terms order;
        for (int i = 0; i < n; ++i)
        {
            order.push_back({static_cast<std::size_t>(i % 5), (i / 8) * 3 + 3 - i % 8});
        }
        compare(pooled, order, reference(alphabet, order));
    }
    const Model unbalanced(Groups{{3}, std::vector<I>(200000, -5), {1, 2, 3, 4}});
    compare(unbalanced, {{0}, {1}, {2}}, {12, {-5, -5, 2}});
}
