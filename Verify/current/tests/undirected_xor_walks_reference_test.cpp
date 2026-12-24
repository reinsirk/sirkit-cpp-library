// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Undirected_Xor_Walks.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <utility>
#include <cassert>
#include <limits>
#include <random>
#include <vector>

namespace
{
using Edge = sirkit::XorWalkEdge;
constexpr std::uint64_t kHigh = std::uint64_t{1} << 63;

std::vector<std::array<bool, 16>> enumerate_walks(int n, std::span<const Edge> edges, int source)
{
    std::vector<std::array<bool, 16>> known(n);
    known[source][0] = true;
    for (bool changed = true; changed;)
    {
        changed = false;
        for (const auto &[u, v, weight] : edges)
        {
            for (std::uint64_t x = 0; x < 16; ++x)
            {
                if (known[u][x] && !known[v][x ^ weight])
                {
                    known[v][x ^ weight] = true;
                    changed = true;
                }
                if (known[v][x] && !known[u][x ^ weight])
                {
                    known[u][x ^ weight] = true;
                    changed = true;
                }
            }
        }
    }
    return known;
}

void check(int n, const std::vector<Edge> &edges)
{
    const sirkit::UndirectedXorWalks walks(n, edges);
    assert(walks.size() == n && walks.empty() == (n == 0));
    int components = 0;
    std::array<std::uint64_t, 16> counts{};
    for (int u = 0; u < n; ++u)
    {
        const auto expected = enumerate_walks(n, edges, u);
        int first = n, size = 0;
        for (int v = 0; v < n; ++v)
        {
            std::optional<std::uint64_t> lowest, highest;
            unsigned rank = 0;
            for (std::uint64_t x = 0; x < 16; ++x)
            {
                assert(walks.attainable(u, v, x) == expected[v][x]);
                if (expected[v][x])
                {
                    lowest = lowest.value_or(x);
                    highest = x;
                    assert(walks.kth_xor(u, v, rank) == x);
                    ++rank;
                }
            }
            assert(walks.min_xor(u, v) == lowest);
            assert(walks.max_xor(u, v) == highest);
            assert(!walks.attainable(u, v, 16));
            assert(walks.connected(u, v) == bool(lowest));
            assert(!walks.kth_xor(u, v, rank));
            if (lowest)
            {
                first = std::min(first, v);
                ++size;
                assert(rank == (1u << walks.xor_rank(v)));
            }
            if (u < v && lowest)
            {
                for (auto k = *lowest; k < 16; ++k)
                {
                    ++counts[k];
                }
            }
        }
        assert(walks.component_size(u) == size);
        components += (first == u);
    }
    assert(walks.component_count() == components);
    assert(walks.pair_count() == counts.back());
    for (std::uint64_t k = 0; k < 16; ++k)
    {
        assert(walks.count_pairs_at_most(k) == counts[k]);
        const auto below = k ? counts[k - 1] : 0;
        assert(walks.count_pairs_below(k) == below);
        assert(walks.count_pairs_equal(k) == counts[k] - below);
        assert(walks.count_pairs_in(k, 15) == counts.back() - below);
    }
    assert(walks.count_pairs_at_most(std::numeric_limits<std::uint64_t>::max()) == counts.back());
}

using Word = std::uint64_t;
using Walks = sirkit::UndirectedXorWalks;
constexpr Word kMax = std::numeric_limits<Word>::max();

// Trees realize arbitrary labels up to XOR by a common constant.
void check_labels(const std::vector<std::vector<Word>> &parts)
{
    std::vector<Edge> edges;
    std::vector<Word> pairs;
    int n = 0;
    for (const auto &a : parts)
    {
        for (int i = 1; i < static_cast<int>(a.size()); ++i)
        {
            edges.push_back({n, n + i, a.front() ^ a[i]});
            for (int j = 0; j < i; ++j)
            {
                pairs.push_back(a[i] ^ a[j]);
            }
        }
        n += static_cast<int>(a.size());
    }
    std::sort(pairs.begin(), pairs.end());
    const Walks walks(n, edges);
    assert(walks.pair_count() == pairs.size());
    assert(walks.component_count() == static_cast<int>(parts.size()));
    auto compare = [&](Word bound)
    {
        const auto range = std::equal_range(pairs.begin(), pairs.end(), bound);
        const auto below = static_cast<Word>(range.first - pairs.begin());
        const auto through = static_cast<Word>(range.second - pairs.begin());
        assert(walks.count_pairs_at_most(bound) == through);
        assert(walks.count_pairs_below(bound) == below);
        assert(walks.count_pairs_equal(bound) == through - below);
        assert(walks.count_pairs_in(bound, kMax) == pairs.size() - below);
    };
    for (Word bound : {Word{0}, Word{1}, Word{7}, kHigh - 1, kHigh, kHigh + 7, kMax - 1, kMax})
    {
        compare(bound);
    }
    for (std::size_t i = 0; i < pairs.size(); i += pairs.size() / 31 + 1)
    {
        compare(pairs[i]);
    }
    assert(walks.count_pairs_in(5, 4) == 0);
    assert(walks.count_pairs_in(0, kMax) == pairs.size());
}

void check_splits()
{
    std::mt19937_64 rng(451);
    std::vector<Word> labels;
    for (int n : {31, 32, 33, 65, 129, 255})
    {
        while (static_cast<int>(labels.size()) < n)
        {
            labels.push_back(rng());
        }
        check_labels({labels});
        check_labels({{0}, labels, {5, 5, 5}, labels});
    }
    // After splitting on the high bit the two children skip different bit positions.
    std::vector<Word> sparse(257);
    for (int i = 0; i < 128; ++i)
    {
        sparse[i] = Word(i / 2);
    }
    for (int i = 128; i < 257; ++i)
    {
        sparse[i] = kHigh | (Word(i % 32) << 45);
    }
    check_labels({sparse});
    std::fill(sparse.begin() + 128, sparse.end(), kHigh);
    check_labels({sparse});
    std::fill(sparse.begin(), sparse.begin() + 128, 0);
    check_labels({sparse});
    std::fill(sparse.begin() + 128, sparse.end(), kHigh + 5);
    check_labels({sparse, {0, kMax}});
    sparse.back() ^= 1;
    check_labels({sparse, {0, kMax}});
    for (auto &x : sparse)
    {
        x ^= kHigh;
    }
    check_labels({sparse, {0, kMax}});
    std::fill(sparse.begin(), sparse.end(), 0);
    sparse.back() = 1;
    check_labels({sparse});
    sparse[sparse.size() - 2] = kHigh;
    check_labels({sparse});
}

// Compare every rank in one affine space against explicit subset enumeration.
void check_space(const Walks &walks, int u, int v, Word base, const std::vector<Word> &rows)
{
    std::vector<Word> values{base};
    for (auto x : rows)
    {
        auto n = values.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            values.push_back(values[i] ^ x);
        }
    }
    std::sort(values.begin(), values.end());
    assert(walks.xor_rank(u) == rows.size());
    assert(walks.min_xor(u, v) == values.front());
    assert(walks.max_xor(u, v) == values.back());
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        assert(walks.kth_xor(u, v, i) == values[i]);
        assert(walks.attainable(u, v, values[i]));
    }
    assert(!walks.kth_xor(u, v, values.size()));
    assert(!walks.attainable(u, v, base ^ 8));
}

