// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Partially_Persistent_Union_Find.cpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using History = sirkit::PartiallyPersistentUnionFind;
using Connectivity = sirkit::PartiallyPersistentConnectivity;
template <class T>
concept PastSize = requires(const T &uf) { uf.size(0, 0); };
template <class T>
concept PastUnion = requires(const T &uf) { uf.union_size(0, 0, 0); };
template <class T>
concept PastThreshold = requires(const T &uf) { uf.first_union_size_at_least(0, 0, 0); };
static_assert(PastSize<History> && PastUnion<History> && PastThreshold<History>);
static_assert(!PastSize<Connectivity> && !PastUnion<Connectivity> && !PastThreshold<Connectivity>);
struct Snapshot
{
    std::vector<int> id, count;
    explicit Snapshot(int n) : id(n), count(n, 1)
    {
        std::iota(id.begin(), id.end(), 0);
    }
    bool merge(int a, int b)
    {
        a = id[a];
        b = id[b];
        if (a == b)
        {
            return false;
        }
        if (count[a] < count[b])
        {
            std::swap(a, b);
        }
        count[a] += count[b];
        count[b] = 0;
        std::replace(id.begin(), id.end(), b, a);
        return true;
    }
    int total(int a, int b) const
    {
        return count[id[a]] + (id[a] == id[b] ? 0 : count[id[b]]);
    }
    std::vector<std::vector<int>> groups() const
    {
        std::vector<std::vector<int>> result;
        for (int v = 0; v < static_cast<int>(id.size()); ++v)
        {
            if (std::find(id.begin(), id.begin() + v, id[v]) != id.begin() + v)
            {
                continue;
            }
            result.emplace_back();
            for (int u = v; u < static_cast<int>(id.size()); ++u)
            {
                if (id[u] == id[v])
                {
                    result.back().push_back(u);
                }
            }
        }
        return result;
    }
};

template <class Predicate>
std::optional<int> First(const std::vector<Snapshot> &states, Predicate matches)
{
    for (int t = 0; t < static_cast<int>(states.size()); ++t)
    {
        if (matches(states[t]))
        {
            return t;
        }
    }
    return std::nullopt;
}
void Check(const History &uf, const std::vector<Snapshot> &states, int a, int b, int t, int k)
{
    const auto &past = states[t], &now = states.back();
    assert(uf.leader(a, t) == past.id[a]);
    assert(uf.leader(a) == now.id[a]);
    assert(uf.size(a, t) == past.count[past.id[a]]);
    assert(uf.size(a) == now.count[now.id[a]]);
    assert(uf.issame(a, b, t) == (past.id[a] == past.id[b]));
    assert(uf.issame(a, b) == (now.id[a] == now.id[b]));
    assert(uf.union_size(a, b, t) == past.total(a, b));
    assert(uf.union_size(a, b) == now.total(a, b));
    assert(uf.first_connected(a, b) == First(states,
                                             [&](const Snapshot &s)
                                             {
                                                 return s.id[a] == s.id[b];
                                             }));
    assert(uf.first_size_at_least(a, k) == First(states,
                                                 [&](const Snapshot &s)
                                                 {
                                                     return s.count[s.id[a]] >= k;
                                                 }));
    assert(uf.first_union_size_at_least(a, b, k) == First(states,
                                                          [&](const Snapshot &s)
                                                          {
                                                              return s.total(a, b) >= k;
                                                          }));
}
void Random()
{
    std::mt19937 rng(226573089);
    for (int n : {1, 2, 3, 5, 8, 15, 16, 17, 35, 64, 129, 239})
    {
        History uf(n);
        Connectivity light(n);
        std::vector<Snapshot> states{Snapshot(n)};
        for (int step = 0; step < 3 * n; ++step)
        {
            const int a = rng() % n, b = rng() % n;
            const auto &old = states.back();
            auto next = old;
            const bool joined = next.merge(a, b);
            int calls = 0;
            const bool changed = uf.unite(a, b,
                                          [&](int winner, int loser)
                                          {
                                              ++calls;
                                              assert(next.id[a] == winner);
                                              assert(loser == (winner == old.id[a] ? old.id[b] : old.id[a]));
                                              assert(uf.version() == static_cast<int>(states.size()) - 1);
                                              assert(!uf.same(winner, loser));
                                              assert(uf.size(winner) + uf.size(loser) == next.count[winner]);
                                          });
            assert(joined == changed && calls == int(joined));
            assert(light.merge(a, b) == joined);
            assert(light.version() == uf.version());
            assert(light.same(a, b) && light.root(a) == uf.root(a));
            if (joined)
            {
                states.push_back(std::move(next));
            }
            assert(uf.version() == static_cast<int>(states.size()) - 1);
            assert(uf.component_count() == n - uf.version());
            for (int z = 0; z < 10; ++z)
            {
                const int i = rng() % n, j = rng() % n, t = rng() % states.size();
                const int k = z == 0 ? states[t].total(i, j) : int(rng() % (n + 4)) - 1;
                assert(uf.component_count(t) == n - t);
                Check(uf, states, i, j, t, k);
                assert(light.leader(i, t) == states[t].id[i]);
                assert(light.issame(i, j, t) == uf.issame(i, j, t));
                assert(light.first_connected(i, j) == uf.first_connected(i, j));
                assert(light.union_size(i, j) == uf.union_size(i, j));
                assert(uf.singleton_count(t) ==
                       int(std::count(states[t].count.begin(), states[t].count.end(), 1)));
            }
        }
        assert(uf.singleton_count() == uf.singleton_count(uf.version()));
        for (int t = 0; t <= uf.version(); ++t)
        {
            assert(light.groups(t) == states[t].groups());
            assert(uf.groups(t) == states[t].groups());
        }
        assert(uf.groups() == states.back().groups());
    }
}

