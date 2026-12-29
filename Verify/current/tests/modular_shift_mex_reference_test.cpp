// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Modular_Shift_Mex.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
std::uint64_t Simulate(std::uint32_t count, std::uint32_t modulus, std::int64_t step,
                       std::int64_t start, const std::vector<bool> &occupied)
{
    auto phase = start % modulus;
    const auto slope = step % modulus;
    std::uint64_t answer = 0;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        for (std::uint32_t distance = 0; distance < modulus; ++distance)
        {
            auto value = (distance - phase) % modulus;
            if (value < 0)
            {
                value += modulus;
            }
            if (!occupied[static_cast<std::size_t>(value)])
            {
                break;
            }
            ++answer;
        }
        phase = (phase + slope) % modulus;
    }
    return answer;
}

// 法と同じ回数ずらすと元の位置に戻る。1周期分の各時刻のmexを直接計算する。
void CheckToggles(std::uint32_t count, std::uint32_t modulus, std::int64_t step,
                  std::int64_t start, const std::vector<std::uint32_t> &changes)
{
    sirkit::ModularShiftMex values(count, modulus, step, start);
    std::vector<bool> occupied(modulus);
    std::vector<std::uint32_t> origin(modulus);
    std::vector<std::uint32_t> lengths(modulus);
    auto phase = start % modulus;
    for (auto &x : origin)
    {
        x = static_cast<std::uint32_t>((modulus - phase) % modulus);
        phase = (phase + step % modulus) % modulus;
    }
    for (const auto x : changes)
    {
        assert(values.contains(x) == occupied[x]);
        assert(occupied[x] ? values.erase(x) : values.insert(x));
        occupied[x] = !occupied[x];
        assert(values.contains(x) == occupied[x]);
        assert(values.size() == static_cast<std::uint32_t>(std::ranges::count(occupied, true)));
        assert(values.empty() == (values.size() == 0));

        std::uint32_t length = 0;
        for (auto i = 2 * modulus; i-- > 0;)
        {
            const auto pos = i % modulus;
            length = occupied[pos] ? std::min(length + 1, modulus) : 0;
            lengths[pos] = length;
        }
        std::uint64_t expected = 0;
        for (std::uint32_t k = 0; k < modulus; ++k)
        {
            const auto multiplicity = count / modulus + (k < count % modulus);
            expected += std::uint64_t{multiplicity} * lengths[origin[k]];
        }
        assert(values.sum() == expected);
        for (const auto k : {std::uint32_t{0}, x, count, std::numeric_limits<std::uint32_t>::max()})
        {
            assert(values.mex_at(k) == lengths[origin[k % modulus]]);
        }
    }
}

void CheckBlocks()
{
    std::vector<std::uint32_t> changes;
    for (std::uint32_t i = 1; i < 600; i += 3)
    {
        changes.push_back(i);
    }
    for (std::uint32_t i = 1; i < 600; i += 3)
    {
        changes.insert(changes.end(), {i - 1, i - 1, i + 1, i + 1});
    }
    for (std::uint32_t i = 1; i < 600; i += 3)
    {
        changes.insert(changes.end(), {i - 1, i + 1});
    }
    for (std::uint32_t i = 0; i < 600; ++i)
    {
        changes.push_back(i * 137 % 600);
    }
    CheckToggles(1000000007, 600, 239, -313, changes);

    changes.clear();
    for (std::uint32_t i = 96; i != 0; --i)
    {
        changes.push_back(3 * i - 1);
    }
    for (std::uint32_t i = 1; i <= 96; ++i)
    {
        changes.push_back(3 * i - 1);
    }
    CheckToggles(183, 288, 7, -13, changes);

    // 右ブロックの先頭区間を取り除き、空いた境界まで左から占有区間を伸ばす。
    changes.clear();
    for (std::uint32_t i = 0; i < 82; ++i)
    {
        changes.push_back(3 * i);
    }
    changes.insert(changes.end(), {141, 140, 141, 142, 143, 139});
    CheckToggles(257, 257, 1, 0, changes);

    // 満杯のブロックの中央、その両隣、両端で占有区間を分割する。
    changes.clear();
    for (std::uint32_t i = 0; i < 48; ++i)
    {
        changes.insert(changes.end(), {4 * i, 4 * i + 1, 4 * i + 2});
    }
    for (std::uint32_t i : {0u, 22u, 23u, 24u, 47u})
    {
        changes.push_back(4 * i + 1);
        CheckToggles(19, 192, -77, 8, changes);
        changes.pop_back();
    }
}