// Large enough for multiple blocks. The last independent row changes the reduction.
void check_late_rows(bool multiple, int tail, bool late)
{
    constexpr int n = 2305;
    std::vector<Edge> edges;
    std::vector<Word> rows;
    for (int i = 1; i < n; ++i)
    {
        edges.push_back({0, i, kMax * Word(i)});
    }
    for (int i = 0; i < 10; ++i)
    {
        rows.push_back((kHigh >> i) ^ (tail == 2 ? (i % 2 + 1) : tail));
    }
    if (multiple)
    {
        edges.push_back({n, n + 1, 15});
    }
    for (int i = 0; i < 4101; ++i)
    {
        edges.push_back({0, 0, rows[i % 10]});
        if (multiple && i < 512)
        {
            edges.push_back({n, n + 1, 15 ^ rows[i % 10]});
        }
    }
    if (late)
    {
        rows.push_back(3);
        edges.push_back({1, 1, rows.back()});
    }
    const Walks walks(n + (multiple ? 2 : 0), edges);
    check_space(walks, 0, 1, kMax, rows);
    check_space(walks, 1, 19, kMax ^ (kMax * 19), rows);
    if (multiple)
    {
        if (late)
        {
            rows.pop_back();
        }
        check_space(walks, n, n + 1, 15, rows);
        assert(!walks.kth_xor(0, n, 0));
    }
}

