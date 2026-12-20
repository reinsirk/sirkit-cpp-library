#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 43880b5747512c8a19d7904341d07be6c948ca18c3a7f53e947d05d2b2a34ace
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/general_matching
// Submission: https://judge.yosupo.jp/submission/425838

// Library: Graph/General_B_Matching.cpp
// SPDX-License-Identifier: CC0-1.0
// 数学的参考: https://arxiv.org/abs/1703.03998
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/general_b_matching.md
// API一覧
// general_b_matching(limits,edges): 無向辺を各端の次数上限まで選び、最大本数の解の入力添字を昇順で返す。
// 頂点は0始まり。上限は非負。自己辺は無視し、多重辺は別々に選べる。
// O(n+m sqrt(1+Σmin(次数,上限)))時間、O(n+m)領域。辺数は5000万以下。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GENERAL_B_MATCHING_DEFINED
#define SIRKIT_GENERAL_B_MATCHING_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void check_b_matching_size(std::size_t m)
{
    if (m > 50000000)
    {
        throw std::length_error("general_b_matching edges");
    }
}
// Unit では各枠を直接結ぶ。一般の場合は端と枠の完全二部接続を共有する。
template <bool Unit>
class GabowBMatching
{
    using Edge = std::pair<int, int>;
    // 親が先に追加される木。ブロック内では祖先の生存ビットの最上位が代表。
    // 満杯のブロックを丸ごと通過するときだけ上位のUnion-Findに登録する。
    struct Forest
    {
        struct Block
        {
            unsigned live = 0;
            int start, up, count = 0, leader, size = 1, top;
        };
        int width, max_count;
        std::vector<int> owner, index, vertices;
        std::vector<unsigned> path;
        std::vector<Block> blocks;
        explicit Forest(int n) : width(int(std::bit_width(unsigned(n)))), max_count(n)
        {
        }
        void clear()
        {
            if (owner.empty())
            {
                owner.resize(max_count);
                index.resize(max_count);
                path.resize(max_count);
            }
            vertices.clear();
            blocks.clear();
        }
        void add(int x, int p)
        {
            int a = p < 0 ? -1 : owner[p];
            if (a < 0 || blocks[a].count == width)
            {
                a = int(blocks.size());
                blocks.push_back({0, int(vertices.size()), p, 0, a, 1, a});
                vertices.push_back(x);
                path[x] = 1;
            }
            else
            {
                auto &block = blocks[a];
                int k = block.count;
                if (std::has_single_bit(unsigned(k)))
                {
                    int pos = int(vertices.size());
                    vertices.resize(pos + 2 * k);
                    std::copy_n(vertices.begin() + block.start, k, vertices.begin() + pos);
                    block.start = pos;
                }
                vertices[block.start + k] = x;
                path[x] = path[p] | (1u << blocks[a].count);
            }
            owner[x] = a;
            index[x] = blocks[a].count++;
            blocks[a].live |= 1u << index[x];
        }
        int leader(int a)
        {
            int r = a;
            while (blocks[r].leader != r)
            {
                r = blocks[r].leader;
            }
            while (a != r)
            {
                a = std::exchange(blocks[a].leader, r);
            }
            return r;
        }
        int find(int x)
        {
            int last = -1;
            for (;;)
            {
                int a = owner[x];
                unsigned bits = path[x] & blocks[a].live;
                if (bits)
                {
                    return vertices[blocks[a].start + std::bit_width(bits) - 1];
                }
                if (blocks[a].count == width)
                {
                    int r = leader(a), top = blocks[r].top;
                    if (last >= 0)
                    {
                        if (blocks[r].size < blocks[last].size)
                        {
                            std::swap(r, last);
                        }
                        blocks[last].leader = r;
                        blocks[r].size += blocks[last].size;
                        blocks[r].top = top;
                    }
                    last = r;
                    a = top;
                }
                x = blocks[a].up;
            }
        }
        void join(int x, int)
        {
            blocks[owner[x]].live &= ~(1u << index[x]);
        }
    };
    int n, ports;
    std::vector<int> mate, group, head, next, incident;
    Forest tree;
    std::vector<int> outer, root, origin, mark;
    std::vector<Edge> link;
    struct Event
    {
        int x, y, next;
    };
    std::vector<Event> events;
    std::vector<int> bucket, first, least, joined;
    struct Merge
    {
        int x, parent, time;
        Edge bridge;
    };
    std::vector<Merge> history;