// 公差 -1 でちょうど1周期を調べる。各点が孤立していれば mex の総和は点の個数に等しい。
void CheckDirectory()
{
    using U = std::uint32_t;
    constexpr U kMax = std::numeric_limits<U>::max();
    constexpr U n = 32768;
    sirkit::ModularShiftMex wrapped(23, 23, -1);
    for (const U x : {0u, 1u, 2u, 21u, 22u})
    {
        assert(wrapped.insert(x));
    }
    assert(wrapped.mex_at(12) == 0 && wrapped.mex_at(21) == 5);
    for (const U groups : {0u, 1u, 2u, 3u, 128u, 1024u, 4096u, 32768u})
    {
        const U modulus = groups == 0 ? 3 * n + 1 : kMax;
        sirkit::ModularShiftMex values(modulus, modulus, -1);
        std::vector<U> points;
        for (U i = 0; i < n; ++i)
        {
            // 索引が法全体を覆う場合、中央の一部を覆う場合、キーが少数の区画に集中する場合を作る。
            U x = 1 + 3 * i;
            if (groups == 1)
            {
                x += kMax / 2;
            }
            if (groups > 1 && groups != 3)
            {
                x = 1 + (kMax / groups) * (i % groups) + 3 * (i / groups);
            }
            points.push_back(x);
            assert(values.insert(x));
            assert(values.sum() == i + 1);
        }
        if (groups == 1)
        {
            // 索引の外側でもブロックを分け、後で再びまとめる。
            for (U i = 0; i < n / 4; ++i)
            {
                assert(values.insert(1 + 3 * i));
            }
            for (U i = 0; i < n / 4; ++i)
            {
                assert(values.contains(1 + 3 * i));
                assert(values.erase(1 + 3 * i));
            }
        }
        auto copy = values;
        values.clear();
        assert(values.empty());
        values = std::move(copy);
        assert(copy.empty() && values.sum() == points.size());
        for (const U x : points)
        {
            assert(values.contains(x) && !values.contains(x - 1));
            assert(values.mex_at(x) == 1 && values.mex_at(x - 1) == 0);
        }
        std::ranges::sort(points);
        for (std::size_t i = 1; i < points.size(); i += 2)
        {
            const U x = points[i - 1];
            if (points[i] == x + 3)
            {
                // 長さ1の2区間を長さ4の1区間に結合してから戻す。
                assert(values.insert(x + 1) && values.insert(x + 2));
                assert(values.sum() == points.size() + 8 && values.mex_at(x) == 4);
                assert(values.erase(x + 1) && values.erase(x + 2));
                assert(values.sum() == points.size());
            }
        }
        std::mt19937 random(412459);
        std::shuffle(points.begin(), points.end(), random);
        for (const U x : points)
        {
            assert(values.erase(x) && !values.contains(x));
            assert(values.sum() == values.size());
        }
        assert(values.empty());
    }
}

