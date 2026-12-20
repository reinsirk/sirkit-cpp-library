// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Range_Parallel_Union_Find.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

int main()
{
    using sirkit::RangeParallelUnionFind;

    // 偶数と奇数の成分が異なる間は、偶数幅の移動だけを省ける。
    RangeParallelUnionFind alternating(2048);
    assert(alternating.merge_range(0, 2, 2046) == 2046);
    assert(alternating.merge_range(2, 6, 64) == 0);
    assert(alternating.merge_range(2, 5, 64) == 1);

    // 中央の連続成分を再利用し、両端の未結合頂点まで飛ばさない。
    RangeParallelUnionFind points(2048);
    for (int i = 1; i < 2046; ++i)
    {
        points.unite(i, i + 1);
    }
    assert(points.merge_range(50, 100, 64) == 0);
    assert(points.merge_range(50, 100, 64) == 0);
    RangeParallelUnionFind almost(2048);
    assert(almost.merge_range(1, 2, 2045) == 2045);
    assert(almost.merge_range(50, 100, 64) == 0);
    assert(almost.merge_range(100, 50, 64) == 0);
    assert(almost.merge_range(0, 100, 64) == 1);
    assert(almost.merge_range(0, 100, 64) == 0);
    assert(almost.merge_range(100, 1984, 64) == 1);
    assert(almost.component_count() == 1);

    // 隣接した別々の区間を繰り返し、直接走査からブロック処理へ移っても通知を重複させない。
    RangeParallelUnionFind islands(8192);
    int island_callbacks = 0;
    for (int round = 0; round < 12; ++round)
    {
        for (int i = 0; i < 8; ++i)
        {
            const int a = 1024 * i;
            const int merged = islands.merge_range(a, 512 + a, 512, [&](int, int) { ++island_callbacks; });
            assert(merged == (round == 0 ? 512 : 0));
        }
    }
    assert(island_callbacks == 4096 && islands.component_count() == 4096);
    assert(islands.merge_range(0, 1, 8191) == 4095);

    // 途中で通知が失敗した区間を、次回に結合済みとして省かない。
    for (const int length : {64, 512})
    {
        RangeParallelUnionFind retry(1024);
        int calls = 0;
        try
        {
            retry.merge_range(0, 512, length, [&](int, int)
                              {
                                  if (++calls == 17)
                                  {
                                      throw std::runtime_error("callback");
                                  }
                              });
            assert(false);
        }
        catch (const std::runtime_error &)
        {
        }
        assert(calls == 17);
        assert(retry.merge_range(0, 512, length) == length - 17);
        assert(retry.merge_range(0, 512, length - 1) == 0);
    }

    RangeParallelUnionFind empty;
    assert(empty.empty() && empty.size() == 0 && empty.component_count() == 0);
    assert(empty.merge_range(0, 0, 0) == 0);
    RangeParallelUnionFind small(4);
    assert(!small.empty() && small.size() == 4);
    assert(!small.same(0, 1));
    small.unite(0, 1);
    assert(small.same(0, 1) && !small.merge(0, 1));
    assert(small.merge(0, 2) && small.leader(2) == small.root(0));
    assert(small.size(0) == 3);
    assert(small.merge(3, 0));
    assert(small.component_count() == 1);
    assert(small.merge_range(0, 1, 2) == 0);

    RangeParallelUnionFind before(7);
    before.merge_range(1, 3, 3);
    const auto copied = before;
    before.merge(0, 1);
    auto moved = std::move(before);
    assert(before.size() == 0 && before.component_count() == 0);
    assert(moved.same(0, 1) && moved.component_count() < copied.component_count());
    auto &alias = moved;
    moved = std::move(alias);
    assert(moved.issame(0, 3));
    before = std::move(moved);
    assert(moved.empty() && before.same(0, 3));

    RangeParallelUnionFind interrupted(16);
    int notified = 0;
    try
    {
        interrupted.merge_range(0, 8, 7, [&](int keep, int absorbed)
                                {
                                    assert(interrupted.root(keep) == interrupted.root(absorbed));
                                    if (++notified == 6)
                                    {
                                        throw std::runtime_error("callback");
                                    }
                                });
        assert(false);
    }
    catch (const std::runtime_error &)
    {
    }
    assert(notified == 6 && interrupted.component_count() == 10);
    assert(interrupted.merge_range(0, 8, 7) == 1);
    for (int i = 0; i < 7; ++i)
    {
        assert(interrupted.same(i, i + 8) && interrupted.size(i) == 2);
    }

    constexpr int kPeriodVertices = 1536;
    RangeParallelUnionFind periods(kPeriodVertices);
    std::vector<int> direct(kPeriodVertices);
    std::iota(direct.begin(), direct.end(), 0);
    const auto check_periods = [&](int a, int b, int length)
    {
        int changes = 0;
        for (int i = 0; i < length; ++i)
        {
            const auto from = direct[a + i], to = direct[b + i];
            if (from != to)
            {
                std::replace(direct.begin(), direct.end(), from, to);
                ++changes;
            }
        }
        assert(periods.merge_range(a, b, length) == changes);
        std::vector<int> by_actual(kPeriodVertices, -1), by_reference(kPeriodVertices, -1);
        for (int i = 0; i < kPeriodVertices; ++i)
        {
            const auto actual = periods.root(i), reference = direct[i];
            assert(by_actual[actual] < 0 || by_actual[actual] == reference);
            assert(by_reference[reference] < 0 || by_reference[reference] == actual);
            by_actual[actual] = reference;
            by_reference[reference] = actual;
        }
    };
    check_periods(0, 100, 230);
    check_periods(215, 295, 190); // 重なりはあるが周期を合成するには短い。
    check_periods(768, 812, 420);
    check_periods(771, 815, 280); // 既知の周期に完全に含まれる。
    check_periods(788, 838, 448); // 44と50から周期2を得る。
    check_periods(728, 746, 500); // 左端だけ周期の範囲外。
    check_periods(768, 784, 520); // 右端だけ周期の範囲外。
    check_periods(300, 370, 250);
    check_periods(0, 1, kPeriodVertices - 1);

    RangeParallelUnionFind extend(429);
    assert(extend.merge(328, 428));
    assert(extend.merge_range(0, 100, 328) == 328);
    assert(extend.merge_range(1, 101, 328) == 0);

    RangeParallelUnionFind separate(3072);
    for (const int start : {0, 512, 1024, 1536})
    {
        assert(separate.merge_range(start, start + 20, 200) == 200);
    }
    assert(separate.merge_range(2048, 2071, 128) == 128);
    assert(!separate.same(0, 512));

    RangeParallelUnionFind replay(520);
    assert(replay.merge_range(0, 8, 400) == 400);
    int callbacks = 0;
    try
    {
        replay.merge_range(0, 6, 402, [&](int, int)
        {
            if (++callbacks == 2)
            {
                throw std::runtime_error("callback in a certified period");
            }
        });
        assert(false);
    }
    catch (const std::runtime_error &)
    {
    }
    assert(callbacks == 2);
    assert(replay.merge_range(0, 6, 402) == 4);
    for (int i = 0; i + 2 < 408; ++i)
    {
        assert(replay.same(i, i + 2));
    }

    std::mt19937 rng(299311);
    for (int trial = 0; trial < 700; ++trial)
    {
        const int n = trial % 45 + 1;
        RangeParallelUnionFind candidate(n);
        std::vector<int> reference(n);
        std::iota(reference.begin(), reference.end(), 0);
        std::vector<std::int64_t> weights(n);
        for (auto &weight : weights)
        {
            weight = static_cast<std::int64_t>(rng() % 137) - 68;
        }
        auto sums = weights;
        int reported = 0;
        const auto on_merge = [&](int keep, int absorbed)
        {
            assert(keep != absorbed);
            assert(candidate.root(keep) == keep && candidate.root(absorbed) == keep);
            assert(candidate.size(keep) >= 2);
            ++reported;
            sums[keep] += sums[absorbed];
            sums[absorbed] = 0;
        };

        int component_count = n;
        for (int step = 0; step < 65; ++step)
        {
            const int length = static_cast<int>(rng() % (n + 1));
            const int a = static_cast<int>(rng() % (n - length + 1));
            const int b = static_cast<int>(rng() % (n - length + 1));
            int actual_merges = 0;
            for (int offset = 0; offset < length; ++offset)
            {
                const auto keep = reference[a + offset];
                const auto gone = reference[b + offset];
                if (keep != gone)
                {
                    ++actual_merges;
                    std::replace(reference.begin(), reference.end(), gone, keep);
                }
            }

            const int previous_reports = reported;
            assert(candidate.merge_range(a, b, length, on_merge) == actual_merges);
            assert(reported - previous_reports == actual_merges);
            component_count -= actual_merges;
            assert(candidate.component_count() == component_count);
            const int v = static_cast<int>(rng() % n);
            std::int64_t sum = 0;
            int count = 0;
            for (int i = 0; i < n; ++i)
            {
                assert(candidate.issame(v, i) == (reference[v] == reference[i]));
                if (reference[v] == reference[i])
                {
                    sum += weights[i];
                    ++count;
                }
            }
            assert(sums[candidate.root(v)] == sum && candidate.size(v) == count);
        }
    }

    try
    {
        const RangeParallelUnionFind too_big(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }

#ifndef SKIP_RUNTIME_CHECKS
    for (int i : {-1, 4})
    {
        try
        {
            (void)small.root(i);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }

    constexpr std::array bad_ranges{
        std::array{0, 0, -1},
        std::array{0, 0, 5},
        std::array{-1, 0, 1},
        std::array{0, -1, 1},
        std::array{4, 0, 1},
        std::array{0, 4, 1},
    };
    for (const auto &[a, b, length] : bad_ranges)
    {
        try
        {
            small.merge_range(a, b, length);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
