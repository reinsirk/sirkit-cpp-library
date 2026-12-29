#include <algorithm>
#include <bit>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef SIRKIT_CAPPED_RANGE_LIS_DEFINED
#define SIRKIT_CAPPED_RANGE_LIS_DEFINED

namespace detail
{
inline void CheckCappedLisSize(std::size_t n)
{
    if (n > INT_MAX / 4)
    {
        throw std::length_error("CappedRangeLIS: size");
    }
}

template <class T, bool Strict>
struct CappedLisState
{
    using Vec = std::vector<int>;
    using Pair = std::pair<int, int>;
    // pos が先頭のとき、右端が death に達すると長さへの寄与が消える。
    // match は右端 pos で寄与を失う先頭の位置。なければ 0 とする。
    struct Cell
    {
        int pos, death, match;
    };
    using Cells = std::vector<Cell>;
    // 両向きの区間極値を持つ。位置は1..n、番兵は0とn+1。
    struct Index
    {
        static constexpr int kBlock = 32;
        int hi = 0, lo = INT_MAX;
        Cells cells;
        std::unique_ptr<Index[]> child;
        int count = 0, split = 0;
        void refresh()
        {
            if (child)
            {
                hi = std::max(child[0].hi, child[1].hi);
                lo = std::min(child[0].lo, child[1].lo);
                count = child[0].count + child[1].count;
            }
            else
            {
                hi = 0;
                lo = INT_MAX;
                count = static_cast<int>(cells.size());
                for (auto c : cells)
                {
                    if (c.death > hi)
                    {
                        hi = c.death;
                    }
                    if (c.match < lo)
                    {
                        lo = c.match;
                    }
                }
            }
        }
        void build(std::span<const Cell> a)
        {
            if (a.size() <= kBlock)
            {
                cells.assign(a.begin(), a.end());
            }
            else
            {
                int mid = static_cast<int>(a.size() / 2);
                split = a[mid - 1].pos;
                child = std::make_unique<Index[]>(2);
                child[0].build(a.first(mid));
                child[1].build(a.subspan(mid));
            }
            refresh();
        }
        void list(Cells &res) const
        {
            if (!child)
            {
                res.insert(res.end(), cells.begin(), cells.end());
            }
            else
            {
                child[0].list(res);
                child[1].list(res);
            }
        }
        // edits は位置の昇順。pos == death は削除、負の欄は変更しない。
        void update(std::span<const Cell> edits)
        {
            if (child)
            {
                auto mid = split;
                auto j = std::partition_point(edits.begin(), edits.end(), [&](Cell c)
                                              {
                                                  return c.pos <= mid;
                                              }) -
                         edits.begin();
                if (j)
                {
                    child[0].update(edits.first(j));
                }
                if (j < std::ssize(edits))
                {
                    child[1].update(edits.subspan(j));
                }
                int size = child[0].count + child[1].count;
                if (size <= kBlock || 4 * std::min(child[0].count, child[1].count) < size)
                {
                    Cells sorted;
                    sorted.reserve(size);
                    list(sorted);
                    child.reset();
                    build(sorted);
                    return;
                }
            }
            else
            {
                auto it = cells.begin();
                for (auto [s, d, m] : edits)
                {
                    while (it != cells.end() && it->pos < s)
                    {
                        ++it;
                    }
                    if (it == cells.end() || it->pos != s)
                    {
                        it = cells.insert(it, {s, d, m}) + 1;
                    }
                    else if (s == d)
                    {
                        it = cells.erase(it);
                    }
                    else
                    {
                        if (d >= 0)
                        {
                            it->death = d;
                        }
                        if (m >= 0)
                        {
                            it->match = m;
                        }
                        ++it;
                    }
                }
                if (cells.size() > kBlock)
                {
                    Cells a;
                    a.swap(cells);
                    build(a);
                    return;
                }
            }
            refresh();
        }
        // (s,d) と (r,lambda) を位置の昇順で列挙する。
        template <bool Reverse>
        void cross(int k, std::vector<Pair> &out, int limit = Reverse ? INT_MAX : 0) const
        {
            if (Reverse ? lo > k : hi <= k)
            {
                return;
            }
            if (!child)
            {
                for (auto c : cells)
                {
                    if constexpr (Reverse)
                    {
                        if (c.pos > k && c.match <= k && c.pos <= limit)
                        {
                            out.emplace_back(c.pos, c.match);
                        }
                    }
                    else if (c.pos <= k && c.death > k && c.pos >= limit)
                    {
                        out.emplace_back(c.pos, c.death);
                    }
                }
            }
            else
            {
                int m = split;
                if (Reverse ? k < m : limit <= m)
                {
                    child[0].template cross<Reverse>(k, out, limit);
                }
                if (Reverse ? limit > m : k > m)
                {
                    child[1].template cross<Reverse>(k, out, limit);
                }
            }
        }
    };
    using Key = std::pair<T, int>;
    struct Node
    {
        Index data;
        Key pivot{};
        std::unique_ptr<Node[]> child;
    };
    std::vector<T> values;
    int n, cap, requested;
    Node root;
    Key key(int pos) const
    {
        return {values[pos - 1], Strict ? -pos : pos};
    }
    using Arcs = std::vector<Pair>;
    // 根だけが持つ、任意区間の長さを求めるための索引。
    struct Rank
    {
        // 各ブロックの終端でも残る行の終点だけを昇順に持つ。
        static constexpr int kWidth = 32;
        int base = 1;
        Vec death, unmatched;
        std::vector<Vec> survived;
        void leaf(int j)
        {
            int start = (j - base) * kWidth;
            int end = std::min(start + kWidth, static_cast<int>(death.size()));
            auto &a = survived[j];
            a.clear();
            for (int i = start; i < end; ++i)
            {
                if (death[i] > end)
                {
                    a.push_back(death[i]);
                }
            }
            std::sort(a.begin(), a.end());
        }
        void merge(int j, int size)
        {
            const auto &a = survived[2 * j], &b = survived[2 * j + 1];
            auto &c = survived[j];
            int end = std::min(static_cast<int>(death.size()), (j + 1) * size - base * kWidth);
            c.clear();
            auto l = std::upper_bound(a.begin(), a.end(), end);
            std::merge(l, a.end(), b.begin(), b.end(), std::back_inserter(c));
        }
        void build(std::span<const Cell> c, int cap)
        {
            death.resize(c.size());
            unmatched.clear();
            for (auto [s, d, m] : c)
            {
                death[s - 1] = d;
                if (!m)
                {
                    unmatched.push_back(s);
                }
            }
            base = static_cast<int>(std::bit_ceil((c.size() + kWidth - 1) / kWidth));
            survived.resize(base * 2);
            for (int b = base, size = kWidth; b; b /= 2, size *= 2)
            {
                for (int j = b; j < 2 * b; ++j)
                {
                    survived[j].reserve(std::min(size, cap));
                    if (b == base)
                    {
                        leaf(j);
                    }
                    else
                    {
                        merge(j, size);
                    }
                }
            }
        }
        int length(int a, int b) const
        {
            int result = static_cast<int>(std::upper_bound(unmatched.begin(), unmatched.end(), b) - unmatched.begin());
            int local = 0;
            for (int i = a - a % kWidth; i < a; ++i)
            {
                local += death[i] > b;
            }
            result -= local;
            for (int j = base + a / kWidth; j > 1; j /= 2)
            {
                if (j & 1)
                {
                    const auto &v = survived[j - 1];
                    // 左の完全部分木には少なくとも、その末尾の行が残っている。
                    if (v.back() > b)
                    {
                        result -= static_cast<int>(v.end() - std::upper_bound(v.begin(), v.end(), b));
                    }
                }
            }
            return result;
        }
        void change(int k, int d_k, const Arcs &x, const Arcs &y, const Vec &matches)
        {
            int pos = base + (k - 1) / kWidth;
            // k より左では、残っている全行の末尾だけが置き換わる。
            auto path = [&](int s, auto visit)
            {
                for (int i = base + (s - 1) / kWidth, j = pos; i != j; i /= 2, j /= 2)
                {
                    visit(survived[i]);
                }
            };
            for (auto [s, d] : x)
            {
                path(s, [](auto &v)
                     {
                         v.pop_back();
                     });
                death[s - 1] = static_cast<int>(death.size()) + 1;
            }
            death[k - 1] = d_k;
            while (!unmatched.empty() && unmatched.back() >= k)
            {
                unmatched.pop_back();
            }
            for (int j = 0; j < std::ssize(y); ++j)
            {
                int s = matches[j], r = y[j].first;
                if (!s)
                {
                    unmatched.push_back(r);
                }
                else if (s != k)
                {
                    death[s - 1] = r;
                    path(s, [&](auto &v)
                         {
                             v.push_back(r);
                         });
                }
            }
            for (auto [s, d] : x)
            {
                if (death[s - 1] > static_cast<int>(death.size()))
                {
                    path(s, [&](auto &v)
                         {
                             v.push_back(death[s - 1]);
                         });
                }
            }
            // k を含む区間では、左右の結果をマージする。
            leaf(pos);
            for (int i = pos / 2, size = kWidth * 2; i; i /= 2, size *= 2)
            {
                merge(i, size);
            }
        }
    };
    Rank rank;
    // 右向きではFの交差列を調べ、左向きでは位置を反転してGの交差行を調べる。
    struct Zone
    {
        Arcs events;
        struct Item
        {
            const Index *node;
            int priority;
            bool operator<(const Item &b) const
            {
                return priority < b.priority;
            }
        };
        std::vector<Item> heap;
        template <bool Reverse>
        void build(const Arcs &arcs, const Index &other, int k, int n)
        {
            events.clear();
            heap.clear();
            const int q = static_cast<int>(arcs.size());
            if (!q)
            {
                return;
            }
            auto flip = [n](int x)
            {
                return Reverse ? n + 1 - x : x;
            };
            const auto &last = arcs[Reverse ? 0 : q - 1];
            int end = flip(last.first);
            auto key = [&](const Index &v)
            {
                return Reverse ? flip(v.lo) : v.hi;
            };
            auto value = [&](Cell c)
            {
                return Reverse ? flip(c.match) : c.death;
            };
            auto get = [&](int i)
            {
                auto [r, m] = arcs[Reverse ? q - 1 - i : i];
                return Pair{flip(r), flip(m)};
            };
            int j = 0;
            auto [r, m] = get(0);
            auto push = [&](int d, const Index *v)
            {
                if (d > r)
                {
                    heap.push_back({v, d});
                    std::push_heap(heap.begin(), heap.end());
                }
            };
            // 既に取り出した終点は、それ以前の分割点の増分に対応する。
            // 現在の列を超える未使用の終点があれば、その最大値を次のしきい値とする。
            auto take = [&]
            {
                int d = r;
                if (!heap.empty() && heap.front().priority > r)
                {
                    auto [v, a] = heap.front();
                    d = a;
                    std::pop_heap(heap.begin(), heap.end());
                    heap.pop_back();
                    if (v)
                    {
                        while (v->child)
                        {
                            int side = key(v->child[0]) != a;
                            const auto &sibling = v->child[side ^ 1];
                            push(key(sibling), &sibling);
                            v = &v->child[side];
                        }
                        bool skip = true;
                        for (auto c : v->cells)
                        {
                            int x = value(c);
                            if (skip && x == a)
                            {
                                skip = false;
                            }
                            else
                            {
                                push(x, nullptr);
                            }
                        }
                    }
                }
                events.emplace_back(m, d);
                if (++j < q)
                {
                    auto a = get(j);
                    r = a.first;
                    m = a.second;
                }
                else
                {
                    r = n + 1;
                }
            };
            int begin = Reverse ? n + 1 - k : k + 1;
            // 連続する列の間に完全に収まる部分木は、最大値が必要になるまで展開しない。
            auto sweep = [&](auto &&self, const Index &v, int l, int h) -> void
            {
                if (h < begin || l >= end)
                {
                    return;
                }
                // 直前の部分木でその右端まで列を進めてある。最後の要素の終点は必ずhを超える。
                const auto priority = key(v);
                if (priority <= r)
                {
                    return;
                }
                if (l >= begin && h < r)
                {
                    push(priority, &v);
                    return;
                }
                if (v.child)
                {
                    int m = Reverse ? n - v.split : v.split;
                    self(self, v.child[Reverse], l, m);
                    self(self, v.child[!Reverse], m + 1, h);
                }
                else
                {
                    for (int i = 0; i < v.count; ++i)
                    {
                        auto c = v.cells[Reverse ? v.count - 1 - i : i];
                        int pos = flip(c.pos);
                        if (pos < begin)
                        {
                            continue;
                        }
                        if (pos >= end)
                        {
                            break;
                        }
                        while (r < pos)
                        {
                            take();
                        }
                        push(value(c), nullptr);
                    }
                    while (r <= h)
                    {
                        take();
                    }
                }
            };
            sweep(sweep, other, 1, n);
            while (j < q)
            {
                take();
            }
        }
        // max_j sum_{i<=j} ([D_i<=b]-[lambda_i>a]) を、左上の長方形内の点数に変換する。
        // 小さな順列では、Dを整列する隣接交換をlambdaにもその場で反映する。
        void product()
        {
            if (events.size() <= 128)
            {
                for (int i = 1; i < std::ssize(events); ++i)
                {
                    auto [v, d] = events[i];
                    int j = i;
                    while (j > 0 && events[j - 1].second > d)
                    {
                        auto [w, e] = events[j - 1];
                        events[j--] = {std::min(w, v), e};
                        v = std::max(w, v);
                    }
                    events[j] = {v, d};
                }
                return;
            }
            std::size_t m = events.size();
            std::vector<std::size_t> a(m), b(m), order(m), out(m), tmp(12 * m + 64);
            std::iota(a.begin(), a.end(), 0);
            order = a;
            std::sort(a.begin(), a.end(), [&](int i, int j)
                      {
                          return events[i] < events[j];
                      });
            std::sort(order.begin(), order.end(), [&](int i, int j)
                      {
                          return events[i].second < events[j].second;
                      });
            for (std::size_t i = 0; i < m; ++i)
            {
                b[order[i]] = i;
            }
            detail::StaticLisUnitProduct<std::size_t>(a, b, out, tmp);
            auto src = events;
            for (std::size_t i = 0; i < m; ++i)
            {
                events[out[i]] = {src[a[i]].first, src[order[out[i]]].second};
            }
        }
    };
    // xとyは元の境界をまたぐ行・列。xはk未満、yはkより大きい位置（挿入時にはk自身も含む）。
    struct Boundary
    {
        struct Link
        {
            int other;
            bool left;
        };
        Zone right, left;
        Arcs x, y, yf, xg, yg;
        std::vector<Link> rows, cols;
        Vec columns, matches;
        Cells edits;
        int old_death = 0, old_match = 0;
        static int index(const Arcs &arcs, int s)
        {
            return static_cast<int>(std::partition_point(arcs.begin(), arcs.end(),
                                                         [s](Pair item)
                                                         {
                                                             return item.first < s;
                                                         }) -
                                    arcs.begin());
        }
        void collect(const Node &v, int k, int n, bool was, bool now)
        {
            const int cut = k - 1;
            const auto &f = v.child[0].data, &g = v.child[1].data;
            x.clear();
            y.clear();
            yf.clear();
            xg.clear();
            yg.clear();
            v.data.template cross<false>(cut, x);
            v.data.template cross<true>(k, y);
            old_death = was ? n + 1 : k;
            old_match = was ? 0 : k;
            for (auto [r, s] : y)
            {
                if (s == k)
                {
                    old_death = r;
                }
            }
            for (auto [s, d] : x)
            {
                if (d == k)
                {
                    old_match = s;
                }
            }
            if (now)
            {
                y.insert(y.begin(), {k, old_match});
            }
            // 右端を候補列の末尾までに限れば、それより先の分割点は寄与しない。左側も同様。
            if (!y.empty())
            {
                f.template cross<true>(cut, yf, y.back().first);
            }
            if (!x.empty())
            {
                g.template cross<false>(cut, xg, x.front().first);
            }
            if (now)
            {
                g.template cross<true>(cut, yg, y.back().first);
            }
            right.template build<false>(yf, g, cut, n);
            left.template build<true>(xg, f, cut, n);
            right.product();
            left.product();
        }
        // k-1をまたぐ列は、Gの列と右側のしきい値を合わせた先頭cap個。
        // kをまたぐ列のうち、この列挙から外れるものがあれば、それがkの新しい終点になる。
        int link_columns(int k, int n, int cap, bool now)
        {
            rows.assign(x.size(), {cap, false});
            matches.assign(y.size(), 0);
            cols.clear();
            columns.clear();
            int death = n + 1;
            std::size_t h = 0, p = 0;
            for (int j = 0; j < std::ssize(y); ++j)
            {
                int r = y[j].first;
                bool right_end = h < right.events.size() && right.events[h].second == r;
                bool from_g = now ? (p < yg.size() && yg[p].first == r) : !right_end;
                if (static_cast<int>(cols.size()) == cap || (!from_g && !right_end))
                {
                    death = r;
                    matches[j] = k;
                    continue;
                }
                columns.push_back(j);
                if (from_g)
                {
                    ++p;
                    cols.push_back({0, true});
                }
                else
                {
                    int s = right.events[h++].first;
                    if (s > 0)
                    {
                        // Fの交差行は親の交差行に含まれるか、上限で先頭から落ちている。
                        int i = index(x, s);
                        if (x[i].first == s)
                        {
                            rows[i] = {static_cast<int>(cols.size()), false};
                        }
                    }
                    cols.push_back({s, false});
                }
            }
            // 左の点(p,q)は p>a かつ q>b のとき寄与。終点を持たない点はq=n+1。
            int i = static_cast<int>(x.size());
            for (auto [lambda, t] : left.events)
            {
                int s = n + 1 - t, r = n + 1 - lambda;
                while (i > 0 && x[i - 1].first > s)
                {
                    --i;
                }
                if (!i)
                {
                    break;
                }
                int j = index(y, r);
                int column = cap;
                // Gの交差列でyの末尾以下のものは必ずyにある。
                if (j < std::ssize(y) && r != death)
                {
                    column = j - (r > death);
                    cols[column] = {s, true};
                }
                // sは左側のしきい値なので、xの先頭以降なら一致する行がある。
                rows[i - 1] = {column, true};
            }
            return death;
        }
        void link_rows(int n, int cap)
        {
            // 右側の増分が左側以上になる最初の列は、開始位置を左にずらすと右にしか動かない。
            // deltaは左の増分から右の増分を引いた値。frontierは走査済みの列数。
            int frontier = 0, delta = 0;
            // satは、この行を加える前の長さが初めて上限に達する列。足りない列は末尾に仮置き。
            int sat = cap - 1;
            edits.clear();
            for (int i = static_cast<int>(x.size()) - 1; i >= 0; --i)
            {
                auto [s, old] = x[i];
                auto row = rows[i];
                delta += row.left ? row.other >= frontier : row.other < frontier;
                while (delta > 0 && frontier < std::ssize(cols))
                {
                    auto col = cols[frontier++];
                    delta -= col.left ? col.other >= s : col.other < s;
                }
                int threshold = delta > 0 ? cap : frontier - 1;
                // 左の行は「自分の終点」と「追いつく列」の早い方、Fの行は遅い方で寄与が消える。
                int j = row.left ? std::min(row.other, threshold) : std::max(row.other, threshold);
                j = std::min(j, sat);
                int d = n + 1;
                if (j < std::ssize(columns))
                {
                    int r = columns[j];
                    d = y[r].first;
                    matches[r] = s;
                }
                if (j == sat)
                {
                    --sat;
                    while (sat >= 0 && sat < std::ssize(columns) && matches[columns[sat]])
                    {
                        --sat;
                    }
                }
                if (d != old)
                {
                    edits.push_back({s, d, -1});
                }
            }
            std::reverse(edits.begin(), edits.end());
        }
    };
    Boundary boundary;
    // 子の更新後に親の対応を求め直す。変化がなければ祖先の更新も省ける。
    bool repair(Node &v, int k, bool was, bool now)
    {
        boundary.collect(v, k, n, was, now);
        int d = boundary.link_columns(k, n, cap, now);
        boundary.link_rows(n, cap);
        const auto &matches = boundary.matches;
        const auto &y = boundary.y;
        auto &edits = boundary.edits;
        if (was && !now)
        {
            edits.push_back({k, k, k});
        }
        else if (now && (!was || d != boundary.old_death || boundary.old_match != matches[0]))
        {
            edits.push_back({k, d, matches[0]});
        }
        for (int j = static_cast<int>(now); j < std::ssize(y); ++j)
        {
            if (matches[j] != y[j].second)
            {
                edits.push_back({y[j].first, -1, matches[j]});
            }
        }
        if (edits.empty())
        {
            return false;
        }
        v.data.update(edits);
        if (&v == &root)
        {
            rank.change(k, d, boundary.x, y, matches);
        }
        return true;
    }
    static constexpr int kBucket = 32;
    using RankType = std::uint32_t;
    using Perm = std::span<RankType>;
    using ConstPerm = std::span<const RankType>;
    // 親の構築には上限を適用する前の両子の終点を使う。値の順位は最初の1回だけ求める。
    // 構築中だけ共有する作業領域。
    struct Builder
    {
        Vec index, previous;
        Cells list;
        std::unique_ptr<RankType[]> work;
        bool vectorized = false;
    };
    void build(Node &v, std::span<const int> p, ConstPerm perm, Perm raw, Builder &tmp)
    {
        const int m = static_cast<int>(p.size());
        const bool small = p.size() <= (tmp.vectorized ? detail::kLisVectorLeaf : detail::kLisScalarLeaf);
        if (m > kBucket)
        {
            int mid = m / 2;
            v.pivot = key(p[mid]);
            v.child = std::make_unique<Node[]>(2);
            std::vector<RankType> group(m), part(m), where(small ? 0 : m);
            int left = 0, right = mid;
            for (int i = 0; i < m; ++i)
            {
                bool high = perm[i] >= static_cast<unsigned>(mid);
                int j = high ? right++ : left++;
                group[j] = perm[i] - high * mid;
                if (!small)
                {
                    where[j] = i;
                }
            }
            build(v.child[0], p.first(mid), ConstPerm(group).first(mid), Perm(part).first(mid), tmp);
            build(v.child[1], p.subspan(mid), ConstPerm(group).subspan(mid), Perm(part).subspan(mid), tmp);
            if (!small)
            {
                std::vector<RankType> high(m);
                std::iota(group.begin(), group.end(), 0);
                std::iota(high.begin(), high.end(), 0);
                for (int i = 0; i < mid; ++i)
                {
                    group[where[i]] = part[i] == static_cast<unsigned>(mid) ? m : where[part[i]];
                }
                for (int i = mid; i < m; ++i)
                {
                    high[where[i]] = part[i] == static_cast<unsigned>(m - mid) ? m : where[mid + part[i]];
                }
                detail::StaticLisPartialProduct<RankType>(group, high, raw, {tmp.work.get(), std::size_t(m) * 34});
            }
        }
        if (small)
        {
            detail::StaticLisLeafDeficits(perm, raw, tmp.vectorized);
        }
        auto &c = tmp.list;
        c.resize(m);
        auto &next = tmp.index;
        auto &prev = tmp.previous;
        for (int i = 0; i < m; ++i)
        {
            c[i] = {p[perm[i]], n + 1, 0};
        }
        for (int i = 0; i < m; ++i)
        {
            if (raw[i] < p.size())
            {
                c[raw[i]].match = i + 1;
            }
        }
        // 生き残っている開始位置のうち、右端に近いcap個だけを連結リストに残す。
        int first = 0, active = 0;
        for (int i = 0; i < m; ++i)
        {
            int j = c[i].match - 1;
            c[i].match = 0;
            next[i] = i + 1;
            prev[i] = i - 1;
            ++active;
            if (j < 0 || c[j].death != n + 1)
            {
                if (active <= cap)
                {
                    continue;
                }
                j = first;
            }
            --active;
            c[j].death = c[i].pos;
            c[i].match = c[j].pos;
            if (first == j)
            {
                first = next[j];
            }
            else
            {
                next[prev[j]] = next[j];
            }
            prev[next[j]] = prev[j];
        }
        v.data.build(c);
        if (&v == &root)
        {
            rank.build(c, cap);
        }
    }
    void build(Node &v, Vec p)
    {
        Builder tmp;
        int m = static_cast<int>(p.size());
        tmp.index.resize(m);
        tmp.previous.resize(m);
        std::iota(tmp.index.begin(), tmp.index.end(), 0);
        std::sort(tmp.index.begin(), tmp.index.end(), [&](int i, int j)
                  {
                      return key(p[i]) < key(p[j]);
                  });
        std::vector<RankType> perm(m), raw(m);
        Vec order(m);
        for (int i = 0; i < m; ++i)
        {
            perm[tmp.index[i]] = i;
            order[i] = p[tmp.index[i]];
        }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
        tmp.vectorized = __builtin_cpu_supports("avx2") != 0;
#endif
        if (p.size() > (tmp.vectorized ? detail::kLisVectorLeaf : detail::kLisScalarLeaf))
        {
            tmp.work = std::make_unique_for_overwrite<RankType[]>(detail::StaticLisWorkspaceSize(m));
        }
        build(v, order, perm, raw, tmp);
    }
    // 子の大きさが全体の1/4を割ったら、その部分木だけを再構築する。
    bool change(Node &v, int k, T before, T after, bool was, bool now)
    {
        if (v.child)
        {
            int i = Key{before, Strict ? -k : k} >= v.pivot;
            int j = Key{after, Strict ? -k : k} >= v.pivot;
            bool changed = false;
            if (was && now && i == j)
            {
                changed = change(v.child[i], k, before, after, true, true);
            }
            else
            {
                if (was)
                {
                    changed = change(v.child[i], k, before, after, true, false);
                }
                if (now)
                {
                    changed |= change(v.child[j], k, before, after, false, true);
                }
            }
            if (!changed)
            {
                return false;
            }
            const int m = v.data.count + now - was;
            if (m > kBucket / 2 && 4 * std::min(v.child[0].data.count, v.child[1].data.count) >= m)
            {
                return repair(v, k, was, now);
            }
        }
        Cells a;
        v.data.list(a);
        Vec p;
        for (auto c : a)
        {
            if (c.pos != k)
            {
                p.push_back(c.pos);
            }
        }
        if (now)
        {
            p.insert(std::lower_bound(p.begin(), p.end(), k), k);
        }
        v = Node{};
        build(v, std::move(p));
        return true;
    }
    explicit CappedLisState(std::span<const T> input, int limit)
        : values(input.begin(), input.end()), n(static_cast<int>(input.size())), cap(std::min(n, limit)), requested(limit)
    {
        Vec p(n);
        std::iota(p.begin(), p.end(), 1);
        build(root, std::move(p));
    }
};
} // namespace detail