    void schedule(int t, int x, int y)
    {
        // 増加路は単純で長さ2t-1。
        if (t > (n + 1) / 2)
        {
            return;
        }
        events.push_back({x, y, bucket[t]});
        bucket[t] = int(events.size()) - 1;
    }
    void meet(int x, int y)
    {
        schedule((outer[x] + outer[y]) / 2 + 1, x, y);
    }
    // 時刻tで外頂点の双対値は1+a-t。相手が未訪問ならa+2でタイトになる。
    // leastは現在の最小a、firstは未訪問側を走査した頂点。昇格直後にはa>tもある。
    void expose(int x, int a, int r)
    {
        outer[x] = a;
        root[x] = r;
        if constexpr (Unit)
        {
            for (int i = head[x]; i < head[x + 1]; ++i)
            {
                int y = next[i];
                if (outer[y] >= 0)
                {
                    meet(x, y);
                }
                else if (root[y] < 0)
                {
                    schedule(a + 2, x, y);
                }
            }
        }
        else
        {
            int g = group[x], y = least[g ^ 1];
            if (least[g] < 0 || Edge{a, x} < Edge{outer[least[g]], least[g]})
            {
                least[g] = x;
            }
            if (y >= 0)
            {
                meet(x, y);
            }
            if (first[group[x]] < 0)
            {
                schedule(a, x, -1);
            }
            if (x < ports && mate[x] != (x ^ 1))
            {
                if (outer[x ^ 1] >= 0)
                {
                    meet(x, x ^ 1);
                }
                else if (root[x ^ 1] < 0)
                {
                    schedule(a + 2, x, x ^ 1);
                }
            }
        }
    }
    int base(int x)
    {
        return tree.find(origin[x]);
    }
    int up(int x)
    {
        return base(link[x].second);
    }
    int common(int x, int y, int stamp)
    {
        for (;;)
        {
            if (x >= 0)
            {
                if (mark[x] == stamp)
                {
                    return x;
                }
                mark[x] = stamp;
                x = mate[x] < 0 ? -1 : up(x);
            }
            std::swap(x, y);
        }
    }
    void absorb(int x, int y, int b, int t)
    {
        Edge bridge{x, y};
        while (base(x) != b)
        {
            int w = base(x), v = mate[w], p = up(w);
            history.push_back({w, p, t, bridge});
            tree.join(w, p);
            origin[v] = w;
            expose(v, 2 * t - outer[w], root[w]);
            x = link[w].second;
        }
    }
    int shortest()
    {
        for (int x = 0; x < n; ++x)
        {
            if (mate[x] < 0)
            {
                tree.add(x, -1);
                expose(x, 0, x);
            }
        }
        for (int t = 0; t <= (n + 1) / 2; ++t)
        {
            while (bucket[t] >= 0)
            {
                int id = bucket[t];
                auto [x, y, rest] = events[id];
                bucket[t] = rest;
                if (y < 0)
                {
                    int g = group[x];
                    if (first[g] >= 0)
                    {
                        continue;
                    }
                    first[g] = x;
                    for (int z = head[g ^ 1]; z >= 0; z = incident[z])
                    {
                        if (root[z] < 0)
                        {
                            schedule(t + 2, x, z);
                        }
                    }
                }
                else if (root[y] < 0)
                {
                    int w = mate[y];
                    root[y] = root[x];
                    link[w] = {y, x};
                    tree.add(w, base(x));
                    expose(w, t, root[x]);
                }
                else if (outer[y] >= 0 && (outer[x] + outer[y]) / 2 + 1 == t)
                {
                    if (root[x] != root[y])
                    {
                        return t;
                    }
                    // 初回の接触で両側の最小値が確定。両中心からの辺を予約する。
                    if constexpr (!Unit)
                    {
                        int k = group[x] / 2;
                        if (group[x] == (group[y] ^ 1) && !joined[k])
                        {
                            joined[k] = 1;
                            for (int g : {2 * k, 2 * k + 1})
                            {
                                for (int z = head[g]; z >= 0; z = incident[z])
                                {
                                    if (outer[z] >= 0)
                                    {
                                        meet(z, least[g ^ 1]);
                                    }
                                }
                            }
                        }
                    }
                    if (base(x) == base(y))
                    {
                        continue;
                    }
                    int b = common(base(x), base(y), id);
                    absorb(x, y, b, t);
                    absorb(y, x, b, t);
                }
            }
        }
        return -1;
    }
    // 正の双対値を持つ花を1点にまとめ、タイトな完全二部接続を組に分ける。
    std::vector<int> rep, member, sibling, side, unseen, ready, below;
    void tight(int t)
    {
        rep.resize(n);
        std::iota(rep.begin(), rep.end(), 0);
        for (auto it = history.rbegin(); it != history.rend(); ++it)
        {
            if (it->time < t)
            {
                rep[it->x] = rep[mate[it->x]] = rep[it->parent];
                link[mate[it->x]] = it->bridge;
            }
        }
        member.assign(n, -1);
        sibling.resize(n);
        auto &label = root;
        std::vector<int> chain, by;
        if constexpr (!Unit)
        {
            chain.resize(n);
            by.assign(2 * t + 3, -1);
        }
        for (int x = 0; x < n; ++x)
        {
            sibling[x] = member[rep[x]];
            member[rep[x]] = x;
            // 最終時刻と同時のgrowには未処理の辺もある。未訪問の双対値も残す。
            label[x] = root[x] < 0 ? 0 : outer[x] >= 0 ? outer[x] - t
                                                       : t - outer[mate[x]];
            if constexpr (Unit)
            {
                continue;
            }
            int k = t + 2 + ((group[x] & 1) ? -2 - label[x] : label[x]);
            chain[x] = by[k];
            by[k] = x;
        }
        if constexpr (Unit)
        {
            std::copy_n(head.begin(), n, first.begin());
        }
        else
        {
            side.resize(n);
            below.resize(n);
            for (auto &h : by)
            {
                for (int x = h; x >= 0; x = chain[x])
                {
                    int g = group[x] & ~1;
                    if (first[g] < 0)
                    {
                        first[g] = int(unseen.size());
                        unseen.insert(unseen.end(), 2, -1);
                    }
                    int s = first[g] + (group[x] & 1);
                    side[x] = s;
                    next[x] = unseen[s];
                    unseen[s] = x;
                }
                for (int x = h; x >= 0; x = chain[x])
                {
                    first[group[x] & ~1] = -1;
                }
            }
            ready.assign(unseen.size(), -1);
            for (int x = 0; x < ports; ++x)
            {
                first[x] = (label[x] + label[x ^ 1] == -2) ? (x ^ 1) : -1;
            }
        }
    }
    std::vector<int> stack;
    int stamp = 0;
    void visit(int x, int p)
    {
        tree.add(x, p);
        outer[x] = ++stamp;
        stack.push_back(member[x]);
    }
    // 枠との交互路を伸ばす。後から外頂点になった子孫との辺でのみ縮約する。
    int candidate(int y, int b)
    {
        return outer[rep[y]] <= 0 || outer[base(rep[y])] > outer[b] ? y : -1;
    }
    int target(int x, int b)
    {
        if constexpr (Unit)
        {
            // 各頂点の隣接列を一度だけ走査する。rootはここでは双対値から1を引いた値。
            while (first[x] < head[x + 1])
            {
                int y = next[first[x]++];
                if (root[x] + root[y] == -2 && candidate(y, b) >= 0)
                {
                    return y;
                }
            }
            return -1;
        }
        if (x < ports && first[x] >= 0)
        {
            int y = std::exchange(first[x], -1);
            if (candidate(y, b) >= 0)
            {
                return y;
            }
        }
        int s = side[x] ^ 1;
        while (unseen[s] >= 0)
        {
            int y = unseen[s];
            unseen[s] = next[y];
            if (!outer[rep[y]])
            {
                return y;
            }
        }
        // 完了した外頂点を新しい順に調べる。同じ花の候補は一つ残す。
        int &h = ready[s];
        int keep = -1;
        while (h >= 0 && base(rep[h]) == b)
        {
            keep = h;
            h = below[h];
        }
        int y = h;
        if (keep >= 0)
        {
            below[keep] = h;
            h = keep;
        }
        return y < 0 ? -1 : candidate(y, b);
    }
    // link[u]=(v,p) は u→mate[u]、vからmate[u]までの偶路の逆向き、
    // v→p、pから終点までの偶路を表す。全て展開してから対応を書き換える。
    std::vector<Edge> todo, pairs;
    void flip(int x, int y)
    {
        todo = {{x, -1}, {y, -1}};
        pairs = {{x, y}};
        while (!todo.empty())
        {
            auto [u, end] = todo.back();
            todo.pop_back();
            if (u == end || mate[u] < 0)
            {
                continue;
            }
            auto [v, p] = link[u];
            pairs.emplace_back(v, p);
            todo.emplace_back(v, mate[u]);
            todo.emplace_back(p, end);
        }
        for (auto [u, v] : pairs)
        {
            mate[u] = v;
            mate[v] = u;
        }
    }
    bool dfs(int f)
    {
        stack.clear();
        visit(f, -1);
        while (!stack.empty())
        {
            int x = stack.back();
            if (x < 0)
            {
                stack.pop_back();
                continue;
            }
            int b = base(rep[x]), y = target(x, b);
            if (y < 0)
            {
                stack.back() = sibling[x];
                if constexpr (!Unit)
                {
                    below[x] = ready[side[x]];
                    ready[side[x]] = x;
                }
                continue;
            }
            int v = rep[y];
            if (!outer[v])
            {
                if (mate[v] < 0)
                {
                    outer[v] = -1;
                    flip(x, y);
                    return true;
                }
                int w = mate[v];
                outer[v] = -1;
                link[w] = {y, x};
                visit(w, b);
            }
            else if (outer[v] > 0)
            {
                for (int w = base(v); w != b;)
                {
                    int z = mate[w], p = base(rep[link[w].second]);
                    tree.join(w, p);
                    origin[z] = w;
                    outer[z] = ++stamp;
                    link[z] = {y, x};
                    stack.push_back(member[z]);
                    w = p;
                }
            }
        }
        return false;
    }