// 空集合では誤った位置を調べても 0 が返る。求めたい位置だけを埋めて、時刻と余りの境界を合わせる。
void CheckClock()
{
    using U = std::uint32_t;
    using I = std::int64_t;
    constexpr U kMax = std::numeric_limits<U>::max();
    constexpr I kLow = std::numeric_limits<I>::min();
    constexpr I kHigh = std::numeric_limits<I>::max();
    const auto residue = [](I x, U m)
    {
        return (x % m + m) % m;
    };
    for (const U m : {1u, 2u, 3u, 257u, 65535u, 65536u, 1u << 31, kMax - 4, kMax - 1, kMax})
    {
        for (const I step : {kLow, I{-1}, I{0}, I{1}, I{3}, kHigh})
        {
            for (const I phase : {kLow, I{0}, I{1}, kHigh})
            {
                sirkit::ModularShiftMex values(0, m, step, phase);
                for (const U k : {0u, 1u, (1u << 31) - 1, 1u << 31, kMax - 1, kMax})
                {
                    const auto shifted = std::uint64_t{k} * static_cast<U>(residue(step, m)) +
                                         static_cast<U>(residue(phase, m));
                    const U x = (m - static_cast<U>(shifted % m)) % m;
                    assert(values.mex_at(k) == 0);
                    assert(values.insert(x));
                    assert(values.mex_at(k) == 1 && values.sum() == 0);
                    assert(values.erase(x));
                }
            }
        }
    }
}

// 離れた最後のブロックを分割・結合し、索引を作る境界を繰り返しまたぐ。
void CheckDirectoryThreshold()
{
    using U = std::uint32_t;
    constexpr U m = std::numeric_limits<U>::max();
    constexpr U prefix = 47 * 511;
    constexpr U far = m - 200;
    sirkit::ModularShiftMex values(m, m, -1);
    for (U i = 0; i < prefix; ++i)
    {
        assert(values.insert(4 * i));
    }
    for (U i = 0; i < 35; ++i)
    {
        assert(values.insert(far + 4 * i));
    }
    for (U repeat = 0; repeat < 8; ++repeat)
    {
        for (U i = 35; i < 49; ++i)
        {
            assert(values.insert(far + 4 * i));
        }
        assert(values.sum() == prefix + 49);
        for (U i = 49; i > 35; --i)
        {
            assert(values.erase(far + 4 * (i - 1)));
        }
        assert(values.sum() == prefix + 35);
        assert(values.contains(0) && values.contains(far));
        assert(values.mex_at(far + 4 * 34) == 1 && values.mex_at(far + 4 * 35) == 0);
    }
}

// 索引を作ってから1か所にキーを集中させ、再び散らばった分布に戻す。
void CheckDirectoryConcentration()
{
    using U = std::uint32_t;
    constexpr U m = std::numeric_limits<U>::max();
    constexpr U n = 25000;
    constexpr U center = U{1} << 31;
    sirkit::ModularShiftMex values(m, m, -1);
    for (U i = 0; i < n; ++i)
    {
        assert(values.insert(4 * (m / 100000) * i));
    }
    for (U i = 0; i < n; ++i)
    {
        assert(values.insert(center + 4 * i));
    }
    auto copy = values;
    for (U i = 0; i < n; ++i)
    {
        const U x = center + 4 * i;
        assert(values.contains(x) && values.mex_at(x) == 1);
        assert(values.erase(x) && !values.contains(x));
        assert(copy.contains(x) && copy.mex_at(x + 1) == 0);
        assert(values.sum() == 2 * n - i - 1 && copy.sum() == 2 * n);
    }
}

// 公差と法が互いに素なら、1周期の各点にちょうど1回到達する。
// 総和の対象になる最後の時刻と対象外になる最初の時刻を32ビットの上端近くでも比較する。
void CheckVisitBoundary()
{
    using U = std::uint32_t;
    using W = std::uint64_t;
    constexpr U m = std::numeric_limits<U>::max();
    for (const U a : {1u, 2u, 1u << 16, 1u << 31, m - 1})
    {
        for (const U b : {0u, 1u, 1u << 31, m - 1})
        {
            for (const U count : {1u, 2u, 1u << 31, m - 2, m - 1})
            {
                sirkit::ModularShiftMex values(count, m, a, b);
                for (const U k : {0u, count - 1, count, m - 1})
                {
                    const U x = (m - static_cast<U>((W{k} * a + b) % m)) % m;
                    assert(values.insert(x));
                    assert(values.mex_at(k) == 1 && values.sum() == (k < count));
                    assert(values.erase(x));
                }
            }
        }
    }
}
} // namespace