template <std::integral T, bool Strict = true>
    requires(!std::same_as<T, bool> && std::same_as<T, std::remove_cv_t<T>> && sizeof(T) <= 8)
class CappedRangeLIS
{
    using State = detail::CappedLisState<T, Strict>;
    std::unique_ptr<State> state_;
#ifndef SKIP_RUNTIME_CHECKS
    void check_index(int i) const
    {
        if (i < 0 || i >= size())
        {
            throw std::out_of_range("CappedRangeLIS: index");
        }
    }
#endif
public:
    explicit CappedRangeLIS(std::span<const T> values, int limit)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (limit < 1)
        {
            throw std::invalid_argument("CappedRangeLIS: limit");
        }
#endif
        detail::CheckCappedLisSize(values.size());
        state_ = std::make_unique<State>(values, limit);
    }
    CappedRangeLIS(const CappedRangeLIS &other)
    {
        if (other.state_)
        {
            state_ = std::make_unique<State>(other.values(), other.limit());
        }
    }
    CappedRangeLIS &operator=(const CappedRangeLIS &other)
    {
        if (this != &other)
        {
            *this = CappedRangeLIS(other);
        }
        return *this;
    }
    CappedRangeLIS(CappedRangeLIS &&) noexcept = default;
    CappedRangeLIS &operator=(CappedRangeLIS &&) noexcept = default;

    [[nodiscard]] int size() const noexcept
    {
        return state_ ? state_->n : 0;
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }
    [[nodiscard]] int limit() const noexcept
    {
        return state_ ? state_->requested : 0;
    }
    [[nodiscard]] std::span<const T> values() const noexcept
    {
        return state_ ? std::span<const T>(state_->values) : std::span<const T>{};
    }
    [[nodiscard]] T get(int i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_index(i);
#endif
        return state_->values[i];
    }
    void set(int i, T value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_index(i);
#endif
        if (value == state_->values[i])
        {
            return;
        }
        const auto old = std::exchange(state_->values[i], value);
        try
        {
            state_->change(state_->root, i + 1, old, value, true, true);
        }
        catch (...)
        {
            state_.reset();
            throw;
        }
    }
    [[nodiscard]] int length() const noexcept
    {
        return state_ ? static_cast<int>(state_->rank.unmatched.size()) : 0;
    }
    [[nodiscard]] int length(int left, int right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > size())
        {
            throw std::out_of_range("CappedRangeLIS: range");
        }
#endif
        return left < right ? state_->rank.length(left, right) : 0;
    }
};
template <class T>
CappedRangeLIS(const std::vector<T> &, int) -> CappedRangeLIS<T>;
#endif
