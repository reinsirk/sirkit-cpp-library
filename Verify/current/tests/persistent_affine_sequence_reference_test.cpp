// SPDX-License-Identifier: CC0-1.0
#include "DataStructure/Persistent_Affine_Sequence.cpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Rope = sirkit::PersistentAffineSequence<long long>;

void Expect(bool condition)
{
    if (!condition)
    {
        std::abort();
    }
}

template <class Error, class F>
void ExpectThrow(F operation)
{
    try
    {
        operation();
    }
    catch (const Error &)
    {
        return;
    }
    std::abort();
}

void Check(const Rope &rope, const std::vector<long long> &model)
{
    Expect(rope.size() == model.size() && rope.empty() == model.empty());
    Expect(rope.total() == std::accumulate(model.begin(), model.end(), 0LL));
    Expect(rope.sum(0, rope.size()) == rope.total());
    for (std::size_t i = 0; i < model.size(); ++i)
    {
        Expect(rope.sum(i, i + 1) == model[i]);
    }
}

void RandomHistory()
{
    std::mt19937 random(3103477);
    for (int trial = 0; trial < 90; ++trial)
    {
        const int n = trial % 17;
        std::vector<long long> initial(n);
        for (auto &value : initial)
        {
            value = static_cast<int>(random() % 41) - 20;
        }
        std::vector<Rope> history{Rope(initial)};
        std::vector<std::vector<long long>> models{initial};
        for (int i = 0; i < 200; ++i)
        {
            const std::size_t version = (i % 6 == 0) ? random() % history.size() : history.size() - 1;
            const Rope &base = history[version];
            const auto &model = models[version];
            std::size_t left = random() % (model.size() + 1);
            std::size_t right = random() % (model.size() + 1);
            if (left > right)
            {
                std::swap(left, right);
            }
            auto updated = model;
            Rope next;
            switch (random() % 8)
            {
            case 0:
            {
                const int factor = static_cast<int>(random() % 3) - 1;
                const int shift = static_cast<int>(random() % 31) - 15;
                next = base.affine(left, right, factor, shift);
                for (std::size_t j = left; j < right; ++j)
                {
                    updated[j] = updated[j] * factor + shift;
                }
                break;
            }
            case 1:
                next = base.reverse(left, right);
                std::reverse(updated.begin() + left, updated.begin() + right);
                break;
            case 2:
                next = base.slice(left, right);
                updated = std::vector<long long>(model.begin() + left, model.begin() + right);
                break;
            case 3:
            {
                const auto [a, b] = base.split((left + right) / 2);
                Expect(a.size() == (left + right) / 2);
                next = b.concat(a);
                std::rotate(updated.begin(), updated.begin() + (left + right) / 2, updated.end());
                break;
            }
            case 4:
            {
                const auto other = random() % history.size();
                next = base.replace(left, right, history[other]);
                updated.erase(updated.begin() + left, updated.begin() + right);
                updated.insert(updated.begin() + left, models[other].begin(), models[other].end());
                break;
            }
            case 5:
            {
                const auto other = random() % history.size();
                next = history[other].concat(base);
                updated.insert(updated.begin(), models[other].begin(), models[other].end());
                break;
            }
            case 6:
            {
                const std::size_t other = random() % history.size();
                const std::size_t cap = history[other].size();
                const auto a = std::min(left, cap);
                const auto b = std::min(right, cap);
                next = base.copy_from(a, b, history[other]);
                std::copy(models[other].begin() + a, models[other].begin() + b, updated.begin() + a);
                break;
            }
            case 7:
                next = base;
                Expect(base.sum(left, right) == std::accumulate(model.begin() + left, model.begin() + right, 0LL));
                break;
            }
            Check(next, updated);
            if (next.size() > 65)
            {
                auto excess = next.size() - 41;
                next = next.slice(excess / 3, excess / 3 + 41);
                updated = std::vector<long long>(updated.begin() + excess / 3, updated.begin() + excess / 3 + 41);
                Check(next, updated);
            }
            Check(base, model);
            history.push_back(std::move(next));
            models.push_back(std::move(updated));
        }
    }
}

