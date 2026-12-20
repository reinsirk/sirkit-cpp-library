// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/General_B_Matching.cpp"
#include <cstdlib>
#include <limits>
#include <random>
using Edges = std::vector<std::pair<int, int>>;
static void require(bool ok)
{
    if (!ok)
    {
        std::abort();
    }
}
static int optimum(std::vector<int> &b, const Edges &e, std::size_t i = 0)
{
    if (i == e.size())
    {
        return 0;
    }
    int answer = optimum(b, e, i + 1);
    auto [u, v] = e[i];
    if (u != v && b[u] && b[v])
    {
        --b[u];
        --b[v];
        answer = std::max(answer, 1 + optimum(b, e, i + 1));
        ++b[u];
        ++b[v];
    }
    return answer;
}
static void check(std::vector<int> b, const Edges &e, int expected = -1)
{
    if (expected < 0)
    {
        expected = optimum(b, e);
    }
    auto ids = sirkit::general_b_matching(b, e);
    require(int(ids.size()) == expected);
    std::size_t next = 0;
    for (auto i : ids)
    {
        require(next <= i && i < e.size());
        next = i + 1;
        auto [u, v] = e[i];
        require(u != v && --b[u] >= 0 && --b[v] >= 0);
    }
}
static void alternating_forests()
{
    // 密な多重グラフで同じ空き頂点に向かう2本、別の組が先に使った候補を区別する。
    Edges dense{{0, 1}, {2, 3}, {4, 5}, {0, 6}, {1, 6}, {2, 6}, {3, 7}, {0, 8}, {9, 1}};
    for (int i = 10; i < 34; i += 2) dense.emplace_back(i, i + 1);
    dense.resize(1200, {0, 1});
    check(std::vector<int>(34, 1), dense, 17);
    dense.emplace_back(0, 0);
    check(std::vector<int>(34, 1), dense, 17);
    // 2 本足りない小さいグラフでは、密でも通常の探索で解く。
    Edges many{{0, 1}, {2, 3}, {4, 0}, {1, 5}, {6, 2}, {3, 7}};
    many.resize(300, {0, 1});
    check(std::vector<int>(8, 1), many, 4);
    // 長さ3では上界に届かない場合も、後続の通常探索に全辺を引き渡す。
    Edges long_path{{1, 2}, {3, 4}, {0, 1}, {2, 3}, {4, 5}};
    long_path.resize(210, {1, 2});
    check(std::vector<int>(6, 1), long_path, 3);
    // 枠の番号を 2 倍しても、孤立点の上限が演算に入らない。
    check({2, 2, 2, 2, std::numeric_limits<int>::max()},
          {{0, 1}, {0, 2}, {1, 2}, {1, 2}, {0, 3}, {0, 3}, {0, 3}}, 4);
    // 長い増加路を先にとると経路の組み直しが必要。並行する3辺を1組で与える。
    Edges repeated;
    for (auto edge : Edges{
             {29, 1}, {30, 2}, {34, 4}, {35, 5}, {36, 6}, {38, 8}, {39, 9}, {40, 10},
             {41, 11}, {43, 12}, {45, 13}, {46, 14}, {47, 15}, {48, 16}, {49, 17}, {50, 18},
             {51, 19}, {52, 20}, {53, 21}, {55, 22}, {56, 23}, {57, 24}, {43, 3}, {32, 42},
             {23, 30}, {41, 12}, {50, 27}, {34, 33}, {6, 40}, {25, 19}, {14, 45}, {23, 44},
             {10, 13}, {3, 32}, {55, 36}, {38, 22}, {4, 29}, {28, 37}, {47, 7}, {52, 17},
             {11, 34}, {20, 24}, {32, 44}, {41, 1}, {44, 24}, {5, 21}, {37, 48}, {11, 54},
             {53, 8}, {49, 9}, {7, 26}, {46, 57}, {10, 28}, {51, 35}, {0, 33}, {26, 1},
             {35, 57}, {16, 18}, {28, 15}, {25, 50}, {31, 39}, {0, 2}, {56, 42},
         })
    {
        repeated.insert(repeated.end(), 3, edge);
    }
    check(std::vector<int>(58, 1), repeated, 29);

    // すべての未対応点から同じ中継点に到達する。先に並べた中央の辺だけが貪欲に選ばれる。
    for (int capacity : {1, 2})
    {
        const int k = 32;
        std::vector<int> b(8 * k, capacity);
        Edges e;
        for (int i = 0; i < k; ++i)
        {
            for (int j : {1, 3, 5})
            {
                e.insert(e.end(), capacity, {j * k + i, (j + 1) * k + i});
            }
        }
        for (int i = 0; i < k; ++i)
        {
            for (int j = 0; j < k; ++j)
            {
                e.insert(e.end(), capacity, {i, k + j});
            }
            for (int j : {2, 4, 6})
            {
                e.insert(e.end(), 3, {j * k + i, (j + 1) * k + i});
            }
        }
        check(b, e, 4 * capacity * k);
        // 独立な対応済みの成分が多数あっても探索結果は変わらない。
        b.resize(k * 16, capacity);
        for (int i = k * 8; i < k * 16; i += 2)
            e.insert(e.end(), 3, {i, i + 1});
        check(b, e, 8 * capacity * k);
    }

    // 一つの中心につないだ奇数個の頂点を持つ成分では、中心で補える余りは1個まで。
    for (int width : {3, 5, 7})
    {
        for (int cap : {1, 3})
        {
            if (cap >= width) continue;
            const int count = 80;
            std::vector<int> b(width * count + 1, cap);
            b.back() = 1;
            Edges e;
            for (int k = 0; k < count; ++k)
            {
                for (int i = 0; i < width; ++i)
                    for (int j = 0; j < i; ++j)
                        e.emplace_back(k * width + i, k * width + j);
                e.emplace_back(k * width, width * count);
            }
            e.emplace_back(0, 0);
            std::mt19937 order(295663);
            for (int i = 0; i < 4; ++i)
            {
                check(b, e, count * (width * cap / 2) + 1);
                std::shuffle(e.begin(), e.end(), order);
            }
        }
    }
    // 0, 1 を含む側の2点が全辺を覆う。
    check({1, 1, 1, 1, 1, 1, 1, 1}, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {0, 4}, {1, 5}, {0, 6}, {1, 7},
        {4, 1}, {5, 0}, {6, 1}, {7, 0}, {2, 0}, {3, 1}, {6, 1}, {7, 0}}, 2);
}