void check_all_bits()
{
    std::vector<Edge> edges{{1, 2, kMax}};
    for (int i = 0; i < 64; ++i)
    {
        edges.push_back({1, 1, Word{1} << i});
    }
    edges.push_back({2, 2, 1});
    Walks all(4, edges);
    assert(all.xor_rank(0) == 0 && all.xor_rank(2) == 64);
    assert(all.kth_xor(1, 2, 0) == 0);
    assert(all.kth_xor(1, 2, kHigh) == kHigh);
    assert(all.kth_xor(1, 2, kMax) == kMax);
    assert(all.min_xor(1, 2) == 0 && all.max_xor(1, 2) == kMax);
    assert(all.attainable(2, 2, kHigh) && all.count_pairs_equal(0) == 1);
    edges.push_back({0, 0, kHigh});
    const Walks separate(4, edges);
    assert(separate.xor_rank(0) == 1 && separate.xor_rank(1) == 64);
    assert(separate.max_xor(0, 0) == kHigh && !separate.connected(0, 1));
    Walks copy = separate;
    Walks moved = std::move(copy);
    assert(moved.kth_xor(1, 2, kMax) == kMax);
    assert(separate.max_xor(0, 0) == kHigh);
#ifndef SKIP_RUNTIME_CHECKS
    edges.push_back({0, 4, 0});
    try
    {
        (void)Walks(4, edges);
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
#endif
}
} // namespace

int main()
{
    check_splits();
    check_all_bits();
    for (bool multiple : {false, true})
    {
        for (int tail : {0, 1, 2})
        {
            check_late_rows(multiple, tail, false);
            check_late_rows(multiple, tail, true);
        }
    }
    check(0, {});
    check(4, {});
    check(5, {{1, 0, 5}, {2, 1, 7}, {1, 2, 3}, {3, 3, 14}});
    check(5, {{0, 1, 1}, {2, 3, 4}, {1, 1, 1}, {4, 4, 8}});
    std::mt19937 rng(20261128);
    for (int trial = 0; trial < 1000; ++trial)
    {
        const int n = 1 + rng() % 8;
        const int m = rng() % 18;
        std::vector<Edge> edges;
        for (int i = 0; i < m; ++i)
        {
            edges.push_back({static_cast<int>(rng() % n), static_cast<int>(rng() % n), rng() % 16});
        }
        check(n, edges);
    }

    const std::array<Edge, 4> high{{{0, 1, kHigh}, {1, 2, 5}, {3, 4, kHigh | 9}, {4, 4, kHigh}}};
    const sirkit::UndirectedXorWalks walks(5, high);
    assert(walks.min_xor(0, 2) == (kHigh | 5));
    assert(walks.min_xor(3, 4) == 9 && walks.max_xor(3, 4) == (kHigh | 9));
    assert(walks.attainable(3, 4, kHigh | 9) && !walks.attainable(0, 4, 0));
    assert(walks.count_pairs_at_most(kHigh - 1) == 2);
    assert(walks.count_pairs_at_most(kHigh) == 3);
    assert(walks.count_pairs_at_most(std::numeric_limits<std::uint64_t>::max()) == 4);

    sirkit::XorBasis basis;
    assert(basis.insert(kHigh));
    assert(basis.kth(1) == kHigh);
    basis.merge(basis);
    assert(basis.kth(1) == kHigh);
    const sirkit::PairXorOrder pair_order(std::vector<std::uint64_t>{1, 2, 5});
    assert(pair_order.kth(1) == 4);

#ifndef SKIP_RUNTIME_CHECKS
    bool bad_size = false;
    try
    {
        (void)sirkit::UndirectedXorWalks(-1, {});
    }
    catch (const std::invalid_argument &)
    {
        bad_size = true;
    }
    assert(bad_size);
    int rejected = 0;
    for (const auto &input : std::array{Edge{-1, 0, 0}, Edge{0, 1, 0}})
    {
        try
        {
            (void)sirkit::UndirectedXorWalks(1, std::span(&input, 1));
        }
        catch (const std::out_of_range &)
        {
            ++rejected;
        }
    }
    for (const auto &query : std::array{Edge{-1, 0, 0}, Edge{0, 5, 0}})
    {
        try
        {
            (void)walks.min_xor(query.from, query.to);
        }
        catch (const std::out_of_range &)
        {
            ++rejected;
        }
    }
    assert(rejected == 4);
#endif
}