// 葉を共有していても、切り出した位置や遅延情報が異なる場合は別の数列を表す。
void Boundaries()
{
    std::vector<long long> values(513);
    std::iota(values.begin(), values.end(), 1LL);
    const Rope original(values);
    const auto leaf = original.slice(0, 16);
    const auto first = leaf.slice(0, 4);
    Check(first.copy_from(1, 3, leaf.slice(4, 8)), {1, 6, 7, 4});
    Check(first.copy_from(1, 3, first.reverse(0, 4)), {1, 3, 2, 4});
    Check(first.copy_from(1, 3, first.affine(0, 4, 2, -1)), {1, 3, 5, 4});
    Check(first.affine(0, 4, 2, 1).copy_from(1, 3, first), {3, 2, 3, 9});

    // 同じ長さでも分割位置がずれる場合と、高さが変わる場合。
    auto flipped = original.reverse(0, values.size());
    auto expected = values;
    std::reverse(expected.begin() + 1, expected.end() - 1);
    Check(original.copy_from(1, values.size() - 1, flipped), expected);
    expected = values;
    std::swap(expected.front(), expected.back());
    Check(flipped.copy_from(1, values.size() - 1, original), expected);

    // 根の分割位置が同じでも、その左の子では反転によって64対65が65対64になる。
    const Rope odd(std::vector<long long>(values.begin(), values.begin() + 129));
    const auto pair = odd.concat(odd);
    auto repeated = std::vector<long long>(values.begin(), values.begin() + 129);
    repeated.insert(repeated.end(), values.begin(), values.begin() + 129);
    auto changed = repeated;
    std::reverse(changed.begin(), changed.begin() + 129);
    std::copy(changed.begin() + 1, changed.begin() + 64, repeated.begin() + 1);
    Check(pair.copy_from(1, 64, odd.reverse(0, 129).concat(odd)), repeated);
    // 右側だけで分割位置が合わない場合も、途中の結果を使わずに置換し直す。
    std::copy_n(values.begin(), 129, repeated.begin());
    std::copy(changed.begin() + 1, changed.begin() + 64, repeated.begin() + 130);
    Check(pair.copy_from(130, 193, odd.concat(odd.reverse(0, 129))), repeated);

    std::mt19937 rng(302591);
    for (int n : {63, 64, 65, 127, 128, 129, 513})
    {
        std::vector<long long> a(values.begin(), values.begin() + n);
        const Rope initial(a);
        auto current = initial;
        for (int j = 0; j < 120; ++j)
        {
            std::size_t left = rng() % n, right = rng() % n;
            if (left > right)
            {
                std::swap(left, right);
            }
            ++right;
            switch (j % 5)
            {
            case 0:
                current = current.reverse(left, right);
                std::reverse(a.begin() + left, a.begin() + right);
                break;
            case 1:
                current = current.affine(left, right, -1, 4);
                for (auto i = left; i < right; ++i)
                {
                    a[i] = 4 - a[i];
                }
                break;
            case 2:
            {
                const auto [u, v] = current.split(left);
                current = v.concat(u);
                std::rotate(a.begin(), a.begin() + left, a.end());
                break;
            }
            case 3:
                current = current.copy_from(left, right, initial);
                std::copy(values.begin() + left, values.begin() + right, a.begin() + left);
                break;
            case 4:
            {
                const auto from = n - right;
                const auto old = a;
                current = current.replace(left, right, current.slice(from, n - left));
                std::copy(old.begin() + from, old.begin() + n - left, a.begin() + left);
                break;
            }
            }
            Check(current, a);
            Expect(current.sum(left, right) == std::accumulate(a.begin() + left, a.begin() + right, 0LL));
        }
    }
    Check(original, values);
    auto zero = Rope(std::vector<long long>{0});
    for (int i = 0; i < 100; ++i)
    {
        zero = zero.affine(0, 1, 2, 0);
    }
    Check(zero, {0});
}

