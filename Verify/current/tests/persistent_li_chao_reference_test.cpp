// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Persistent_Li_Chao_Tree.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using Tree = sirkit::PersistentLiChaoTree<std::int64_t>;
using Line = Tree::Line;
using Version = Tree::Version;

void test_snapshot()
{
    Tree tree({0, 1, 2, 3});
    auto [empty, initial] = tree.snapshot({});
    assert(!empty.get(initial, 0) && empty.node_count() == 0);
    assert(empty.get(empty.add_line(initial, {0, 8}), 1) == 8);
    const auto partial = tree.add_segment({}, 0, 1, {0, -1});
    auto current = partial;
    for (int i = 2; i <= 200; ++i)
    {
        current = tree.add_segment(current, 2, 4, {0, -i});
    }
    assert(tree.node_count() > 100);
    const auto previous = tree.node_count();
    auto [copy, latest] = tree.snapshot(current);
    assert(copy.node_count() <= 7 && tree.node_count() == previous);
    assert(copy.get(latest, 0) == -1 && !copy.get(latest, 1));
    assert(copy.get(latest, 2) == -200 && copy.get(latest, 3) == -200);
    assert(copy.get(copy.add_line(latest, {0, -5}), 1) == -5);
    assert(!copy.get(latest, 1) && !tree.get(partial, 2));
    const auto count = copy.node_count();
    Tree independent = copy;
    assert(independent.node_count() == count);
    Tree moved(std::move(copy));
    assert(copy.node_count() == 0 && !copy.get({}, 1));
    assert(!copy.get(copy.add_line({}, {0, -10}), 1));
    assert(moved.node_count() == count && moved.get(latest, 2) == -200);
    copy = std::move(moved);
    assert(moved.node_count() == 0 && copy.node_count() == count);

    Tree unchanged({0, 1});
    const auto v = unchanged.add_line({}, {-1, 1});
    const auto w = unchanged.add_segment(v, 0, 1, {0, 0});
    const auto saved = unchanged.node_count();
    const auto same = unchanged.add_line(w, {0, 0});
    assert(unchanged.node_count() == saved);
    assert(unchanged.get(same, 0) == 0 && unchanged.get(same, 1) == 0);
    assert(unchanged.get(v, 0) == 1);
}

void test_bytes()
{
    using ByteTree = sirkit::PersistentLiChaoTree<std::int8_t>;
    std::vector<std::int8_t> xs;
    for (int i = 127; i >= -128; --i)
    {
        xs.push_back(static_cast<std::int8_t>(i));
    }
    ByteTree tree(xs);
    auto v = tree.add_line({}, {1, 0});
    v = tree.add_segment(v, -50, 7, {0, -100});
    for (const auto x : xs)
    {
        assert(tree.get(v, x) == (x >= -50 && x < 7 ? -100 : x));
    }
}

void test_boundaries()
{
    Tree empty({});
    assert(!empty.get(empty.add_segment({}, -1, 5, {1, 2}), 0));
    assert(!empty.get(empty.add_line({}, {1, 3}), 0));
    Tree tree({6, -10, 0, 0, 20});
    const auto full = tree.add_line({}, {0, std::numeric_limits<std::int64_t>::max()});
    assert(tree.get(full, 20) == std::numeric_limits<std::int64_t>::max());
    const auto partial = tree.add_segment({}, -11, 6, {1, 10});
    assert(tree.get(partial, -10) == 0);
    assert(tree.get(partial, 0) == 10);
    assert(!tree.get(partial, 6));
    assert(!tree.get(partial, 21) && !tree.get(partial, 2));
    const auto nonoverlapping = tree.add_segment(partial, 1, 5, {0, -1});
    assert(tree.get(nonoverlapping, 0) == 10);
    const auto same = tree.add_segment(partial, -11, 6, {1, 10});
    assert(tree.get(same, 0) == 10);
    const auto dominant = tree.add_line({}, {0, -1});
    const auto replace = tree.add_line(dominant, {0, -2});
    assert(tree.get(replace, -10) == -2);
    assert(tree.get(dominant, -10) == -1);
    Tree assigned({100});
    assigned = tree;
    assert(assigned.get(assigned.add_line({}, {0, 3}), -10) == 3);
    assigned = Tree({50});
    assert(assigned.get(assigned.add_line({}, {0, 4}), 50) == 4);
}

void test_random()
{
    struct BoundedLine
    {
        std::int64_t from;
        std::int64_t to;
        Line line;
    };
    std::mt19937 random(93018);
    for (int trial = 0; trial < 36; ++trial)
    {
        std::vector<std::int64_t> xs;
        for (int i = 0; i < 28; ++i)
        {
            xs.push_back(static_cast<int>(random() % 250) - 125);
        }
        Tree tree(xs);
        std::vector<Version> versions(1);
        std::vector<std::vector<BoundedLine>> model(1);
        for (int step = 0; step < 220; ++step)
        {
            const auto older = random() % versions.size();
            const Line line{static_cast<int>(random() % 73) - 36, static_cast<int>(random() % 81) - 40};
            auto copy = model[older];
            std::int64_t low = static_cast<int>(random() % 260) - 130;
            std::int64_t high = static_cast<int>(random() % 260) - 130;
            if (high < low)
            {
                std::swap(high, low);
            }
            if (random() % 3 == 0)
            {
                versions.push_back(tree.add_line(versions[older], line));
                low = -1000;
                high = 1000;
            }
            else
            {
                versions.push_back(tree.add_segment(versions[older], low, high, line));
            }
            copy.push_back({low, high, line});
            model.push_back(std::move(copy));
            for (const auto index : {std::size_t(older), versions.size() - 1})
            {
                for (const auto x : xs)
                {
                    std::optional<std::int64_t> expected;
                    for (const auto &[l, r, f] : model[index])
                    {
                        if (l <= x && x < r)
                        {
                            const auto y = x * f.slope + f.intercept;
                            if (!expected || y < *expected)
                            {
                                expected = y;
                            }
                        }
                    }
                    assert(tree.get(versions[index], x) == expected);
                }
                if (step % 17 == 0)
                {
                    auto [copy, saved] = tree.snapshot(versions[index]);
                    assert(copy.node_count() <= 2 * xs.size() - 1);
                    const auto extra = copy.add_line(saved, {0, -5000});
                    for (const auto x : xs)
                    {
                        assert(copy.get(saved, x) == tree.get(versions[index], x));
                        assert(copy.get(extra, x) == -5000);
                    }
                }
            }
        }
    }
}