    // 連結成分ごとに未対応点が高々 1 個なら、どの成分でも本数の上界に達した。
    bool complete()
    {
        std::fill(mark.begin(), mark.end(), 0);
        for (int start = 0; start < n; ++start)
        {
            if (mate[start] >= 0) continue;
            mark[start] = 1;
            stack.push_back(start);
            while (!stack.empty())
            {
                int u = stack.back();
                stack.pop_back();
                for (int i = head[u]; i < head[u + 1]; ++i)
                {
                    int v = next[i];
                    if (!mark[v])
                    {
                        if (mate[v] < 0) return false;
                        mark[v] = 1;
                        stack.push_back(v);
                    }
                }
            }
        }
        return true;
    }

    // 縮約を省いた深さ優先探索。失敗しても最大とは判定しない。
    // 外点が探索中なら -2、隣接列を使い切ったら -3。再利用する点も先の続きから読む。
    int sweep(int missing)
    {
        std::copy_n(head.begin(), n, outer.begin());
        std::fill(mark.begin(), mark.end(), 0);
        for (int start = 0; start < n; ++start)
        {
            if (mate[start] >= 0) continue;
            int x = start;
            origin[x] = -1;
            mark[x] = -2;
            while (x >= 0)
            {
                if (outer[x] == head[x + 1])
                {
                    mark[x] = -3;
                    x = origin[x];
                    continue;
                }
                int y = next[outer[x]++];
                if (mark[y] == -2) continue;
                int z = mate[y];
                if (z < 0)
                {
                    while (x >= 0)
                    {
                        mark[x] = mark[y] = 0;
                        int old = mate[x];
                        mate[x] = y;
                        mate[y] = x;
                        y = old;
                        x = origin[x];
                    }
                    if (--missing == 0) return 0;
                    break;
                }
                if (!mark[z])
                {
                    origin[z] = x;
                    mark[z] = -2;
                    x = z;
                }
            }
        }
        return missing;
    }

    // 異なる木の外点 x, y を結んでから、それぞれの根まで交互路を反転する。
    void exchange(int x, int y)
    {
        for (;;)
        {
            int z = mate[x];
            mate[x] = y;
            if (z < 0) break;
            x = origin[x];
            mate[z] = x;
            y = z;
        }
    }
    // 各外点に根の番号、内点に -2 を付ける。使用済みの木は再探索しない。
    // 外点同士の辺が全くなければ、どの交互路も別の未対応点に達しない。
    int forest(int missing)
    {
        stack.clear();
        std::fill(mark.begin(), mark.end(), -1);
        for (int x = 0; x < n; ++x)
        {
            if (mate[x] < 0)
            {
                stack.push_back(x);
                mark[x] = x;
            }
        }
        bool exact = true;
        for (int j = 0; j < int(stack.size()); ++j)
        {
            const int x = stack[j], r = mark[x];
            if (mate[r] >= 0) continue;
            for (int i = head[x]; i < head[x + 1]; ++i)
            {
                const int y = next[i], a = mark[y];
                if (a == -1)
                {
                    int z = mate[y];
                    mark[y] = -2;
                    mark[z] = r;
                    origin[z] = x;
                    stack.push_back(z);
                }
                else if (a >= 0)
                {
                    exact = false;
                    if (a == r || mate[a] >= 0) continue;
                    exchange(x, y);
                    exchange(y, x);
                    if (!--missing) return 0;
                    break;
                }
            }
        }
        return exact ? 0 : missing;
    }

