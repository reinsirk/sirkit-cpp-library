// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_DYNAMIC_INTERVAL_EXTREMUM_DEFINED
#include "../../../DataStructure/Dynamic_Interval_Extremum.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
template <class Error, class F>
void expect_error(F f)
{
    try
    {
        f();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

using Tree = sirkit::DynamicIntervalExtremum<int>;

// 比較結果が bool との双方向変換を持っていても、ID の順序で比較方向を切り替えられる。
struct Comparison
{
    bool value;
    Comparison(bool x) : value(x) {}
    operator bool() const { return value; }
};

void proxy_result()
{
    const auto less = [](int a, int b) -> Comparison { return a < b; };
    static_assert(std::strict_weak_order<decltype(less), int, int>);
    sirkit::DynamicIntervalExtremum<int, decltype(less)> tree(2);
    const auto first = tree.insert(0, 2, 5);
    const auto second = tree.insert(1, 2, 5);
    assert(tree.query(1)->id == first);
    tree.erase(first);
    const auto third = tree.insert(0, 2, 5);
    assert(tree.query(1)->id == second);
    assert(tree.query(0)->id == third);
    const auto largest = tree.insert(0, 2, 6);
    assert(tree.query(1)->id == largest);
    tree.erase(largest);
    assert(tree.query(1)->id == second);
    assert(tree.query(0)->id == third);
}

void basics()
{
    Tree empty;
    assert(empty.length() == 0 && empty.size() == 0 && empty.empty());
    auto id = empty.insert(0, 0, 4);
    assert(id == 0 && !empty.empty() && empty.active(id));
    assert(empty.erase(id) && !empty.active(id) && !empty.erase(id));
    empty.clear();
    Tree a(5);
    assert(!a.query(0));
    const auto left = a.insert(0, 2, -5);
    const auto right = a.insert(2, 5, -10);
    const auto gap = a.insert(4, 4, 99);
    assert(a.size() == 3 && a.active(gap));
    assert(a.query(1)->id == left && a.query(2)->id == right && a.query(4)->value == -10);
    const auto root = a.insert(0, 5, -5);
    auto saved = a.query(4);
    assert(saved->id == root && saved->value == -5 && a.query(1)->id == left);
    auto copy = a;
    a.erase(root);
    a.erase(left);
    assert(!a.query(0) && a.query(4)->id == right);
    assert(copy.query(0)->id == left && copy.query(4)->id == root);
    copy = a;
    assert(!copy.query(0) && copy.query(4)->id == right);
    Tree moved(std::move(copy));
    assert(copy.empty() && copy.length() == 0 && moved.size() == 2);
    copy = std::move(moved);
    assert(moved.length() == 0 && moved.empty() && copy.query(2)->id == right);
    copy.clear();
    assert(copy.length() == 5 && copy.empty() && !copy.query(4));
    assert(saved->id == root && saved->value == -5);
    assert(copy.insert(2, 5, 0) == 0 && copy.query(3)->value == 0);

    using I = std::int64_t;
    sirkit::DynamicIntervalExtremum<I, std::greater<>> minimum(7);
    const auto high = minimum.insert(0, 7, std::numeric_limits<I>::max());
    const auto low = minimum.insert(1, 6, std::numeric_limits<I>::min());
    assert(minimum.query(6)->id == high && minimum.query(5)->id == low);
    minimum.erase(low);
    assert(minimum.query(2)->id == high);

    expect_error<std::length_error>([]
                                    {
                                        Tree invalid(std::numeric_limits<std::size_t>::max());
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::out_of_range>([&]
                                    {
                                        empty.query(0);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        a.query(5);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        a.insert(3, 2, 0);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        a.insert(0, 6, 0);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        a.erase(4);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        copy.active(1);
                                    });
#endif
}

struct Interval
{
    int left, right, value;
    bool active = true;
};

template <class Compare>
void randomized(Compare cmp)
{
    std::mt19937 rng(3429373);
    auto draw = [&](int n)
    {
        return static_cast<int>(rng() % n);
    };
    for (int trial = 0; trial < 140; ++trial)
    {
        const int n = 1 + draw(100);
        sirkit::DynamicIntervalExtremum<int, Compare> tree(n, cmp), mirror(n, cmp);
        std::vector<Interval> list;
        std::size_t live = 0;
        auto check = [&](int i)
        {
            std::optional<std::size_t> best;
            for (std::size_t j = 0; j < list.size(); ++j)
            {
                const auto &v = list[j];
                if (v.active && v.left <= i && i < v.right && (!best || cmp(list[*best].value, v.value)))
                {
                    best = j;
                }
            }
            const auto a = tree.query(i), b = mirror.query(n - 1 - i);
            assert(a.has_value() == best.has_value() && b.has_value() == best.has_value());
            if (best)
            {
                assert(a->id == *best && b->id == *best);
                assert(a->value == list[*best].value && b->value == list[*best].value);
            }
        };
        for (int t = 0; t < 270; ++t)
        {
            const int type = draw(12);
            if (type < 6 || list.empty())
            {
                int l = draw(n + 1), r = draw(n + 1), value = draw(21) - 10;
                if (l > r)
                {
                    std::swap(l, r);
                }
                if (type == 0)
                {
                    l = 0;
                    r = n;
                }
                const auto id = tree.insert(l, r, value), reflected = mirror.insert(n - r, n - l, value);
                assert(id == list.size() && reflected == id);
                list.push_back({l, r, value});
                ++live;
            }
            else if (type <= 9)
            {
                const auto id = rng() % list.size();
                assert(tree.active(id) == list[id].active);
                const auto a = tree.erase(id), b = mirror.erase(id);
                assert(a == list[id].active && b == a && !tree.active(id));
                live -= a;
                list[id].active = false;
            }
            else if (type == 10 && draw(10) == 0)
            {
                tree.clear();
                mirror.clear();
                list.clear();
                live = 0;
            }
            assert(tree.size() == live && mirror.size() == live && tree.empty() == (live == 0));
            check(draw(n));
        }
        for (int i = 0; i < n; ++i)
        {
            check(i);
        }
    }
}

void exceptions()
{
    // 途中の節点で比較が失敗しても、他の節点への追加やIDは残らない。
    int budget = -1;
    auto cmp = [&budget](int a, int b)
    {
        if (budget >= 0 && budget-- == 0)
        {
            throw std::runtime_error("comparison");
        }
        return a < b;
    };
    sirkit::DynamicIntervalExtremum<int, decltype(cmp)> t(8, cmp);
    t.insert(1, 7, 5);
    for (int k = 0; k < 4; ++k)
    {
        budget = k;
        expect_error<std::runtime_error>([&]
                                         {
                                             t.insert(1, 7, 9);
                                         });
        budget = -1;
        assert(t.size() == 1);
        for (int i = 1; i < 7; ++i)
        {
            assert(t.query(i)->id == 0 && t.query(i)->value == 5);
        }
    }
    assert(t.insert(1, 7, 9) == 1);
    for (int i = 10; i < 20; ++i)
    {
        t.insert(0, 8, i);
    }
    t.erase(11);
    budget = 2;
    expect_error<std::runtime_error>([&]
                                     {
                                         t.query(0);
                                     });
    budget = -1;
    assert(t.query(0)->id == 10 && t.query(1)->value == 18);

    // 複数のIDを取り除いた後で照会が失敗しても、再試行で有効な候補を取り出せる。
    t.clear();
    for (int i = 0; i < 64; ++i)
    {
        t.insert(0, 8, i);
    }
    for (int i = 4; i < 64; ++i)
    {
        t.erase(i);
    }
    budget = 25;
    expect_error<std::runtime_error>([&]
                                     {
                                         t.query(7);
                                     });
    budget = -1;
    assert(t.size() == 4 && t.query(7)->id == 3 && t.query(0)->value == 3);

    struct Label
    {
        std::string text;
        bool &fail;
        Label(std::string s, bool &f)
            : text(std::move(s)), fail(f)
        {
        }
        Label(Label &&) noexcept = default;
        Label(const Label &other)
            : text(other.text), fail(other.fail)
        {
            if (fail)
            {
                throw std::runtime_error("copy");
            }
        }
    };
    bool fail = false;
    auto by_size = [](const Label &a, const Label &b)
    {
        return a.text.size() < b.text.size();
    };
    sirkit::DynamicIntervalExtremum<Label, decltype(by_size)> source(4), other(2);
    source.insert(0, 4, Label("ok", fail));
    source.insert(0, 3, Label("no", fail));
    fail = true;
    expect_error<std::runtime_error>([&]
                                     {
                                         source.query(0);
                                     });
    expect_error<std::runtime_error>([&]
                                     {
                                         other = source;
                                     });
    fail = false;
    assert(source.query(0)->value.text == "ok" && source.size() == 2);
    assert(other.length() == 2 && other.empty());
}

void history()
{
    // 全体だけを覆う状態と、一部分だけを覆う区間もある状態を行き来する。
    Tree tree(6);
    const auto fixed = tree.insert(0, 6, 7);
    const auto other = tree.insert(0, 6, 6);
    const auto local = tree.insert(2, 4, 8);
    assert(tree.query(2)->id == local && tree.query(4)->id == fixed);
    auto branch = tree;
    branch.erase(local);
    assert(branch.query(2)->id == fixed && tree.query(2)->id == local);
    Tree moved(std::move(branch));
    assert(moved.query(3)->id == fixed);
    moved.erase(fixed);
    assert(moved.query(5)->id == other);
    moved.clear();
    moved.insert(1, 2, 9);
    assert(moved.query(1)->value == 9 && !moved.query(2));

    for (int n : {31, 32, 33})
    {
        for (int live : {0, 1, 16, 17})
        {
            Tree subset(5);
            for (int i = 0; i < n; ++i)
            {
                subset.insert(2, 3, i);
            }
            for (int i = live; i < n; ++i)
            {
                subset.erase(i);
            }
            subset.insert(0, 1, 99);
            const auto result = subset.query(2);
            assert(live ? result && result->value == live - 1 : !result);
            assert(subset.query(0)->value == 99);
        }
    }
    Tree all(200000);
    for (int i = 0; i < 100000; ++i)
    {
        all.insert(0, all.length(), i);
    }
    for (int i = 1; i < 100000; ++i)
    {
        all.erase(i);
    }
    const auto first = all.query(0);
    assert(first->id == 0 && first->value == 0 && all.query(199999)->id == 0);
    assert(all.size() == 1);
    std::weak_ptr<int> watch;
    sirkit::DynamicIntervalExtremum<std::shared_ptr<int>> ptrs(1);
    {
        auto object = std::make_shared<int>(5);
        watch = object;
        ptrs.erase(ptrs.insert(0, 1, object));
    }
    ptrs.clear();
    assert(watch.expired());
}
} // namespace

int main()
{
    proxy_result();
    basics();
    randomized(std::less<>{});
    randomized(std::greater<>{});
    randomized([](int x, int y)
               {
                   return std::abs(x) < std::abs(y);
               });
    exceptions();
    history();
}