void Blocks()
{
    // 左右の長い履歴を交互に伸ばし、最後に両者をつなぐ。片側の頂点を後から追加する。
    constexpr int n = 1024;
    History uf(n);
    for (int i = 2; i < n - 2; ++i)
    {
        assert(uf.unite(i % 2, i));
    }
    assert(!uf.first_union_size_at_least(0, 1, n - 1));
    for (int k = 2; k <= n - 2; ++k)
    {
        assert(uf.first_union_size_at_least(0, 1, k) == k - 2);
        assert(uf.first_union_size_at_least(1, 0, k) == k - 2);
    }
    const auto frozen = uf.version();
    assert(uf.unite(1, 0));
    assert(uf.first_connected(2, 3) == frozen + 1);
    assert(!uf.same(2, 3, frozen));
    assert(uf.first_union_size_at_least(2, 3, n - 2) == frozen);
    assert(!uf.first_union_size_at_least(2, 3, n));
    assert(uf.unite(0, n - 1));
    assert(uf.first_union_size_at_least(2, 3, n - 1) == frozen + 2);
    assert(uf.unite(1, n - 2));
    assert(uf.first_union_size_at_least(n - 1, n - 2, n) == frozen + 2);
    assert(uf.first_size_at_least(n - 1, n) == frozen + 3);
    assert(!uf.first_union_size_at_least(0, 1, std::numeric_limits<int>::max()));
    assert(uf.first_union_size_at_least(0, 1, std::numeric_limits<int>::min()) == 0);

    History balanced(n);
    for (int d = 1; d < n; d *= 2)
    {
        for (int i = 0; i < n; i += 2 * d)
        {
            assert(balanced.merge(i, i + d));
        }
        assert(balanced.first_size_at_least(n - 1, 2 * d) == balanced.version());
        assert(balanced.first_connected(n - 1, n - 2 * d) == balanced.version());
    }
    assert(balanced.first_union_size_at_least(n / 2 - 1, n - 1, n) == n - 2);
}
template <class Error, class F>
void Throws(F test)
{
    try
    {
        test();
        assert(false);
    }
    catch (const Error &)
    {
    }
}