    int improve(int missing)
    {
        if (complete()) return 0;
        for (int round = 1;; ++round)
        {
            const int previous = missing;
            missing = forest(missing);
            if (!missing) return 0;
            if (previous == missing || round * round > n) break;
        }
        // 1回で不足の4分の1より多く減る間だけ続ける。以後は花を縮約する。
        for (;;)
        {
            const int previous = missing;
            missing = sweep(missing);
            if (!missing || previous - missing <= previous / 4) break;
        }
        return missing;
    }

public:
    // 葉から対応を確定し、初めて葉が尽きた時点で最適解の本数を上から抑える。
    // 以降はその時点で次数が3以下の頂点を先に使い、残次数が小さい隣と組にする。
    static int peel(const std::vector<int> &offsets, const std::vector<int> &neighbors,
                    std::vector<int> &mate, int greedy)
    {
        const int n = int(mate.size());
        std::vector<int> degree(n), leaves, low;
        for (int u = 0; u < n; ++u)
        {
            degree[u] = offsets[u + 1] - offsets[u];
            if (degree[u] == 1)
            {
                leaves.push_back(u);
            }
        }
        int rest = n, total = 0, upper = -1, cursor = 0;
        std::vector<int> candidate(n, -1);
        auto erase = [&](int u)
        {
            for (int i = offsets[u]; i < offsets[u + 1]; ++i)
            {
                int v = neighbors[i];
                if (!degree[v])
                {
                    continue;
                }
                int d = --degree[v];
                if (!d)
                {
                    --rest;
                }
                else if (d == 1)
                {
                    leaves.push_back(v);
                }
            }
        };
        // 次数2の隣り合う2頂点が残りの隣も共有すれば、その間の辺を採ってよい。
        // 外側の頂点に結べるのは一方だけなので、交換しても本数は減らない。
        if (leaves.empty())
        {
            for (int u = 0; u < n; ++u)
            {
                if (degree[u] != 2 || offsets[u + 1] - offsets[u] != 2)
                {
                    continue;
                }
                for (int k = 0; k < 2; ++k)
                {
                    int v = neighbors[offsets[u] + k];
                    if (v < u || degree[v] != 2 || offsets[v + 1] - offsets[v] != 2)
                    {
                        continue;
                    }
                    int w = neighbors[offsets[u] + 1 - k];
                    int x = neighbors[offsets[v]], y = neighbors[offsets[v] + 1];
                    if (w == v || (x == u ? y : x) != w)
                    {
                        continue;
                    }
                    candidate[u] = v;
                    candidate[v] = u;
                    ++total;
                    degree[u] = degree[v] = 0;
                    rest -= 2;
                    degree[w] -= 2;
                    if (!degree[w])
                    {
                        --rest;
                    }
                    else if (degree[w] == 1)
                    {
                        leaves.push_back(w);
                    }
                    break;
                }
            }
        }
        while (rest)
        {
            int u;
            if (!leaves.empty())
            {
                u = leaves.back();
                leaves.pop_back();
            }
            else
            {
                if (upper < 0)
                {
                    upper = total + rest / 2;
                    // 大部分が確定したら候補の列挙を打ち切り、残った頂点を隣と組ませる。
                    if (total > 2 * rest)
                    {
                        for (int v = 0; v < n; ++v)
                        {
                            if (!degree[v]) continue;
                            for (int k = offsets[v]; k < offsets[v + 1]; ++k)
                            {
                                const int w = neighbors[k];
                                if (!degree[w]) continue;
                                candidate[v] = w;
                                candidate[w] = v;
                                ++total;
                                degree[v] = degree[w] = 0;
                                break;
                            }
                        }
                        break;
                    }
                    if (upper - greedy > rest / 32)
                    {
                        // 平均次数を超える頂点と、残った辺の小さい側の端点を頂点被覆とする。
                        // 被覆の大きさが残り頂点の半数に達したら数える必要はない。
                        int arcs = 0;
                        for (int d : degree) arcs += d;
                        int threshold = arcs / rest, cover = 0;
                        for (int v = 0; v < n && cover < rest / 2; ++v)
                        {
                            if (!degree[v]) continue;
                            if (degree[v] > threshold)
                            {
                                ++cover;
                                continue;
                            }
                            for (int k = offsets[v]; k < offsets[v + 1]; ++k)
                            {
                                const int w = neighbors[k];
                                if (w > v && degree[w] && degree[w] <= threshold)
                                {
                                    ++cover;
                                    break;
                                }
                            }
                        }
                        upper = std::min(upper, total + cover);
                    }

                    // 簡約がほとんど進まず、初期解も上界に近ければ作り直さない。
                    if (upper == greedy || total + upper - greedy <= rest / 32)
                    {
                        break;
                    }
                    for (int v = 0; v < n; ++v)
                    {
                        if (degree[v] && degree[v] <= 3)
                        {
                            low.push_back(v);
                        }
                    }
                }
                if (low.empty())
                {
                    while (!degree[cursor])
                    {
                        ++cursor;
                    }
                    u = cursor++;
                }
                else
                {
                    u = low.back();
                    low.pop_back();
                }
            }
            if (!degree[u])
            {
                continue;
            }
            int i = offsets[u];
            while (!degree[neighbors[i]])
            {
                ++i;
            }
            int v = neighbors[i];
            if (degree[u] > 1)
            {
                while (++i < offsets[u + 1])
                {
                    int w = neighbors[i];
                    if (degree[w] && degree[w] < degree[v]) v = w;
                }
            }
            candidate[u] = v;
            candidate[v] = u;
            ++total;
            rest -= 2;
            bool leaf = degree[u] == 1;
            degree[u] = degree[v] = 0;
            if (!leaf)
            {
                erase(u);
            }
            erase(v);
        }
        if (total > greedy)
        {
            mate.swap(candidate);
        }
        return upper < 0 ? 0 : upper - std::max(total, greedy);
    }
    GabowBMatching(int count, int ends, std::vector<int> groups, std::vector<int> matching, int sides, std::vector<int> adjacency = {})
        : n(count), ports(ends), mate(std::move(matching)), group(std::move(groups)),
          head(std::move(adjacency)), tree(n), outer(n), origin(n), mark(n), first(std::max(ends, sides))
    {
        if constexpr (Unit)
        {
            next = std::move(group);
            // 辺の両向きの予約に備える。密グラフでの先取りは頂点数に比例する範囲に抑える。
            events.reserve(std::min(next.size(), std::size_t(n) * 4));
        }
        else
        {
            head.assign(sides, -1);
            incident.resize(n);
            for (int x = 0; x < n; ++x)
            {
                incident[x] = head[group[x]];
                head[group[x]] = x;
            }
            next.resize(n);
        }
    }
private:
    // 最短増加路に限る通常の段階と、全辺を使う補助探索で同じ縮約・反転を使う。
    int pack(int missing)
    {
        tree.clear();
        stamp = 0;
        std::fill(outer.begin(), outer.end(), 0);
        std::iota(origin.begin(), origin.end(), 0);
        for (int x = ports; x < n; ++x)
        {
            if (mate[x] < 0)
            {
                if (dfs(x) && --missing == 0)
                {
                    return 0;
                }
            }
        }
        return missing;
    }
    // 双対値による絞り込みを外し、各頂点を1点の花として始める。
    // 取りこぼしがあれば次の shortest で最短増加路を改めて求める。
    int widen(int missing)
    {
        rep.resize(n);
        std::iota(rep.begin(), rep.end(), 0);
        member = rep;
        sibling.assign(n, -1);
        if constexpr (Unit)
        {
            root.assign(n, -1);
            std::copy_n(head.begin(), n, first.begin());
        }
        else
        {
            unseen = head;
            ready.assign(head.size(), -1);
            below.resize(n);
            next = incident;
            side = group;
            for (int x = 0; x < ports; ++x)
            {
                first[x] = x ^ 1;
            }
        }
        return pack(missing);
    }
public:
    std::vector<int> solve(int missing)
    {
        if constexpr (Unit)
        {
            missing = improve(missing);
            if (missing)
            {
                link.resize(n);
                missing = widen(missing);
            }
            if (!missing) return std::move(mate);
        }
        bool broadened = Unit;
        for (;;)
        {
            root.resize(n);
            link.resize(n);
            bucket.resize(n + 1);
            tree.clear();
            events.clear();
            history.clear();
            unseen.clear();

            std::fill(bucket.begin(), bucket.end(), -1);
            std::fill(mark.begin(), mark.end(), -1);
            std::fill(root.begin(), root.end(), -1);
            std::fill(outer.begin(), outer.end(), -1);
            std::iota(origin.begin(), origin.end(), 0);
            if constexpr (!Unit)
            {
                std::fill_n(first.begin(), head.size(), -1);
                least.assign(head.size(), -1);
                joined.assign(head.size() / 2, 0);
            }
            const int previous = missing;
            int t = shortest();
            if (t < 0)
            {
                return std::move(mate);
            }
            if constexpr (!Unit)
            {
                std::fill_n(first.begin(), head.size(), -1);
            }
            tight(t);
            missing = pack(missing);
            if (!missing) return std::move(mate);
            // 一度だけ、最短路が少ない段階で長い増加路もまとめて探す。
            if (!broadened && previous > 8 && previous - missing <= previous / 16)
            {
                broadened = true;
                for (;;)
                {
                    const int prev = missing;
                    missing = widen(missing);
                    if (!missing) return std::move(mate);
                    if (prev - missing <= prev / 4) break;
                }
            }
        }
    }
};