void test_branching()
{
    using T = std::int64_t;
    constexpr int n = 1021;
    std::vector<T> xs;
    for (int i = 0; i < n; ++i)
    {
        xs.push_back(2 * i - n);
    }
    std::mt19937 rng(39401);
    std::shuffle(xs.begin(), xs.end(), rng);
    Tree copy({});
    std::vector<Version> versions(1);
    {
        Tree tree(xs);
        for (int i = 0; i < n; ++i)
        {
            const T x = xs[i];
            versions.push_back(tree.add_segment(versions.back(), x, x + 1, {0, i}));
        }
        copy = tree;
        // コピー時点の版を両側で使い、異なる値を同じ座標に書き加える。
        for (int i = 0; i < 3 * n; ++i)
        {
            const T x = xs[i % n];
            auto v = tree.add_segment(versions.back(), x, x + 1, {0, -1 - i});
            auto w = copy.add_segment(versions.back(), x, x + 1, {0, -2 - i});
            assert(tree.get(v, x) == -1 - i);
            assert(copy.get(w, x) == -2 - i);
            assert(tree.get(versions.back(), x) == i % n);
            assert(copy.get(versions.back(), x) == i % n);
        }
    }
    // 元の木を破棄した後でも、途中の版から更新・照会できる。
    auto moved = std::move(copy);
    auto more = moved.add_line(versions.back(), {0, -50});
    Tree assigned({42});
    assigned = std::move(moved);
    for (int j = 0; j < n; ++j)
    {
        T x = xs[j];
        assert(!assigned.get(versions[j], x));
        assert(assigned.get(versions[j + 1], x) == j);
        assert(assigned.get(more, x) == -50);
        assert(!assigned.get(more, x + 1));
    }
}

void test_coordinate_buckets()
{
    using T = std::int64_t;
    const auto lo = std::numeric_limits<T>::min();
    const auto hi = std::numeric_limits<T>::max();
    // 符号をまたぐ全域、空の区画、1つの区画に偏った座標をまとめて調べる。
    std::vector<T> xs{hi, lo};
    for (int i = 0; i < 600; ++i)
    {
        xs.push_back(2 * i - 400);
    }
    Tree tree(xs);
    const auto one = tree.add_line({}, {0, hi});
    const auto inside = tree.add_segment(one, -151, 270, {-3, 0});
    const auto left = tree.add_segment(inside, lo, lo + 1, {0, lo});
    const auto empty = tree.add_segment(left, lo / 2, lo / 3, {0, -10000});
    assert(!tree.get(inside, lo / 2));
    assert(!tree.get(inside, hi / 2));
    for (auto x : xs)
    {
        const T y = -151 <= x && x < 270 ? -3 * x : hi;
        assert(tree.get(one, x) == hi);
        assert(tree.get(inside, x) == y);
        assert(tree.get(left, x) == (x == lo ? lo : y));
        assert(tree.get(empty, x) == tree.get(left, x));
    }
    for (int half : {127, 128, 129})
    {
        std::vector<std::int16_t> points;
        for (int i = -half; i < half; ++i)
        {
            points.push_back(i * 13);
        }
        sirkit::PersistentLiChaoTree<std::int16_t> t(points);
        const auto v = t.add_line({}, {0, 10000});
        for (auto x : points)
        {
            const auto w = t.add_segment(v, x - 1, x + 1, {1, 3});
            assert(t.get(w, x) == x + 3);
            assert(!t.get(w, x - 1));
            if (x > points.front())
            {
                assert(t.get(w, x - 13) == 10000);
            }
        }
    }
}

#ifndef SKIP_RUNTIME_CHECKS
template <class Error, class Function>
void expect_failure(Function fn)
{
    bool rejected = false;
    try
    {
        fn();
    }
    catch (const Error &)
    {
        rejected = true;
    }
    assert(rejected);
}
#endif
} // namespace

int main(int argc, char **argv)
{
#ifndef SKIP_RUNTIME_CHECKS
    Tree tree({1, 2});
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        tree.add_segment({}, 2, 1, {0, 0});
        return 1;
    }
    expect_failure<std::invalid_argument>([&]
                                          {
                                              tree.add_segment({}, 2, 1, {0, 0});
                                          });
    const auto v = tree.add_line({}, {0, 1});
    const Tree other({1, 2});
    expect_failure<std::out_of_range>([&]
                                      {
                                          other.get(v, 1);
                                      });
    expect_failure<std::out_of_range>([&]
                                      {
                                          static_cast<void>(other.snapshot(v));
                                      });
#endif
    static_cast<void>(argc);
    static_cast<void>(argv);
    test_snapshot();
    test_bytes();
    test_boundaries();
    test_branching();
    test_coordinate_buckets();
    test_random();
}