int main()
{
    using sirkit::ModularShiftMex;
    ModularShiftMex sample(2, 3, 1);
    assert(sample.sum() == 0 && sample.size() == 0);
    assert(sample.insert(2));
    assert(sample.insert(0));
    assert(sample.sum() == 3 && sample.size() == 2);
    assert(!sample.insert(2));
    assert(sample.erase(0));
    assert(sample.insert(1));
    assert(sample.sum() == 1);
    assert(sample.insert(0));
    assert(sample.sum() == 6);
    assert(sample.erase(1));
    assert(sample.sum() == 3);
    assert(!sample.erase(1));

    ModularShiftMex copied(sample);
    assert(copied.erase(2));
    assert(copied.sum() == 1 && sample.sum() == 3);
    ModularShiftMex moved(std::move(copied));
    assert(moved.size() == 1 && moved.sum() == 1);
    assert(copied.size() == 0 && copied.insert(1));
    moved = sample;
    assert(moved.size() == 2 && moved.sum() == 3);
    auto *same = std::addressof(moved);
    moved = *same;
    moved = std::move(*same);
    assert(moved.size() == 2 && moved.sum() == 3);
    copied = std::move(moved);
    assert(copied.size() == 2 && copied.sum() == 3 && moved.size() == 0);
    assert(moved.insert(2));
    const auto previous_total = moved.sum();
    moved.clear();
    assert(moved.size() == 0 && moved.sum() == 0);
    assert(moved.insert(2) && moved.sum() == previous_total);

    constexpr auto kMax = std::numeric_limits<std::uint32_t>::max();
    constexpr auto kHigh = std::numeric_limits<std::int64_t>::max();
    constexpr auto kLow = std::numeric_limits<std::int64_t>::min();
    ModularShiftMex large(kMax, kMax, -1, kLow);
    assert(large.insert(kMax - 1) && large.sum() == 1);
    assert(large.insert(0) && large.sum() == 3);
    assert(large.insert(1) && large.sum() == 6);
    assert(large.erase(0) && large.sum() == 2);
    assert(large.erase(kMax - 1) && large.sum() == 1);
    assert(large.erase(1) && large.sum() == 0);
    ModularShiftMex singleton(kMax, 1, kHigh, kLow);
    assert(singleton.insert(0) && singleton.sum() == kMax);
    assert(!singleton.insert(0));
    assert(singleton.erase(0) && singleton.sum() == 0);
    assert(!singleton.erase(0));

    std::mt19937 random(846310);
    for (int trial = 0; trial < 400; ++trial)
    {
        const auto modulus = static_cast<std::uint32_t>(random() % (trial % 2 == 0 ? 8 : 63) + 1);
        const auto count = static_cast<std::uint32_t>(random() % 80);
        const auto step = trial % 5 == 0 ? kLow : static_cast<std::int64_t>(random() % 1001) - 500;
        const auto start = trial % 7 == 0 ? kHigh : static_cast<std::int64_t>(random() % 10001) - 5000;
        ModularShiftMex values(count, modulus, step, start);
        std::vector<bool> occupied(modulus);
        for (int update = 0; update < 120; ++update)
        {
            const auto value = static_cast<std::uint32_t>(random() % modulus);
            const bool adding = random() % 2 == 0;
            const bool changed = static_cast<bool>(occupied[value]) != adding;
            assert((adding ? values.insert(value) : values.erase(value)) == changed);
            occupied[value] = adding;
            assert(values.size() == static_cast<std::uint32_t>(std::ranges::count(occupied, true)));
            assert(values.sum() == Simulate(count, modulus, step, start, occupied));
        }
    }

    CheckBlocks();
    CheckVisitBoundary();
    CheckDirectoryThreshold();
    CheckDirectoryConcentration();
    CheckClock();
    CheckDirectory();
    std::vector<std::uint32_t> changes;
    for (std::uint32_t i = 0; i < 257; ++i)
    {
        changes.push_back(i);
    }
    for (std::uint32_t i : {0u, 1u, 15u, 16u, 17u, 127u, 128u, 129u, 240u, 241u, 242u, 255u, 256u})
    {
        changes.insert(changes.end(), {i, i});
    }
    CheckToggles(kMax, 257, kHigh, kLow, changes);
    CheckToggles(kMax - 2, 257, -97, kHigh, changes);
    CheckToggles(0, 257, -37, kLow, changes);
    CheckToggles(1, 257, 99, -131, changes);
    changes.push_back(128);
    for (std::uint32_t i = 0; i < 257; ++i)
    {
        changes.insert(changes.end(), {i, i});
    }
    CheckToggles(kMax - 99, 257, 103, -1, changes);
    changes.clear();
    for (std::uint32_t i = 0; i < 511; ++i)
    {
        changes.push_back(i);
    }
    changes.push_back(255);
    for (std::uint32_t i = 0; i < 511; ++i)
    {
        changes.insert(changes.end(), {i, i});
    }
    CheckToggles(kMax, 511, 49, kHigh, changes);
    CheckToggles(73, 511, 49, kLow, changes);

    // 0以外を1回ずつ訪れる。法の境界をまたぐと末尾からの長さも加わる。
    ModularShiftMex wide(kMax - 1, kMax, -1, -1);
    for (std::uint32_t i = 0; i <= 96; ++i)
    {
        assert(wide.insert(i));
        assert(wide.sum() == i * (i + 1) / 2);
    }
    assert(wide.mex_at(0) == 96 && wide.mex_at(kMax - 1) == 97 && wide.mex_at(kMax) == 96);
    assert(wide.erase(47) && wide.sum() == 46 * 47 / 2 + 49 * 50 / 2);
    assert(wide.insert(47) && wide.insert(kMax - 1));
    assert(wide.mex_at(kMax - 2) == 98 && wide.sum() == 96 * 97 / 2 + 98);
    for (std::uint32_t i = 128; i < 1024; i += 3)
    {
        assert(wide.insert(i));
    }
    auto snapshot = wide;
    const auto expected = snapshot.sum();
    auto transfer = std::move(snapshot);
    assert(transfer.erase(128) && transfer.sum() == expected - 1);
    assert(wide.contains(128) && wide.sum() == expected);
    assert(snapshot.empty() && snapshot.insert(0) && snapshot.sum() == 0);
    transfer.clear();
    assert(transfer.empty() && transfer.insert(1) && transfer.sum() == 1);
    snapshot = std::move(wide);
    assert(wide.empty() && wide.insert(2) && wide.sum() == 1);
    assert(snapshot.sum() == expected && snapshot.contains(128));

    bool invalid_modulus = false;
    try
    {
        const ModularShiftMex invalid(1, 0, 0);
    }
    catch (const std::invalid_argument &)
    {
        invalid_modulus = true;
    }
    assert(invalid_modulus);

    const auto expected_size = snapshot.size();
    for (int operation = 0; operation < 3; ++operation)
    {
        bool invalid_residue = false;
        try
        {
            if (operation == 0)
            {
                snapshot.insert(kMax);
            }
            else if (operation == 1)
            {
                snapshot.erase(kMax);
            }
            else
            {
                static_cast<void>(snapshot.contains(kMax));
            }
        }
        catch (const std::out_of_range &)
        {
            invalid_residue = true;
        }
        assert(invalid_residue && snapshot.sum() == expected);
        assert(snapshot.size() == expected_size && snapshot.contains(128) && snapshot.mex_at(0) == 96);
    }
    assert(snapshot.erase(47) && snapshot.sum() < expected);
}