void Interleaved()
{
    // 交互に勝つ代表を増やし、履歴配列の再配置とピボットで打ち切る場合を両方調べる。
    constexpr int roots = 5;
    constexpr int n = roots * 1026;
    History uf(n);
    for (int i = roots; i < n; ++i)
    {
        assert(uf.unite(i % roots, i));
    }
    assert(uf.singleton_count() == 0);
    auto saved = uf;
    Throws<std::runtime_error>(
        [&]
        {
            uf.unite(0, 2,
                     [&](int, int)
                     {
                         assert(uf.first_connected(0, 2) == std::nullopt);
                         assert(uf.singleton_count() == 0);
                         throw std::runtime_error("stop");
                     });
        });
    assert(uf.groups() == saved.groups());
    for (int k = 3; k <= 2052; ++k)
    {
        const int p = k - 2;
        const int t = (p - 1) / 2 * roots + ((p & 1) ? 2 : 4);
        assert(uf.first_union_size_at_least(1, 3, k) == t);
        assert(uf.first_union_size_at_least(3, 1, k) == t);
        assert(uf.union_size(1, 3, t - 1) == k - 1);
        assert(uf.union_size(1, 3, t) == k);
    }
    assert(uf.first_size_at_least(2, 917) == 915 * roots + 3);
    assert(!uf.first_union_size_at_least(1, 3, 2053));
    assert(!uf.first_union_size_at_least(1, 3, std::numeric_limits<int>::max()));
    assert(uf.first_size_at_least(2, std::numeric_limits<int>::min()) == 0);
    assert(uf.first_union_size_at_least(1, 3, std::numeric_limits<int>::min()) == 0);
    assert(saved.unite(0, 3));
    assert(saved.unite(0, 1));
    assert(saved.first_union_size_at_least(1, 3, 3078) == uf.version() + 1);
    assert(saved.first_size_at_least(1, 3078) == uf.version() + 2);
    assert(saved.singleton_count(1) == n - 2);
    assert(!uf.same(0, 3));
}
void Sparse()
{
    Connectivity a(1025);
    auto untouched = a;
    assert(!untouched.empty() && untouched.size() == 1025);
    assert(a.size(1024) == 1 && a.union_size(3, 6) == 2 && a.union_size(3, 3) == 1);
    assert(a.leader(1024, 0) == 1024 && !a.same(1, 2));
    for (int i : {127, 128, 255, 1023, 1024})
    {
        assert(a.merge(i, 0));
    }
    assert(!a.first_connected(456, 127));
    assert(!a.first_connected(127, 456));
    assert(!a.first_connected(64, 1024));
    assert(a.root(456) == 456 && a.size(456) == 1);
    assert(a.size(1024) == 6 && a.union_size(127, 456) == 7);
    auto b = a;
    assert(b.groups() == a.groups() && b.groups(2) == a.groups(2));
    assert(b.unite(456, 1024));
    assert(a.component_count() == 1020 && b.component_count() == 1019);
    assert(b.first_connected(456, 0) == 6 && !a.same(456, 0));
    auto c = std::move(b);
    assert(b.groups().empty() && b.component_count() == 0);
    b = untouched;
    a = c;
    assert(a.same(0, 456) && !b.same(0, 456));
    c = std::move(b);
    assert(b.empty() && c.version() == 0);
    Throws<std::logic_error>(
        [&]
        {
            c.unite(791, 128,
                    [&](int, int)
                    {
                        throw std::logic_error("abort");
                    });
        });
    assert(!c.same(128, 791) && c.version() == 0);
    assert(c.groups() == untouched.groups());
    assert(c.unite(791, 128));
    assert(c.same(128, 791));
}
void Boundaries()
{
    Connectivity link(4);
    assert(!link.first_connected(0, 1));
    assert(link.unite(0, 1,
                      [&](int x, int y)
                      {
                          assert(link.size(x) == 1 && link.size(y) == 1);
                      }));
    auto before = link;
    assert(before.unite(2, 1));
    Connectivity moved(std::move(before));
    assert(before.empty() && before.version() == 0 && !link.same(1, 2));
    assert(moved.first_connected(1, 2) == 2 && !moved.same(1, 2, 1));
    assert(!moved.first_connected(0, 3));
    assert(History().singleton_count() == 0);
    const History empty;
    assert(empty.groups().empty() && empty.version() == 0 && empty.component_count() == 0 && empty.empty());
    Throws<std::length_error>(
        []
        {
            History too_large(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        });
    History uf(6);
    assert(!uf.empty() && uf.size() == 6 && uf.first_connected(0, 0) == 0);
    assert(!uf.unite(2, 2));
    assert(uf.unite(0, 1));
    Throws<std::logic_error>(
        [&]
        {
            uf.unite(2, 0,
                     [](int, int)
                     {
                         throw std::logic_error("abort");
                     });
        });
    assert(uf.version() == 1 && !uf.same(0, 2) && uf.size(0) == 2);
    assert(!uf.first_size_at_least(1, 3));
    assert(uf.merge(2, 0));
    auto copy = uf;
    assert(copy.unite(3, 2));
    assert(!uf.same(3, 2));
    History destination(std::move(copy));
    assert(copy.empty() && copy.version() == 0 && destination.same(3, 2));
    copy = uf;
    assert(copy.size() == 6 && copy.first_connected(1, 2) == 2);
    copy = std::move(destination);
    assert(destination.empty() && destination.version() == 0 && copy.first_connected(3, 2) == 3);
#ifndef SKIP_RUNTIME_CHECKS
    Throws<std::out_of_range>(
        [&]
        {
            static_cast<void>(empty.root(0));
        });
    Throws<std::out_of_range>(
        [&]
        {
            static_cast<void>(uf.size(-1));
        });
    Throws<std::out_of_range>(
        [&]
        {
            static_cast<void>(uf.root(0, -1));
        });
    Throws<std::out_of_range>(
        [&]
        {
            static_cast<void>(uf.component_count(3));
        });
    Throws<std::out_of_range>(
        [&]
        {
            static_cast<void>(uf.first_union_size_at_least(6, 1, 0));
        });
    Throws<std::out_of_range>(
        [&]
        {
            static_cast<void>(uf.first_connected(1, 6));
        });
    Throws<std::out_of_range>(
        [&]
        {
            uf.unite(1, 6);
        });
    assert(uf.version() == 2);
#endif
}
}
int main()
{
    Boundaries();
    Interleaved();
    Sparse();
    Random();
    Blocks();
}
