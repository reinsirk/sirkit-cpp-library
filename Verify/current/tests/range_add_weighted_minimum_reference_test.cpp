// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Range_Add_Weighted_Minimum.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
template <class E, class F>
void throws(F f)
{
    try
    {
        f();
    }
    catch (const E &)
    {
        return;
    }
    assert(false);
}

// 既定構築と移動ができず、加算する順で結果が変わる重み。
struct Word
{
    std::string value;
    explicit Word(std::string s)
        : value(std::move(s))
    {
    }
    Word(const Word &) = default;
    Word &operator=(const Word &) = default;
    Word(Word &&) = delete;
    Word &operator=(Word &&) = delete;
    friend Word operator+(const Word &a, const Word &b)
    {
        return Word(a.value + b.value);
    }
};
}
int main()
{
    sirkit::RangeAddWeightedMinimum<> empty(std::vector<std::uint64_t>{});
    assert(empty.size() == 0 && !empty.all_minimum() && !empty.minimum(0, 0));
    const std::vector<std::uint64_t> base_weights{2, 3, 7};
    sirkit::RangeAddWeightedMinimum<> zeroes(base_weights);
    assert(zeroes.all_minimum()->value == 0 && zeroes.all_minimum()->weight == 12);
    zeroes.add(0, 2, 4);
    assert(zeroes.all_minimum()->value == 0 && zeroes.all_minimum()->weight == 7);
    const std::vector<int> values{6, -2, -2, 5};
    const std::vector<std::int64_t> weights{2, -3, 3, 7};
    sirkit::RangeAddWeightedMinimum<int, std::int64_t> sample(values, weights);
    assert(sample.all_minimum()->value == -2 && sample.all_minimum()->weight == 0);
    sample.add(1, 3, 10);
    assert(sample.minimum(0, 3)->value == 6);
    assert(sample.all_minimum()->value == 5 && sample.all_minimum()->weight == 7);
#ifndef SKIP_RUNTIME_CHECKS
    throws<std::invalid_argument>([&]
                                  {
                                      sirkit::RangeAddWeightedMinimum<int, std::int64_t> mismatch(values, {});
                                  });
    throws<std::out_of_range>([&]
                              {
                                  sample.add(-1, 1, 5);
                              });
    throws<std::out_of_range>([&]
                              {
                                  (void)sample.minimum(1, 0);
                              });
    throws<std::out_of_range>([&]
                              {
                                  sample.add(3, 5, 0);
                              });
    assert(sample.all_minimum()->value == 5);
#endif
    {
        // 兄弟の組として n 組を使う。配列の上限と int の上限は常に検査する。
        using sirkit::detail::WeightedMinimumCapacity;
        constexpr auto limit = std::numeric_limits<std::size_t>::max();
        assert(WeightedMinimumCapacity<24>(7, 50) == 8);
        assert(WeightedMinimumCapacity<80>(2, 50) == 2);
        assert(WeightedMinimumCapacity<32>(1, 2) == 2);
        assert(WeightedMinimumCapacity<32>(0, 0) == 0 && WeightedMinimumCapacity<32>(3, 3) == 3);
        throws<std::length_error>([]
                                  {
                                      return WeightedMinimumCapacity<32>(3, 2);
                                  });
        throws<std::length_error>([&]
                                  {
                                      return WeightedMinimumCapacity<32>(limit, limit);
                                  });
    }
    {
        // 左半分と右半分の重みの和が符号付き整数の上限・下限を超えても、全体では打ち消し合う。
        using W = std::int64_t;
        const auto high = std::numeric_limits<W>::max();
        const std::vector<W> weights{0, 0, high, high, -high, -high, 0, 0};
        sirkit::RangeAddWeightedMinimum<int, W> data(weights);
        assert(data.minimum(1, 7)->weight == 0 && data.all_minimum()->weight == 0);
        data.add(2, 6, -1);
        assert(data.minimum(0, 7)->weight == 0 && data.all_minimum()->weight == 0);
    }
    {
        // 右側の葉だけが 1 段浅い完全二分木。境界をまたぐ照会は添字順に連結できる。
        using Tree = sirkit::RangeAddWeightedMinimum<int, Word>;
        const std::array<Word, 19> words{Word("a"), Word("b"), Word("c"), Word("d"), Word("e"),
                                         Word("f"), Word("g"), Word("h"), Word("i"), Word("j"),
                                         Word("k"), Word("l"), Word("m"), Word("n"), Word("o"),
                                         Word("p"), Word("q"), Word("r"), Word("s")};
        Tree data(words);
        std::vector<int> values(words.size());
        const auto check = [&](const int l, const int r, const int delta)
        {
            data.add(l, r, delta);
            for (int i = l; i < r; ++i)
            {
                values[i] += delta;
            }
            for (int i = 0; i < data.size(); ++i)
            {
                for (int j = i + 1; j <= data.size(); ++j)
                {
                    const auto best = *std::min_element(values.begin() + i, values.begin() + j);
                    std::string text;
                    for (int k = i; k < j; ++k)
                    {
                        if (values[k] == best)
                        {
                            text += words[k].value;
                        }
                    }
                    const auto answer = data.minimum(i, j);
                    assert(answer->value == best && answer->weight.value == text);
                }
            }
        };
        check(0, 19, 0);
        check(0, 4, 1);
        check(4, 19, -1);
        check(3, 11, 2);
        check(7, 18, -4);
        check(0, 19, 5);
        check(0, 0, 8);
        check(5, 6, -5);
        check(6, 7, 6);
        auto copied = data;
        const auto before = data.all_minimum();
        copied.add(0, 19, 4);
        assert(data.all_minimum()->value == before->value);
        auto other = std::move(copied);
        assert(!copied.size() && !copied.minimum(0, 0));
        copied = other;
        assert(copied.size() == data.size());
        copied = std::move(other);
        assert(!other.all_minimum() && copied.all_minimum()->value == before->value + 4);
        assert(copied.all_minimum()->weight.value == before->weight.value);
    }
    {
        // 親子の差が符号なし型の最大値になる場合と、符号をまたいで最小値が移る場合。
        using T = std::int64_t;
        constexpr auto low = std::numeric_limits<T>::min(), high = std::numeric_limits<T>::max();
        const std::vector<T> a{low, high, high, high, high};
        const std::vector<T> w{1, 2, 3, 4, 5};
        sirkit::RangeAddWeightedMinimum data(a, w);
        assert(data.minimum(1, 5)->value == high && data.minimum(1, 5)->weight == 14);
        data.add(0, 1, high);
        data.add(0, 1, high);
        assert(data.all_minimum()->value == high - 1);
        data.add(0, 1, 1);
        assert(data.all_minimum()->weight == 15);
        data.add(1, 5, low);
        assert(data.all_minimum()->value == -1 && data.all_minimum()->weight == 14);
        data.add(0, 1, low);
        data.add(0, 5, -high);
        assert(data.all_minimum()->value == low && data.all_minimum()->weight == 15);
        data.add(2, 4, high);
        assert(data.minimum(1, 4)->value == low && data.minimum(1, 4)->weight == 2);
        // 最小値が異なるとき、選ばれない重みまで加算すると範囲外になる。
        const std::vector<T> heavy{high, high, high};
        const std::vector<T> distinct{0, 1, 2};
        sirkit::RangeAddWeightedMinimum huge(distinct, heavy);
        huge.add(1, 2, -2);
        assert(huge.minimum(0, 2)->weight == high);
        huge.add(0, 2, high);
        assert(huge.all_minimum()->value == 2);
    }
    {
        const std::vector<std::int8_t> a(11, -128);
        const std::vector<std::uint16_t> w(11, 2);
        sirkit::RangeAddWeightedMinimum data(a, w);
        data.add(0, 11, 127);
        data.add(0, 11, 127);
        data.add(1, 11, 1);
        assert(data.minimum(1, 10)->value == 127 && data.minimum(1, 10)->weight == 18);
        data.add(2, 9, -128);
        assert(data.all_minimum()->value == -1 && data.all_minimum()->weight == 14);
        data.add(2, 9, -127);
        assert(data.minimum(9, 11)->value == 127);
        assert(data.minimum(0, 5)->value == -128 && data.minimum(0, 5)->weight == 6);
    }
    {
        // 全体への加算を子に伝える前に、古いキーのままなら上限・下限を超える更新を重ねる。
        const std::vector<std::int8_t> values(65, 127);
        const std::vector<int> weights(65, 1);
        sirkit::RangeAddWeightedMinimum data(values, weights);
        data.add(0, 65, -127);
        data.add(3, 5, 100);
        assert(data.all_minimum()->value == 0 && data.all_minimum()->weight == 63);
        assert(data.minimum(3, 5)->value == 100 && data.minimum(3, 5)->weight == 2);
        data.add(0, 65, -100);
        data.add(3, 5, -128);
        assert(data.minimum(4, 6)->value == -128 && data.minimum(4, 6)->weight == 1);
        assert(data.all_minimum()->weight == 2);
        // 各点を照会した後、更新範囲の内外を含む区間を調べる。
        for (int i = 0; i < 65; ++i)
        {
            assert(data.minimum(i, i + 1)->value == (3 <= i && i < 5 ? -128 : -100));
        }
        data.add(31, 35, 7);
        auto copy = data;
        assert(copy.minimum(32, 34)->value == -93 && copy.minimum(30, 34)->weight == 1);
        assert(data.minimum(32, 36)->value == -100 && data.minimum(31, 34)->weight == 3);
    }
    {
        // 全体への加算と一点加算を組み合わせ、全体への加算を打ち消した後も照合する。
        const std::vector<std::int8_t> values{1, 2, 1, 2, 1, 2, 1, 2, 1};
        const std::vector<int> weights{1, 2, 4, 8, 16, 32, 64, 128, 256};
        sirkit::RangeAddWeightedMinimum data(values, weights);
        data.add(0, 9, -128);
        assert(data.minimum(1, 8)->value == -127 && data.minimum(1, 8)->weight == 84);
        data.add(4, 5, -1);
        assert(data.minimum(1, 8)->value == -128 && data.minimum(1, 8)->weight == 16);
        assert(data.minimum(5, 9)->value == -127 && data.minimum(5, 9)->weight == 320);
        data.add(0, 9, 127);
        assert(data.minimum(3, 6)->value == -1);
        data.add(0, 9, 1);
        assert(data.minimum(3, 6)->value == 0);
        data.add(4, 5, 1);
        assert(data.all_minimum()->value == 1 && data.all_minimum()->weight == 341);
    }
    {
        // 異なる深さの親に未反映の加算が残る状態で、1 節点に収まる区間と複数節点をまたぐ区間を照会。
        std::vector<int> weights(16);
        for (int i = 0; i < 16; ++i)
        {
            weights[i] = i + 1;
        }
        sirkit::RangeAddWeightedMinimum data(weights);
        for (int i = 0; i < 16; i += 4)
        {
            data.add(i, i + 4, i / 4 + 1);
        }
        data.add(0, 8, 2);
        data.add(0, 16, -3);
        for (int i = 0; i < 16; ++i)
        {
            const auto value = data.minimum(i, i + 1);
            assert(value->value == (i / 4) % 2 && value->weight == i + 1);
        }
        assert(data.minimum(4, 8)->value == 1 && data.minimum(4, 8)->weight == 26);
        assert(data.minimum(4, 10)->value == 0 && data.minimum(4, 10)->weight == 19);
        assert(data.all_minimum()->weight == 52);
    }
    {
        const std::array<bool, 4> w{false, true, false, false};
        sirkit::RangeAddWeightedMinimum<int, bool> data(w);
        assert(data.all_minimum()->weight);
        data.add(1, 2, 1);
        assert(!data.minimum(1, 4)->weight);
    }

    std::mt19937 random(521119);
    for (int trial = 0; trial < 440; ++trial)
    {
        const int n = 1 + static_cast<int>(random() % 55);
        std::vector<int> values(n);
        std::vector<std::int64_t> weights(n);
        for (int i = 0; i < n; ++i)
        {
            values[i] = static_cast<int>(random() % 31) - 15;
            weights[i] = static_cast<int>(random() % 19) - 9;
        }
        sirkit::RangeAddWeightedMinimum<int, std::int64_t> data(values, weights);
        assert(data.size() == n);
        const auto check = [&](int begin, int end, auto result)
        {
            if (begin == end)
            {
                assert(!result);
                return;
            }
            const auto best = *std::min_element(values.begin() + begin, values.begin() + end);
            std::int64_t sum = 0;
            for (int i = begin; i < end; ++i)
            {
                if (values[i] == best)
                {
                    sum += weights[i];
                }
            }
            assert(result->value == best && result->weight == sum);
        };
        const auto index = [&]
        {
            return static_cast<int>(random() % (n + 1));
        };
        for (int step = 0; step < 100; ++step)
        {
            const auto [l, r] = std::minmax({index(), index()});
            const int delta = static_cast<int>(random() % 21) - 10;
            data.add(l, r, delta);
            for (int i = l; i < r; ++i)
            {
                values[i] += delta;
            }
            const auto [begin, end] = std::minmax({index(), index()});
            check(begin, end, data.minimum(begin, end));
            check(0, n, data.all_minimum());
        }
    }
}