static void prescribed_optimum()
{
    // 各対に c 本を置くので ck 本は選べる。さらに点を加えた場合も
    // 全辺が最初の k 点のいずれかに接し、その合計容量を超えられない。
    for (unsigned seed : {9964u, 31080u, 36628u, 39525u, 65072u, 115412u, 266925u,
                          348276u, 409638u, 438007u})
    {
        std::mt19937 rng(seed);
        int k = 2 + int(rng() % 45), c = 1 + int(rng() % 4);
        int extra = (rng() & 1) ? int(rng() % (k + 1)) : 0;
        int n = k * 2 + extra;
        std::vector<int> b(n, c);
        Edges e;
        for (int i = 0; i < k; ++i)
            e.insert(e.end(), c, {i, i + k});
        int m = int(rng() % (4 * n));
        for (int i = 0; i < m; ++i)
        {
            int u = int(rng() % (extra ? k : n)), v = int(rng() % n);
            e.emplace_back(u, v);
        }
        for (int i = int(e.size()); i > 1; --i)
            std::swap(e[i - 1], e[rng() % i]);
        check(b, e, c * k);
    }
}

static void flower_lengths()
{
    // 各閉路で1点だけ枠が2つ余る。そこを両端とする増加路を使えば全枠が埋まる。
    Edges e;
    std::vector<int> b;
    int expected = 0;
    for (int k = 3; k < 43; ++k)
    {
        int first = int(b.size());
        b.insert(b.end(), 2 * k + 1, 1);
        b[first] = 2;
        for (int i = 1; i < 2 * k; i += 2)
            e.emplace_back(first + i, first + i + 1);
        for (int i = 0; i < 2 * k; i += 2)
            e.emplace_back(first + i, first + i + 1);
        e.emplace_back(first, first + 2 * k);
        e.emplace_back(first, first + 1);
        expected += k + 1;
    }
    check(b, e, expected);
    // 中心で補えるのは複数の奇閉路のうち1個。長い増加路の探索後にも不足が残る。
    int x = int(b.size());
    b.push_back(1);
    for (int i = 0; i < 8; ++i)
    {
        int a = int(b.size());
        b.insert(b.end(), 3, 1);
        e.insert(e.end(), {{a, a + 1}, {a + 1, a + 2}, {a + 2, a}, {x, a}});
    }
    check(b, e, expected + 9);
    check(std::vector<int>(6, 1), {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 3}}, 2);
    // 2本の候補が共通の対応辺や頂点を使うとき、重複して反転してはいけない。
    check({2, 1, 1, 1, 1}, {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 2}, {0, 3}, {0, 4}}, 3);
    check({1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2}, {{0, 1}, {2, 3}, {4, 5}, {0, 6}, {2, 7}, {4, 8},
        {1, 3}, {5, 3}, {0, 6}, {2, 7}, {4, 8}, {0, 9}, {0, 9}, {2, 10}, {2, 10}, {2, 10}}, 4);
}