void ReplacementHeights()
{
    // 64 要素の葉を 2 枚つなぎ、反転後にそれぞれの端を読む。
    std::vector<long long> a(64), b(64);
    std::iota(a.begin(), a.end(), -51);
    std::iota(b.begin(), b.end(), 13);
    const auto joined = Rope(a).concat(Rope(b));
    auto v = a;
    v.insert(v.end(), b.begin(), b.end());
    Check(joined, v);
    const auto rev = joined.reverse(0, 128).affine(0, 128, -1, 3);
    Check(rev.slice(0, 2).slice(0, 1), {-73});
    Check(rev.slice(0, 2).affine(0, 1, 2, -1), {-147, -72});
    Check(rev.slice(127, 128), {54});

    // 反転・変換が残った列で、片方の子、分割点、両方の子にまたがる範囲を置換する。
    std::vector<long long> original(1025);
    std::iota(original.begin(), original.end(), -508);
    const auto seq = Rope(original).affine(0, original.size(), 2, 7).reverse(0, original.size());
    std::reverse(original.begin(), original.end());
    for (auto &x : original)
    {
        x = 2 * x + 7;
    }
    for (auto [l, rgt] : std::vector<std::pair<std::size_t, std::size_t>>{{0, 6}, {66, 68}, {512, 513}, {513, 513}, {485, 553}, {970, 975}, {1013, 1025}, {0, 1025}})
    {
        for (const auto &ins : std::vector<std::vector<long long>>{{}, {4}, v, original})
        {
            auto expected = original;
            expected.erase(expected.begin() + l, expected.begin() + rgt);
            expected.insert(expected.begin() + l, ins.begin(), ins.end());
            Check(seq.replace(l, rgt, Rope(ins)), expected);
        }
    }
    Check(seq, original);

    // 同じ分割位置の木で、左または右の枝だけを更新する場合と、両方を更新する場合。
    std::vector<long long> v2(2048);
    std::iota(v2.begin(), v2.end(), -512);
    const Rope even(v2);
    const auto source = even.affine(0, v2.size(), -2, 7);
    const auto [prefix, suffix] = even.split(1024);
    Check(suffix.concat(prefix).reverse(0, 1024), [&]
          {
              auto result = v2;
              std::rotate(result.begin(), result.begin() + 1024, result.end());
              std::reverse(result.begin(), result.begin() + 1024);
              return result;
          }());
    for (auto [first, last] : std::array<std::pair<std::size_t, std::size_t>, 6>{{{0, 1024}, {1024, 2048}, {1040, 1100}, {800, 1600}, {1007, 1024}, {0, 1025}}})
    {
        auto target = v2;
        for (auto i = first; i < last; ++i)
        {
            target[i] = -2 * target[i] + 7;
        }
        Check(even.copy_from(first, last, source), target);
    }
    // 反転と分割・結合で AVL 木の高さが左右どちらにも偏るようにする。
    auto history = even;
    for (int it = 0; it < 36; ++it)
    {
        auto cut = (137u * it + 100) % v2.size();
        auto [l, r] = history.split(cut);
        history = r.concat(l).reverse(19, 1979);
        std::rotate(v2.begin(), v2.begin() + cut, v2.end());
        std::reverse(v2.begin() + 19, v2.begin() + 1979);
        Check(history, v2);
    }
}

struct Overloaded
{
    int value;

    explicit Overloaded(int x) : value(x)
    {
    }

    explicit Overloaded(std::int64_t x) : value(static_cast<int>(x))
    {
    }

    friend Overloaded operator+(Overloaded x, Overloaded y)
    {
        return Overloaded(x.value + y.value);
    }

    friend Overloaded operator*(Overloaded x, Overloaded y)
    {
        return Overloaded(x.value * y.value);
    }
};

void IntegerConversions()
{
    // 16 ビット整数の和と積では、int に昇格した値を元の型に戻す。
    const sirkit::PersistentAffineSequence s(std::vector<std::int16_t>(129, 2));
    const auto t = s.affine(0, 129, 2, 1).affine(0, 129, -3, 4);
    Expect(t.total() == -1419 && t.sum(3, 125) == -1342);
    Expect(t.reverse(20, 100).replace(64, 65, s.slice(0, 1)).total() == -1406);
    Expect(s.total() == 258);

    // 自作の数値型に符号付き 32 ビットと 64 ビットのコンストラクタがある場合。
    const sirkit::PersistentAffineSequence u(std::vector<Overloaded>(65, Overloaded(3)));
    const auto v = u.affine(0, 65, Overloaded(2), Overloaded(-1));
    Expect(v.sum(2, 48).value == 230 && v.total().value == 325);
    Expect(u.total().value == 195);
}

struct Fixed
{
    const long long value;
    explicit Fixed(long long x) : value(x)
    {
    }
    friend Fixed operator+(Fixed a, Fixed b)
    {
        return Fixed(a.value + b.value);
    }
    friend Fixed operator*(Fixed a, Fixed b)
    {
        return Fixed(a.value * b.value);
    }
};

struct Tracked
{
    static inline int live = 0;
    static inline int budget = -1;
    long long value;

    explicit Tracked(long long x) : value(x)
    {
        ++live;
    }
    Tracked(const Tracked &other) : Tracked(other.value)
    {
    }
    Tracked &operator=(const Tracked &) = default;
    ~Tracked()
    {
        --live;
    }

    friend Tracked operator+(const Tracked &a, const Tracked &b)
    {
        if (budget == 0)
        {
            throw std::runtime_error("addition");
        }
        if (budget > 0)
        {
            --budget;
        }
        return Tracked(a.value + b.value);
    }
    friend Tracked operator*(const Tracked &a, const Tracked &b)
    {
        return Tracked(a.value * b.value);
    }
};