// 元のグラフ上で、空きのある頂点から交互路を一斉に伸ばす。
// 1頂点には最初に来た木しか入れないので、異なる木の間を結ぶと単純路になる。
template <class Vertex, class State, class Usable>
void extend_b_matching(const std::vector<Vertex> &vertices, std::vector<State> &state,
                       std::span<const std::pair<int, int>> edges, Usable usable, int m,
                       std::vector<unsigned char> &chosen, int &count, int &upper)
{
    struct Arc
    {
        int to, id;
    };
    const int groups = int(state.size());
    std::vector<Arc> arcs(2 * m);
    std::vector<int> start(groups + 1);
    int sum = 0;
    for (const auto &v : vertices)
    {
        if (v.degree) start[v.spare_or_id] = (sum += v.degree);
    }
    start.back() = sum;
    for (int i = 0; i < int(edges.size()); ++i)
    {
        auto [u, v] = edges[i];
        if (!usable(u, v)) continue;
        const int x = vertices[u].spare_or_id, y = vertices[v].spare_or_id;
        arcs[--start[x]] = {y, i};
        arcs[--start[y]] = {x, i};
    }

    // label は 2 * 根 + 深さの偶奇。偶数なら未採用辺、奇数なら採用辺をたどる。
    struct Node
    {
        int label, parent, edge;
    };
    std::vector<Node> visit(groups);
    std::vector<int> queue;
    std::vector<unsigned char> joined(groups);
    auto flip_branch = [&](int x)
    {
        while (visit[x].parent >= 0)
        {
            chosen[visit[x].edge] ^= 1;
            x = visit[x].parent;
        }
        --state[x].spare;
        joined[x] = 1;
    };
    for (int round = 1; count < upper; ++round)
    {
        queue.clear();
        std::fill(joined.begin(), joined.end(), 0);
        for (int x = 0; x < groups; ++x)
        {
            visit[x].label = -1;
            if (state[x].spare)
            {
                visit[x] = {2 * x, -1, -1};
                queue.push_back(x);
            }
        }
        const int initial = count;
        bool closed = true;
        for (int h = 0; h < int(queue.size()); ++h)
        {
            const int x = queue[h], label = visit[x].label, r = label / 2;
            if (joined[r]) continue;
            for (int i = start[x]; i < start[x + 1]; ++i)
            {
                auto [y, id] = arcs[i];
                if (chosen[id] != (label & 1)) continue;
                const int other = visit[y].label;
                if (other < 0)
                {
                    visit[y] = {label ^ 1, x, id};
                    queue.push_back(y);
                }
                else if ((other & 1) == (label & 1))
                {
                    closed = false;
                    const int s = other / 2;
                    if (s == r || joined[s]) continue;
                    flip_branch(x);
                    flip_branch(y);
                    chosen[id] ^= 1;
                    ++count;
                    break;
                }
            }
        }
        // 同じ偶奇の点に進めなければ、任意の交互歩道はラベルの偶奇に従う。
        // 空きのある点はすべて偶数なので、空き同士を結ぶ奇数長の増加路はない。
        if (closed)
        {
            upper = count;
            break;
        }
        if (initial == count || round * round > groups) break;
    }
}
}
inline std::vector<std::size_t> general_b_matching(std::span<const int> limits,
                                                   std::span<const std::pair<int, int>> edges)
{
    // 1辺あたり高々4頂点。イベント列とブロックの添字にも余裕を残す。
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::check_b_matching_size(edges.size());
#ifndef SKIP_RUNTIME_CHECKS
    for (int b : limits)
    {
        if (b < 0) throw std::invalid_argument("general_b_matching limit");
    }
#endif
    if (edges.empty()) return {};
    struct Vertex
    {
        int degree, spare_or_id;
    };
    // 最初は spare_or_id に残り枠を入れる。上限 0 は -1 とし、満杯になった点と区別する。
    std::vector<Vertex> vertices(limits.size());
    std::uint64_t total = 0;
    for (std::size_t i = 0; i < limits.size(); ++i)
    {
        const int b = limits[i];
        total += b;
        vertices[i].spare_or_id = b ? b : -1;
    }
    std::vector<std::size_t> ans;
    // 総枠数は予約の目安にだけ使う。採用できる辺数の上界は実際の次数で絞る。
    ans.reserve(std::size_t(std::min<std::uint64_t>(total / 2, edges.size())));
    int m = 0;
    auto usable = [&](int u, int v) -> bool
    {
        // 端点検査後なので、両端の上限を分岐なしで調べられる。
        return (u != v) & (limits[u] != 0) & (limits[v] != 0);
    };
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        auto [u, v] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (std::size_t(u) >= limits.size() || std::size_t(v) >= limits.size())
        {
            throw std::out_of_range("general_b_matching vertex");
        }
#endif
        auto &a = vertices[u];
        auto &b = vertices[v];
        if ((u == v) | ((a.spare_or_id | b.spare_or_id) < 0)) continue;
        ++a.degree;
        ++b.degree;
        ++m;
        if (a.spare_or_id && b.spare_or_id)
        {
            --a.spare_or_id;
            --b.spare_or_id;
            ans.push_back(i);
        }
    }
    int nodes = 2 * m, groups = 0, upper = m;
    for (std::size_t i = 0; i < limits.size(); ++i)
    {
        auto &a = vertices[i];
        if (!a.degree) continue;
        int cap = std::min(a.degree, limits[i]);
        upper = std::min(upper, m - a.degree + cap);
        ++groups;
        nodes += cap;
    }
    upper = std::min(upper, nodes / 2 - m);
    if (int(ans.size()) == upper)
    {
        return ans;
    }
    // 各有効頂点の枠が一つなら、元の辺がそのまま枠間の接続になる。
    // 孤立点を除いた番号に詰めることで、各段階の処理量を辺数に比例させる。
    if (nodes - 2 * m == groups)
    {
        // 密で上界まであと少しなら隣接表を用意する前に長さ3の交換を試す。
        // 入力辺を既に全て調べたので、自己辺・上限0の点が混じる場合も判別できる。
        if (m / 32 >= groups && std::size_t(m) == edges.size() &&
            upper - int(ans.size()) <= 1 + groups / 32)
        {
            struct Choice { int selected = -1, offer = -1; };
            std::vector<Choice> at(limits.size());
            for (auto i : ans)
            {
                auto [x, y] = edges[i];
                at[x].selected = at[y].selected = int(i);
            }
            auto other = [&](int i, int v)
            {
                auto [a, b] = edges[i];
                return v == a ? b : a;
            };
            int count = int(ans.size());
            for (int i = 0; i < m / 4; ++i)
            {
                auto [x, y] = edges[i];
                if (at[x].selected >= 0) std::swap(x, y);
                if (at[x].selected >= 0) continue;
                // 貪欲解で x は空きなので y に相手 t がいる。yt を xy と tz に替える。
                const int t = other(at[y].selected, y);
                const int j = at[t].offer;
                const int z = j < 0 ? x : other(j, t);
                if (z == x || at[z].selected >= 0)
                {
                    at[y].offer = i;
                    continue;
                }
                at[t].selected = at[z].selected = j;
                at[x].selected = at[y].selected = i;
                if (++count == upper)
                {
                    ans.clear();
                    for (int k = 0; k < m; ++k)
                        if (at[edges[k].first].selected == k) ans.push_back(k);
                    return ans;
                }
            }
        }
        std::vector<int> offsets(groups + 1), neighbors(2 * m), mate(groups, -1);
        const bool direct = std::size_t(groups) == limits.size() && std::size_t(m) == edges.size();
        int small = 0, id = 0;
        for (auto &a : vertices)
        {
            if (a.degree)
            {
                small += a.degree <= 2;
                a.spare_or_id = id;
                offsets[id++] = a.degree;
            }
        }
        std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
        // 全頂点が有効なら圧縮前後の番号が一致する。
        if (direct)
        {
            for (auto [u, v] : edges)
            {
                neighbors[--offsets[u]] = v;
                neighbors[--offsets[v]] = u;
            }
            for (auto i : ans)
            {
                auto [u, v] = edges[i];
                mate[u] = v;
                mate[v] = u;
            }
        }
        else
        {
            for (auto [u, v] : edges)
            {
                if (usable(u, v))
                {
                    int x = vertices[u].spare_or_id, y = vertices[v].spare_or_id;
                    neighbors[--offsets[x]] = y;
                    neighbors[--offsets[y]] = x;
                }
            }
            for (auto i : ans)
            {
                auto [u, v] = edges[i];
                int x = vertices[u].spare_or_id, y = vertices[v].spare_or_id;
                mate[x] = y;
                mate[y] = x;
            }
        }
        int missing = upper - int(ans.size());
        if (small > groups / 32 || missing > groups / 12)
        {
            missing = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GabowBMatching<true>::peel(
                offsets, neighbors, mate, int(ans.size()));
        }
        if (missing)
        {
            mate = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GabowBMatching<true>(groups, 0, std::move(neighbors), std::move(mate), groups, std::move(offsets)).solve(missing);
        }
        ans.clear();
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            auto [u, v] = edges[i];
            if (!direct)
            {
                if (!usable(u, v))
                {
                    continue;
                }
                u = vertices[u].spare_or_id;
                v = vertices[v].spare_or_id;
            }
            if (mate[u] == v)
            {
                ans.push_back(i);
                mate[u] = mate[v] = -1;
            }
        }
        return ans;
    }
    // 残りの辺を全て選べる頂点では、相手側に空きがあればその辺を確定できる。
    {
        std::vector<int> pending;
        int loose = 0;
        for (std::size_t v = 0; v < vertices.size(); ++v)
        {
            if (vertices[v].degree && vertices[v].degree <= limits[v])
            {
                pending.push_back(static_cast<int>(v));
                loose += vertices[v].degree;
            }
        }
        if (!pending.empty())
        {
            std::vector<int> remaining(limits.begin(), limits.end());
            // 片側に十分な枠がある辺だけで上界を達成できそうなら、隣接表を組む前に試す。
            if (loose >= upper)
            {
                ans.clear();
                for (std::size_t i = 0; i < edges.size(); ++i)
                {
                    auto [u, v] = edges[i];
                    if (!remaining[u] || !remaining[v] || u == v) continue;
                    if (vertices[u].degree > limits[u] && vertices[v].degree > limits[v]) continue;
                    --remaining[u];
                    --remaining[v];
                    ans.push_back(i);
                }
                if (int(ans.size()) == upper) return ans;
                std::copy(limits.begin(), limits.end(), remaining.begin());
            }
            // 選択された辺では残次数と空きが同時に減る。捨てる辺だけ次数から引き、
            // 元の上限に達したときに一度だけ積む。
            for (auto &v : vertices) v.spare_or_id = -1;
            auto next = std::make_unique_for_overwrite<int[]>(2 * edges.size());
            for (int i = 0; i < int(edges.size()); ++i)
            {
                auto [u, v] = edges[i];
                if (!usable(u, v))
                {
                    continue;
                }
                next[2 * i] = std::exchange(vertices[u].spare_or_id, 2 * i);
                next[2 * i + 1] = std::exchange(vertices[v].spare_or_id, 2 * i + 1);
            }
            std::vector<unsigned char> take(edges.size());
            int left = m;
            while (!pending.empty())
            {
                int u = pending.back();
                pending.pop_back();
                for (int a = vertices[u].spare_or_id; a >= 0; a = next[a])
                {
                    auto [x, y] = edges[a / 2];
                    int v = x == u ? y : x;
                    if (vertices[v].spare_or_id < 0)
                    {
                        continue;
                    }
                    --left;
                    if (remaining[u] && remaining[v])
                    {
                        take[a / 2] = 1;
                        --remaining[u];
                        if (--remaining[v] == 0)
                        {
                            pending.push_back(v);
                        }
                    }
                    else if (remaining[v] && --vertices[v].degree == limits[v])
                    {
                        pending.push_back(v);
                    }
                }
                vertices[u].spare_or_id = -1;
                remaining[u] = 0;
            }
            // 残った各頂点は 0 < 空き < 残次数。再帰先ではこの簡約は起きない。
            ans.clear();
            if (!left)
            {
                for (std::size_t i = 0; i < edges.size(); ++i)
                    if (take[i]) ans.push_back(i);
                return ans;
            }
            std::vector<std::pair<int, int>> core;
            core.reserve(left);
            for (auto [u, v] : edges)
            {
                if (u != v && remaining[u] && remaining[v])
                {
                    core.emplace_back(u, v);
                }
            }
            // left は未処理の辺数。両端に枠が残った辺だけを再び解く。
            const auto ids = general_b_matching(remaining, core);
            std::size_t pos = 0, at = 0;
            for (std::size_t i = 0; i < edges.size(); ++i)
            {
                auto [u, v] = edges[i];
                if (take[i])
                {
                    ans.push_back(i);
                }
                else if (u != v && remaining[u] && remaining[v])
                {
                    if (pos < ids.size() && ids[pos] == at)
                    {
                        ans.push_back(i);
                        ++pos;
                    }
                    ++at;
                }
            }
            return ans;
        }
    }
    {
        // 貪欲解の未採用辺は少なくとも一端が満杯。空きのある端へ向けて登録する。
        struct State
        {
            int head = -1, spare = 0;
        };
        // 短い交換では元の頂点番号を使う。空き枠を読むたびに番号を引き直す必要がない。
        std::vector<int> head(vertices.size(), -1);
        std::vector<unsigned char> chosen(edges.size());
        for (auto i : ans)
        {
            chosen[i] = 1;
        }
        // 両端とも満杯の未選択辺だけを長さ5の候補の中央に置く。
        std::vector<int> middle;
        middle.reserve(m - ans.size());
        auto next = std::make_unique_for_overwrite<int[]>(edges.size());
        for (int i = 0; i < int(edges.size()); ++i)
        {
            if (chosen[i]) continue;
            auto [u, v] = edges[i];
            if (!usable(u, v))
            {
                continue;
            }
            auto &a = vertices[u], &b = vertices[v];
            if (a.spare_or_id || b.spare_or_id)
            {
                next[i] = std::exchange(head[a.spare_or_id ? v : u], i);
            }
            else
            {
                middle.push_back(i);
            }
        }
        // 空きは減るだけなので、使えなくなった候補は一度取り除けばよい。
        auto candidate = [&](int u)
        {
            int &h = head[u];
            while (h >= 0)
            {
                auto [a, b] = edges[h];
                int x = a == u ? b : a;
                if (vertices[x].spare_or_id)
                {
                    return x;
                }
                h = next[h];
            }
            return -1;
        };
        int count = int(ans.size());
        for (auto i : ans)
        {
            auto [u, v] = edges[i];
            int x = candidate(u);
            if (x < 0)
            {
                continue;
            }
            int y = candidate(v);
            if (y < 0 || (x == y && vertices[x].spare_or_id < 2))
            {
                continue;
            }
            --vertices[x].spare_or_id;
            --vertices[y].spare_or_id;
            chosen[i] = 0;
            for (int z : {u, v})
            {
                int &h = head[z];
                chosen[h] = 1;
                h = next[h];
            }
            if (++count == upper) break;
        }
        if (count < upper)
        {
            // 各頂点で1本だけ選び直して空きを作れる場合を覚える。
            std::vector<std::pair<int, int>> offer(vertices.size(), {-1, -1});
            for (auto i : ans)
            {
                if (!chosen[i])
                {
                    continue;
                }
                auto [u, v] = edges[i];
                if (candidate(u) >= 0)
                {
                    offer[v] = {int(i), u};
                }
                if (candidate(v) >= 0)
                {
                    offer[u] = {int(i), v};
                }
            }
            for (int i : middle)
            {
                auto [u, v] = edges[i];
                auto [a, s] = offer[u];
                auto [b, t] = offer[v];
                if (a < 0 || b < 0 || a == b || !chosen[a] || !chosen[b] || s == t)
                {
                    continue;
                }
                int x = candidate(s), y = candidate(t);
                if (x < 0 || y < 0 || (x == y && vertices[x].spare_or_id == 1))
                {
                    continue;
                }
                int &f = head[s], &g = head[t];
                chosen[i] = chosen[f] = chosen[g] = 1;
                chosen[a] = chosen[b] = 0;
                f = next[f];
                g = next[g];
                --vertices[x].spare_or_id;
                --vertices[y].spare_or_id;
                if (++count == upper) break;
            }
        }
        std::vector<State> state;
        if (count < upper)
        {
            // 長い増加路の探索では、各段階が辺数に比例するように孤立点を除く。
            state.resize(groups);
            int id = 0;
            for (std::size_t i = 0; i < vertices.size(); ++i)
            {
                auto &a = vertices[i];
                if (!a.degree) continue;
                state[id].spare = a.spare_or_id;
                a.spare_or_id = id++;
            }
        }
        if (upper - count > groups / 32)
        {
            // 成分をまたいで余った枠は組にできない。連結成分ごとの上界を使う。
            // head は候補の役目を終えたので、ここからは成分内の空きの合計を入れる。
            std::vector<int> parent(groups, -1);
            for (auto &a : state) a.head = a.spare;
            auto root = [&](int x)
            {
                while (parent[x] >= 0)
                {
                    x = parent[x];
                }
                return x;
            };
            for (auto [u, v] : edges)
            {
                if (!usable(u, v))
                {
                    continue;
                }
                int x = root(vertices[u].spare_or_id), y = root(vertices[v].spare_or_id);
                if (x == y)
                {
                    continue;
                }
                if (parent[x] > parent[y])
                {
                    std::swap(x, y);
                }
                parent[x] += parent[y];
                parent[y] = x;
                state[x].head += state[y].head;
            }
            int bound = count;
            for (int v = 0; v < groups; ++v)
            {
                if (parent[v] < 0)
                {
                    bound += state[v].head / 2;
                }
            }
            upper = std::min(upper, bound);
        }
        if (count < upper)
        {
            /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::extend_b_matching(
                vertices, state, edges, usable, m, chosen, count, upper);
        }
        if (count != int(ans.size()))
        {
            // 採用した位置だけ出力カーソルを進める。末尾の採用辺で止まる。
            ans.resize(count);
            std::size_t j = 0;
            for (std::size_t i = 0; j < ans.size(); ++i)
            {
                ans[j] = i;
                j += chosen[i];
            }
        }
        if (count == upper)
        {
            return ans;
        }
    }
    std::vector<int> group(nodes), mate(nodes, -1);
    // 各入力頂点の枠を連続して並べ、degree を次の未使用枠の位置として再利用する。
    int slot = 2 * m;
    for (std::size_t i = 0; i < vertices.size(); ++i)
    {
        auto &a = vertices[i];
        if (!a.degree) continue;
        const int cap = limits[i];
        std::fill_n(group.begin() + slot, cap, 2 * a.spare_or_id + 1);
        a.degree = slot;
        slot += cap;
    }
    int j = 0;
    std::size_t selected = 0;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        auto [u, v] = edges[i];
        if (!usable(u, v))
        {
            continue;
        }
        group[j] = 2 * vertices[u].spare_or_id;
        group[j + 1] = 2 * vertices[v].spare_or_id;
        if (selected < ans.size() && ans[selected] == i)
        {
            ++selected;
            for (int z : {u, v})
            {
                auto &a = vertices[z];
                int s = a.degree++;
                mate[j] = s;
                mate[s] = j++;
            }
        }
        else
        {
            mate[j] = j + 1;
            mate[j + 1] = j;
            j += 2;
        }
    }
    mate = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::GabowBMatching<false>(nodes, 2 * m, std::move(group), std::move(mate), 2 * groups).solve(upper - int(ans.size()));
    ans.clear();
    j = 0;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        if (usable(edges[i].first, edges[i].second))
        {
            if (mate[j] >= 2 * m)
            {
                ans.push_back(i);
            }
            j += 2;
        }
    }
    return ans;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif

int main() {
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::pair<int,int>> edges(m);
    for (auto &[u,v] : edges) verify_in >> u >> v;
    auto ids = general_b_matching(std::vector<int>(n,1), edges);
    verify_out << ids.size() << '\n';
    for (auto i : ids) verify_out << edges[i].first << ' ' << edges[i].second << '\n';
}