int main()
{
    alternating_forests();
    prescribed_optimum();
    flower_lengths();
    // 中央の二重辺を先に選ぶと、両端を結ぶ長い増加路だけが残る。
    Edges doubled;
    int offset = 0;
    for (int k = 1; k <= 80; ++k)
    {
        for (int parity : {1, 0})
        {
            for (int i = parity; i < 2 * k - 1; i += 2)
            {
                doubled.insert(doubled.end(), 2, {offset + i, offset + i + 1});
            }
        }
        offset += 2 * k;
    }
    check(std::vector<int>(offset, 2), doubled, offset);

    // 各 K5 は容量の合計が奇数。頂点番号を交互にし、成分間の橋の有無を比べる。
    Edges cliques;
    for (int k = 0; k < 40; ++k)
    {
        for (int i = k; i < 200; i += 40)
        {
            for (int j = i + 40; j < 200; j += 40)
            {
                cliques.emplace_back(i, j);
            }
        }
    }
    check(std::vector<int>(200, 3), cliques, 280);
    for (int k = 1; k < 40; ++k)
    {
        cliques.emplace_back(k - 1, k);
    }
    check(std::vector<int>(200, 3), cliques, 300);
    // 端で確定した辺と、残った成分の解を元の辺番号順に戻す。
    cliques.insert(cliques.begin() + 1, {{200, 201}, {201, 202}});
    check(std::vector<int>(203, 3), cliques, 302);
    check({}, {});
    check({3, 2, 1, 1, 1, 2, 2}, {{0, 1}, {2, 3}, {5, 4}, {0, 1}, {0, 5}, {5, 2}, {6, 0}, {3, 6}}, 6);
    // 複数の空き枠を持つ根。2個目の枠も閉路を経由して増加路の端点になる。
    check({2, 1, 1}, {{1, 2}, {0, 1}, {0, 2}}, 2);
    std::mt19937 gen(924081);
    for (int i = 0; i < 6000; ++i)
    {
        int n = 1 + int(gen() % 9);
        Edges e(gen() % 14);
        std::vector<int> b(n);
        for (int &x : b)
        {
            x = int(gen() % 5);
        }
        for (auto &[x, y] : e)
        {
            x = int(gen() % n);
            y = int(gen() % n);
        }
        check(b, e);
        std::reverse(e.begin(), e.end());
        check(b, e);
    }
    // 複数ブロックをまたぐ縮約と内頂点への辺。次数で切り詰めた上界を達成する。
    for (unsigned seed : {18u, 19u, 52u, 84u, 258u, 21162u, 482207u})
    {
        std::mt19937 rng(seed);
        int count = 3 + int(rng() % 40);
        Edges e(rng() % (count * 6));
        std::vector<int> b(count), degree(count);
        for (auto &x : b)
        {
            x = 1 + int(rng() % 4);
        }
        for (auto &[u, v] : e)
        {
            u = int(rng() % count);
            v = int(rng() % count);
            if (u != v)
            {
                ++degree[u];
                ++degree[v];
            }
        }
        int bound = 0;
        for (int i = 0; i < count; ++i)
        {
            bound += std::min(b[i], degree[i]);
        }
        check(b, e, bound / 2);
    }
    // 孤立点、容量0の頂点、自己辺を除くと各頂点に枠が一つ。多重辺の復元は1本だけ。
    check({0, 5, 1, 1, 1, 7, 0}, {{0, 3}, {2, 3}, {1, 2}, {4, 3}, {3, 4}, {5, 5}}, 2);
    // 長さの異なる増加路を段階ごとに探索する。最後の増加で上界に達する。
    Edges stairs;
    for (int k = 1, start = 0; k <= 40; start += 2 * k, ++k)
    {
        for (int j = 1; j + 1 < 2 * k; j += 2)
            stairs.emplace_back(start + j, start + j + 1);
        for (int j = 0; j < 2 * k; j += 2)
            stairs.emplace_back(start + j, start + j + 1);
    }
    check(std::vector<int>(1640, 1), stairs, 820);
    // 奇数成分ごとに1点余る。簡易探索で増えなくなっても最大性は通常探索で確認する。
    stairs.insert(stairs.end(), {{1640, 1641}, {1641, 1642}, {1642, 1640},
                                 {1643, 1644}, {1644, 1645}, {1645, 1643}});
    check(std::vector<int>(1646, 1), stairs, 822);
    // 2段階目で長さ5の増加路を2本見つけ、残る長さ7の1本も通常探索で処理する。
    Edges short_paths;
    for (int start : {0, 4, 10, 16})
    {
        int end = start == 0 ? 4 : start == 16 ? 24 : start + 6;
        for (int parity : {1, 0})
        {
            for (int i = start + parity; i + 1 < end; i += 2)
            {
                short_paths.emplace_back(i, i + 1);
            }
        }
    }
    check(std::vector<int>(24, 1), short_paths, 12);
    // 次数1をなくしたパス群。端点ごとの三角形と、未対応点が残る奇数成分。
    Edges capped;
    int count = 0;
    for (int k = 1; k <= 36; ++k)
    {
        int a = count + 2 * k;
        capped.emplace_back(a, a + 1);
        capped.emplace_back(a + 2, a + 3);
        for (int p : {1, 0})
        {
            for (int j = p; j + 1 < 2 * k; j += 2)
            {
                capped.emplace_back(count + j, count + j + 1);
            }
        }
        for (int j : {0, 1})
        {
            capped.emplace_back(count, a + j);
            capped.emplace_back(a - 1, a + 2 + j);
        }
        count = a + 4;
    }
    for (int i = 0; i < 31; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            capped.emplace_back(count + j, count + i);
        }
    }
    std::mt19937 order(317);
    for (int i = 0; i < 8; ++i)
    {
        check(std::vector<int>(count + 31, 1), capped, count / 2 + 15);
        std::shuffle(capped.begin(), capped.end(), order);
    }
    constexpr int n = 20000;
    Edges path;
    for (int i = 1; i + 1 < n; i += 2)
    {
        path.emplace_back(i, i + 1);
    }
    for (int i = 0; i < n; i += 2)
    {
        path.emplace_back(i, i + 1);
    }
    check(std::vector<int>(n, 1), path, n / 2);
    Edges cycles;
    for (int start : {0, 1001})
    {
        for (int i = 0; i < 1001; ++i)
        {
            cycles.emplace_back(start + i, start + (i + 1) % 1001);
        }
    }
    check(std::vector<int>(2002, 1), cycles, 1000);
    for (int t = 0; t < 50; ++t)
    {
        Edges e;
        for (int i = 0; i < 80; ++i)
        {
            e.emplace_back(gen() % 40, gen() % 40);
        }
        for (int i = 0; i < 40; i += 2)
        {
            e.emplace_back(i, i + 1);
        }
        check(std::vector<int>(40, 1), e, 20);
    }
    try
    {
        sirkit::detail::check_b_matching_size(50000001);
        std::abort();
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        check({-1}, {}, 0);
        std::abort();
    }
    catch (const std::invalid_argument &)
    {
    }
    for (auto e : Edges{{0, -1}, {1, 0}})
    {
        try
        {
            check({1}, {e}, 0);
            std::abort();
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