void Ownership()
{
    const sirkit::PersistentAffineSequence fixed(std::vector<Fixed>{Fixed(7), Fixed(11), Fixed(5)});
    Expect(fixed.sum(1, 3).value == 16);
    const sirkit::PersistentAffineSequence across(std::vector<Fixed>(129, Fixed(5)));
    Expect(across.sum(61, 66).value == 25);
    using History = sirkit::PersistentAffineSequence<Tracked>;
    {
        const History base(std::vector<Tracked>(257, Tracked(2)));
        const auto active = Tracked::live;
        auto alias = base;
        Expect(active == Tracked::live);
        Tracked::budget = 0;
        ExpectThrow<std::runtime_error>([&]
                                        {
                                            alias = base.affine(0, 257, Tracked(3), Tracked(2));
                                        });
        Expect(Tracked::live == active);
        Tracked::budget = 50;
        ExpectThrow<std::runtime_error>([&]
                                        {
                                            alias = base.affine(1, 256, Tracked(3), Tracked(2));
                                        });
        Tracked::budget = -1;
        Expect(active == Tracked::live);
        Expect(alias.total().value == 514);
        alias = base.affine(1, 256, Tracked(3), Tracked(2));
        Expect(alias.total().value == 2044);
        alias = History{};
        Expect(active == Tracked::live);
    }
    Expect(Tracked::live == 0);
}

void LimitsAndCopies()
{
    Rope empty;
    Check(empty, {});
    const std::vector<long long> values{1, 2, 3, 4, 5, 6, 7, 8};
    Rope seq(values);
    auto middle = seq.affine(2, 7, 3, -2).reverse(0, 7);
    Check(middle, {19, 16, 13, 10, 7, 2, 1, 8});
    auto overlapping = middle.replace(1, 5, middle.slice(2, 6));
    Check(overlapping, {19, 13, 10, 7, 2, 2, 1, 8});
    Check(middle, {19, 16, 13, 10, 7, 2, 1, 8});
    Check(seq, values);
    Check(seq.copy_from(0, 0, empty), values);
    Check(seq.copy_from(0, 8, seq), values);
    Check(seq.copy_from(0, 8, middle), {19, 16, 13, 10, 7, 2, 1, 8});
    Check(seq.copy_from(1, 3, middle), {1, 16, 13, 4, 5, 6, 7, 8});
    Check(seq.copy_from(6, 8, middle), {1, 2, 3, 4, 5, 6, 1, 8});
    Check(seq.copy_from(2, 6, middle), {1, 2, 13, 10, 7, 2, 7, 8});
    Check(seq.copy_from(1, 3, Rope(values).reverse(0, 3)), {1, 2, 1, 4, 5, 6, 7, 8});
    Check(seq.copy_from(1, 3, middle.slice(0, 4)), {1, 16, 13, 4, 5, 6, 7, 8});
    Rope moved(std::move(middle));
    Expect(middle.empty());
    Expect(moved.sum(1, 7) == 49);

    const std::vector<long long> zero{0};
    auto shared = Rope(zero);
    for (int i = 0; i < 30; ++i)
    {
        shared = shared.concat(shared);
    }
    const std::size_t length = std::size_t{1} << 30;
    Expect(shared.size() == length && shared.sum(length - 5, length) == 0);
    Expect(shared.affine(length - 1, length, 1, 7).total() == 7);
    ExpectThrow<std::length_error>([&]
                                   {
                                       (void)shared.concat(shared);
                                   });
    ExpectThrow<std::length_error>([&]
                                   {
                                       (void)shared.replace(0, 0, shared);
                                   });
    Expect(shared.total() == 0 && shared.size() == length);
    // 短い列の内部に、はるかに高い共有木を挿入する。逆に巨大な木のほぼ全体を削除する。
    const auto extended = seq.replace(3, 4, shared);
    Expect(extended.size() == length + 7 && extended.sum(3, 3 + length) == 0);
    Check(extended.replace(3, 3 + length, Rope{}), {1, 2, 3, 5, 6, 7, 8});
    const auto clipped = extended.replace(1, extended.size() - 1, seq);
    Check(clipped, {1, 1, 2, 3, 4, 5, 6, 7, 8, 8});
#ifndef SKIP_RUNTIME_CHECKS
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)seq.reverse(4, 3);
                                   });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)seq.slice(4, 9);
                                   });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)empty.split(1);
                                   });
#endif
}
}

int main()
{
    Boundaries();
    ReplacementHeights();
    Ownership();
    IntegerConversions();
    RandomHistory();
    LimitsAndCopies();
}
