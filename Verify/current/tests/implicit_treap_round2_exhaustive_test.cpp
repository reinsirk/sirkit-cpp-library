// SPDX-License-Identifier: CC0-1.0
#ifndef HEADER
#define HEADER "../../../DataStructure/implicit_treap.cpp"
#endif
#include HEADER

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
// 0 は空き、1..23 は文字。長さ 8 以下の列を切ったり、つないだりする。
// ID なしでは 64 バイトに収まるノード、ID 付きでは親リンクを持つノードを使う。
using Word = std::array<std::uint8_t, 8>;
using Table = std::array<std::uint8_t, 24>;

void check(bool ok)
{
    if (!ok) throw std::runtime_error("implicit treap: interval or ID mismatch");
}

Word concat(Word a, Word b)
{
    std::size_t i = 0;
    while (i < a.size() && a[i] != 0) ++i;
    for (auto x : b)
    {
        if (x == 0) break;
        check(i < a.size());
        a[i++] = x;
    }
    return a;
}

Word empty_word() { return {}; }

Word replace(Table f, Word word)
{
    for (auto& x : word) x = f[x];
    return word;
}

Table compose(Table f, Table g)
{
    for (auto& x : g) x = f[x];
    return g;
}

Table table(int a, int b)
{
    Table result{};
    for (int i = 1; i <= 23; ++i)
    {
        result[i] = static_cast<std::uint8_t>((a * (i - 1) + b) % 23 + 1);
    }
    return result;
}

Table identity() { return table(1, 0); }

template<bool indexed>
using Tree = sirkit::lazy_implicit_treap<Word, concat, empty_word, Table, replace, compose, identity, false, indexed>;

struct Entry
{
    int id;
    std::uint8_t value;
};

Word slice(const std::vector<Entry>& model, int l, int r)
{
    Word expected{};
    for (int i = l; i < r; ++i) expected[i - l] = model[i].value;
    return expected;
}

template<bool indexed>
void verify(Tree<indexed>& tree, const std::vector<Entry>& model)
{
    const int n = static_cast<int>(model.size());
    check(tree.size() == n && tree.all_prod() == slice(model, 0, n));
    if constexpr (indexed)
    {
        // 位置の照会を終えるまで、反転や作用を get で伝播させない。
        for (int i = 0; i < n; ++i) check(tree.position_of(model[i].id) == i);
        for (int i = 0; i < n; ++i) check(tree.get_id(i) == model[i].id);
    }
    auto values = tree.to_vector();
    for (int i = 0; i < n; ++i) check(values[i] == Word{model[i].value});
}

template<bool indexed>
std::size_t exercise()
{
    std::size_t count = 0;
    for (int n = 0; n <= 8; ++n)
    {
        Tree<indexed> base{Word{}};
        std::vector<Entry> initial;
        for (int i = 0; i < n; ++i)
        {
            const int pos = i % 2 ? 0 : i;
            const Entry e{2 * i + 1, static_cast<std::uint8_t>(i + 1)};
            if constexpr (indexed) base.insert_at_with_id(pos, e.id, Word{e.value});
            else base.insert_at(pos, Word{e.value});
            initial.insert(initial.begin() + pos, e);
        }
        // 二つの区間を独立に選び、交差・包含・非交差・空区間を全て試す。
        for (int l = 0; l <= n; ++l) for (int r = l; r <= n; ++r)
        {
            auto pending = base;
            auto before = initial;
            pending.apply(0, n, table(5, 9));
            pending.reverse(l, r);
            pending.apply(l, r, table(3, 4));
            pending.reverse(0, n);
            for (auto& e : before) e.value = table(5, 9)[e.value];
            std::reverse(before.begin() + l, before.begin() + r);
            for (int i = l; i < r; ++i) before[i].value = table(3, 4)[before[i].value];
            std::reverse(before.begin(), before.end());

            for (int a = 0; a <= n; ++a) for (int b = a; b <= n; ++b)
            {
                auto tree = pending;
                auto model = before;
                tree.reverse(a, b);
                tree.apply(0, n, table(2, 7));
                std::reverse(model.begin() + a, model.begin() + b);
                for (auto& e : model) e.value = table(2, 7)[e.value];
                check(tree.all_prod() == slice(model, 0, n));
                if constexpr (indexed)
                {
                    for (int i = 0; i < n; ++i) check(tree.position_of(model[i].id) == i);
                }

                auto other = tree;
                other.erase(l, r);
                check(tree.erase_prod(l, r) == slice(model, l, r));
                if constexpr (indexed)
                {
                    for (int i = l; i < r; ++i)
                    {
                        check(tree.position_of(model[i].id) == -1 && !other.contains_id(model[i].id));
                    }
                }
                const int reuse = l < r ? model[l].id : -1;
                model.erase(model.begin() + l, model.begin() + r);
                verify(other, model);
                if (l < r)
                {
                    if constexpr (indexed) tree.insert_at_with_id(l, reuse, Word{23});
                    else tree.insert_at(l, Word{23});
                    model.insert(model.begin() + l, Entry{reuse, 23});
                }
                verify(tree, model);
                ++count;
            }
        }
    }
    return count;
}
} // namespace

int main()
{
    const auto cases = exercise<false>() + exercise<true>();
    std::cout << cases << " overlapping interval and lazy reversal checks passed\n";
}
