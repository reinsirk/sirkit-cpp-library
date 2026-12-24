#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef SIRKIT_DYNAMIC_LIS_DEFINED
#define SIRKIT_DYNAMIC_LIS_DEFINED

namespace detail
{
template <class Key>
struct DynamicLisState
{
    using Id = std::uint32_t;
    using Maybe = std::optional<Key>;

    // 境界ごとの最小末尾の集合。異なる最上位ビットだけで分岐するので深さは高々64。
    // 確定した根は変更せず、同一ブロックの走査中に作った節点だけ上書きする。
    struct Frontiers
    {
        struct Cell
        {
            Key low, high;
            Id left, right;
            int count;
        };
        static constexpr Id kArea = Id{1} << 31;
        std::array<std::vector<std::unique_ptr<Cell[]>>, 2> pages;
        unsigned shift;
        Id mask;
        Id next = 0;
        Id first = 1;

        explicit Frontiers(std::size_t width)
            : shift(unsigned(std::bit_width(width)) + 2), mask((Id{1} << shift) - 1)
        {
            push({});
        }
        Cell &cell(Id id) const
        {
            return pages[id >> 31][(id & (kArea - 1)) >> shift][id & mask];
        }
        Id push(Cell item)
        {
            const Id pos = next & (kArea - 1);
            if (pos == kArea - 1)
            {
                throw std::length_error("DynamicLIS: too many frontier nodes");
            }
            auto &area = pages[next >> 31];
            if ((pos >> shift) == area.size())
            {
                area.push_back(std::make_unique_for_overwrite<Cell[]>(mask + 1));
            }
            cell(next) = item;
            return next++;
        }
        void switch_area()
        {
            next = ((next & kArea) ^ kArea) | Id{1};
            first = next;
        }
        void freeze()
        {
            first = next;
        }
        int size(Id t) const
        {
            return cell(t).count;
        }

        void append(Id t, std::vector<Key> &dest) const
        {
            if (!t)
            {
                return;
            }
            const auto &v = cell(t);
            if (!v.left)
            {
                dest.push_back(v.low);
                return;
            }
            append(v.left, dest);
            append(v.right, dest);
        }
        Id clone(Id t)
        {
            if (!t)
            {
                return 0;
            }
            auto v = cell(t);
            if (v.left)
            {
                v.left = clone(v.left);
                v.right = clone(v.right);
            }
            return push(v);
        }
        Id parent(Id old, Id l, Id r)
        {
            if (!l)
            {
                return r;
            }
            if (!r)
            {
                return l;
            }
            Cell node{cell(l).low, cell(r).high, l, r, size(l) + size(r)};
            if (old >= first && old < next)
            {
                cell(old) = node;
                return old;
            }
            return push(node);
        }
        static std::uint64_t ordered(Key x)
        {
            return static_cast<std::uint64_t>(x) -
                   static_cast<std::uint64_t>(std::numeric_limits<Key>::min());
        }
        Id add(Id t, Key x)
        {
            if (!t)
            {
                return push({x, x, 0, 0, 1});
            }
            auto v = cell(t);
            const auto bit = std::bit_floor(ordered(v.low) ^ ordered(v.high));
            if (!bit || (ordered(v.low) ^ ordered(x)) > ((bit - 1) | bit))
            {
                const auto leaf = push({x, x, 0, 0, 1});
                return x < v.low ? parent(0, leaf, t) : parent(0, t, leaf);
            }
            if ((ordered(x) & bit) != 0)
            {
                return parent(t, v.left, add(v.right, x));
            }
            return parent(t, add(v.left, x), v.right);
        }
        Id drop(Id t, Key x)
        {
            auto v = cell(t);
            if (!v.left)
            {
                return 0;
            }
            if (x <= cell(v.left).high)
            {
                return parent(t, drop(v.left, x), v.right);
            }
            return parent(t, v.left, drop(v.right, x));
        }
        Id toggle(Id t, Key x, int sign)
        {
            return sign > 0 ? add(t, x) : drop(t, x);
        }
        int below(Id t, Key x) const
        {
            int n = 0;
            for (;;)
            {
                const auto &v = cell(t);
                if (v.high < x)
                {
                    return n + v.count;
                }
                if (x <= v.low)
                {
                    return n;
                }
                if (x <= cell(v.left).high)
                {
                    t = v.left;
                }
                else
                {
                    n += size(v.left);
                    t = v.right;
                }
            }
        }
        Maybe successor(Id t, Key x) const
        {
            if (!t || cell(t).high < x)
            {
                return std::nullopt;
            }
            while (cell(t).low < x)
            {
                auto &v = cell(t);
                t = x <= cell(v.left).high ? v.left : v.right;
            }
            return cell(t).low;
        }
        Key select(Id t, int rank) const
        {
            while (cell(t).left)
            {
                auto &v = cell(t);
                int w = size(v.left);
                if (rank <= w)
                {
                    t = v.left;
                }
                else
                {
                    rank -= w;
                    t = v.right;
                }
            }
            return cell(t).low;
        }
        Id step(Id t, Key x, Maybe old)
        {
            if (old == x)
            {
                return t;
            }
            if (old)
            {
                t = drop(t, *old);
            }
            return add(t, x);
        }
        // 昇順の末尾から圧縮二分木を組み立てる。等しい値は葉1個にまとめる。
        Id sorted(std::span<const Key> a)
        {
            const auto bit = std::bit_floor(ordered(a.front()) ^ ordered(a.back()));
            if (!bit)
            {
                return push({a.front(), a.front(), 0, 0, 1});
            }
            auto it = std::partition_point(a.begin(), a.end(),
                                           [&](Key k)
                                           {
                                               return (ordered(k) & bit) == 0;
                                           });
            auto n = std::size_t(it - a.begin());
            auto l = sorted(a.first(n));
            return parent(0, l, sorted(a.subspan(n)));
        }
        // 左の最大値が右の最小値未満。境界を含む経路だけをつなぎ直す。
        Id join(Id l, Id r)
        {
            const auto a = cell(l), b = cell(r);
            auto bit = std::bit_floor(ordered(a.low) ^ ordered(b.high));
            if ((ordered(a.high) & bit) != 0)
            {
                return parent(l, a.left, join(a.right, r));
            }
            if ((ordered(b.low) & bit) == 0)
            {
                return parent(r, join(l, b.left), b.right);
            }
            return parent(0, l, r);
        }
        std::vector<Key> tmp;
        static void scan(std::vector<Key> &tops, std::span<const Key> a)
        {
            for (Key x : a)
            {
                auto p = std::lower_bound(tops.begin(), tops.end(), x);
                if (p == tops.end())
                {
                    tops.push_back(x);
                }
                else
                {
                    *p = x;
                }
            }
        }
        Id replay(Id t, std::span<const Key> input)
        {
            freeze();
            if (input.empty())
            {
                return t;
            }
            if ((!t || cell(t).high < input.front()) && std::is_sorted(input.begin(), input.end()))
            {
                auto r = sorted(input);
                return t ? join(t, r) : r;
            }
            if (std::size_t(size(t)) <= 3 * input.size())
            {
                tmp.clear();
                append(t, tmp);
                scan(tmp, input);
                return sorted(tmp);
            }
            for (Key x : input)
            {
                t = step(t, x, successor(t, x));
            }
            return t;
        }
    };

    // 偶数列2iは入力の区間 [k[i-1],k[i])、奇数列2i+1はブロックの値k[i]。
    // 末尾の集合の個数を、これらの列に沿った累積和で表す。
    struct Block
    {
        struct Jump
        {
            int column, weight;
        };
        struct Split
        {
            int lead, offset, width;
        };
        std::vector<Split> splits;
        std::vector<int> columns, tree, kept;
        std::vector<Key> keys, items;
        int distinct = 0;
        Id output = 0, isolated = 0;

        // 左側の先行量と、それを右側が埋める列だけ残す。連結後に親へ渡すのは
        // 各行群の最大値から先頭行のLIS長を引いた関数の差分。注目する列は重複しない。
        int assemble(int id, int l, int r, std::span<const int> ends, std::span<const int> ranks, Jump *&next,
                     Jump *scratch)
        {
            if (l + 1 == r)
            {
                int count = ranks[l + 1] - ranks[l];
                *next++ = {2 * l, count};
                if (ends[l] >= 0)
                {
                    *next++ = {ends[l], 0};
                }
                return count;
            }
            const int p = (l + r) / 2, cut = 2 * p;
            auto a = next;
            const int ca = assemble(id + 1, l, p, ends, ranks, next, scratch);
            auto b = next;
            const int cb = assemble(id + p - l, p, r, ends, ranks, next, scratch);
            int lead = p - l - ca;
            while (a != b && a->column < cut)
            {
                lead += a->weight - (a->column & 1);
                ++a;
            }
            int n = int(next - a), base = int(columns.size());
            splits[id] = {lead, base, n};
            auto x = a, y = b;
            for (int j = 0; j < n; ++j)
            {
                bool left = y == next || (x != b && x->column < y->column);
                auto [col, w] = left ? *x++ : *y++;
                const int gain = left ? 1 - w : w;
                int tied = std::min(gain, lead);
                lead -= tied;
                scratch[j] = {col, (left ? w : 0) + gain - tied};
                columns.push_back(col);
                tree.push_back(gain);
            }
            // 各分岐の差分をFenwick木にして、先行量を埋める最初の列を引けるようにする。
            for (int j = 0; j < n; ++j)
            {
                int k = j | (j + 1);
                if (k < n)
                {
                    tree[base + k] += tree[base + j];
                }
            }
            std::copy_n(scratch, n, a);
            return ca + cb;
        }

        void build(const Frontiers &sets, Id input)
        {
            isolated = 0;
            std::size_t n = items.size();
            keys.clear();
            columns.clear();
            tree.clear();
            if (!n)
            {
                distinct = 0;
                return;
            }
            std::vector<int> ends;
            if (std::is_sorted(items.begin(), items.end()) || std::is_sorted(items.rbegin(), items.rend()))
            {
                const bool reversed = items.front() > items.back();
                if (reversed)
                {
                    std::unique_copy(items.rbegin(), items.rend(), std::back_inserter(keys));
                }
                else
                {
                    std::unique_copy(items.begin(), items.end(), std::back_inserter(keys));
                }
                distinct = int(keys.size());
                ends.assign(distinct + 1, -1);
                if (reversed)
                {
                    for (int j = 1; j < distinct; ++j)
                    {
                        ends[j - 1] = 2 * j + 1;
                    }
                }
            }
            else
            {
                std::vector<std::size_t> perm(n);
                for (std::size_t i = 0; i < n; ++i)
                {
                    perm[i] = i;
                }
                // 同値は位置の降順。位置が増える部分列には同値が2つ入らない。
                std::sort(perm.begin(), perm.end(),
                          [&](auto i, auto j)
                          {
                              return items[i] == items[j] ? i > j : items[i] < items[j];
                          });
                std::vector<int> group(n);
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (i == 0 || keys.back() != items[perm[i]])
                    {
                        keys.push_back(items[perm[i]]);
                    }
                    group[i] = int(keys.size()) - 1;
                }
                distinct = int(keys.size());
                // 最小値k[i]を消す前後のLIS長の差が、初めて0になる列を記録する。
                const auto points = StaticLisDeficits(perm);
                ends.assign(distinct + 1, -1);
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (points[i] < n && group[i] != group[points[i]])
                    {
                        ends[group[i]] = 2 * group[points[i]] + 1;
                    }
                }
            }
            std::vector<int> ranks(distinct + 2);
            if (input && sets.cell(input).high < keys.front())
            {
                std::fill(ranks.begin() + 1, ranks.end(), sets.size(input));
            }
            else if (std::size_t(sets.size(input)) <= 3 * keys.size())
            {
                std::vector<Key> sorted;
                sorted.reserve(sets.size(input));
                sets.append(input, sorted);
                int k = 0;
                for (int j = 0; j < distinct; ++j)
                {
                    while (k < int(sorted.size()) && sorted[k] < keys[j])
                    {
                        ++k;
                    }
                    ranks[j + 1] = k;
                }
            }
            else
            {
                for (int j = 0; j < distinct; ++j)
                {
                    ranks[j + 1] = sets.below(input, keys[j]);
                }
            }
            ranks[distinct + 1] = sets.size(input);
            splits.resize(distinct);
            auto cap = std::size_t(distinct + 1) * std::bit_width(unsigned(distinct)) * 2;
            columns.reserve(cap);
            tree.reserve(cap);
            auto len = 2 * distinct + 1;
            auto mem = std::make_unique_for_overwrite<Jump[]>(2 * len);
            auto next = mem.get();
            assemble(0, 0, distinct + 1, ends, ranks, next, mem.get() + len);
            kept.resize(distinct + 1);
            for (auto it = mem.get(); it < next; ++it)
            {
                if ((it->column & 1) == 0)
                {
                    kept[it->column / 2] = it->weight;
                }
            }
        }
        static constexpr int kLost = std::numeric_limits<int>::max();
        // 追加なら右が同点に追いつく列、削除なら右が厳密に勝つ列を探す。
        int crossing(Split split, int sign) const
        {
            // 左の最終行は、自分の値を1つ選べる。右の開始直前では必ず1以上先行する。
            int need = split.lead + (sign < 0);
            int count = 0;
            auto data = tree.data() + split.offset;
            for (int j = int(std::bit_floor(unsigned(split.width))); j; j >>= 1)
            {
                if (count + j <= split.width && data[count + j - 1] < need)
                {
                    need -= data[count + j - 1];
                    count += j;
                }
            }
            return count == split.width ? kLost : columns[split.offset + count];
        }
        // 1要素の差を子から親へ送る。出力の個数差は返した列から末尾までsign。
        int adjust(int id, int l, int r, int gap, int sign)
        {
            if (l + 1 == r)
            {
                return 2 * gap;
            }
            int p = (l + r) / 2;
            bool left = gap < p;
            int e = left ? adjust(id + 1, l, p, gap, sign) : adjust(id + p - l, p, r, gap, sign);
            if (e < 2 * p || (!left && e == kLost))
            {
                return e;
            }
            auto &split = splits[id];
            const int t = crossing(split, sign);
            if (left)
            {
                split.lead -= sign;
            }
            if (e != kLost)
            {
                const auto pos = columns.data() + split.offset;
                int k = int(std::lower_bound(pos, pos + split.width, e) - pos);
                for (; k < split.width; k |= k + 1)
                {
                    tree[split.offset + k] += left ? -sign : sign;
                }
            }
            return left ? std::min(e, t) : std::max(e, t);
        }
        Maybe pass(Frontiers &sets, Id input, Key x, int sign)
        {
            if (!distinct)
            {
                output = input;
                return x;
            }
            if (isolated && x < keys.front() && (!input || sets.cell(input).high < keys.front()))
            {
                sets.freeze();
                output = input ? sets.join(input, isolated) : isolated;
                return x;
            }
            Key out = x;
            if (x >= keys.front())
            {
                int gap = int(std::upper_bound(keys.begin(), keys.end(), x) - keys.begin());
                int col = adjust(0, 0, distinct + 1, gap, sign);
                if (col == kLost)
                {
                    return std::nullopt;
                }
                int j = col / 2;
                if (col & 1)
                {
                    out = keys[j];
                }
                else
                {
                    // ブロック内の値に挟まれた区間では入力の大きい側が残る。
                    int &count = kept[j];
                    const Id more = sign > 0 ? input : output;
                    int end = j == distinct ? sets.size(more) : sets.below(more, keys[j]);
                    out = std::max(x, sets.select(more, end - count + (sign < 0)));
                    count += sign;
                }
            }
            sets.freeze();
            output = sets.toggle(output, out, sign);
            return out;
        }
    };

    std::size_t limit, width, count;
    Frontiers sets;
    std::vector<Block> blocks;
    std::vector<Key> before, after;
    std::size_t fresh = 0;

    DynamicLisState(std::span<const Key> initial, std::size_t cap)
        : limit(cap), width(std::max<std::size_t>(16, std::size_t{1} << ((std::bit_width(cap) + 1) / 2))),
          count(initial.size()), sets(width)
    {
        do
        {
            auto part = initial.first(std::min(width, initial.size()));
            blocks.emplace_back();
            blocks.back().items.assign(part.begin(), part.end());
            initialize(blocks.size() - 1);
            initial = initial.subspan(part.size());
        } while (!initial.empty());
    }
    Id input(std::size_t i) const
    {
        return i ? blocks[i - 1].output : 0;
    }
    // 入る末尾が全てブロックの値より小さいときは、ブロックだけの木をそのまま共有できる。
    void reset_output(std::size_t i, bool can_clone)
    {
        auto &block = blocks[i];
        block.isolated = 0;
        auto t = input(i);
        if (can_clone && std::size_t(sets.size(block.output)) <= width * 2)
        {
            block.output = sets.clone(block.output);
        }
        else if (t && block.distinct && sets.cell(t).high < block.keys.front())
        {
            block.isolated = sets.replay(0, block.items);
            sets.freeze();
            block.output = sets.join(t, block.isolated);
        }
        else
        {
            block.output = sets.replay(t, block.items);
        }
    }
    void initialize(std::size_t i)
    {
        auto &block = blocks[i];
        if (i)
        {
            block.build(sets, input(i));
        }
        reset_output(i, false);
    }
    // 1回の編集につき、古い領域を参照し得る先頭のブロックを少なくとも1つ更新する。
    // 小さいものを合わせ、大きいものは均等に切る。区切りが同じなら分岐表を再利用する。
    void refresh()
    {
        if (fresh == 0)
        {
            sets.switch_area();
        }
        std::size_t last = fresh + 1, n = blocks[fresh].items.size();
        while (n < width / 2 && last < blocks.size())
        {
            n += blocks[last].items.size();
            ++last;
        }
        if (last == fresh + 1 && n <= width * 2)
        {
            reset_output(fresh, true);
            ++fresh;
        }
        else
        {
            std::vector<Key> a;
            a.reserve(n);
            for (auto i = fresh; i < last; ++i)
            {
                a.insert(a.end(), blocks[i].items.begin(), blocks[i].items.end());
            }
            auto parts = std::max<std::size_t>(1, (n + 2 * width - 1) / (2 * width));
            std::vector<Block> batch(parts);
            std::size_t start = 0;
            for (std::size_t i = 0; i < parts; ++i)
            {
                std::size_t end = start + (n - start) / (parts - i);
                batch[i].items.assign(a.begin() + start, a.begin() + end);
                start = end;
            }
            blocks.erase(blocks.begin() + fresh, blocks.begin() + last);
            blocks.insert(blocks.begin() + fresh, std::make_move_iterator(batch.begin()),
                          std::make_move_iterator(batch.end()));
            for (std::size_t i = 0; i < parts; ++i)
            {
                initialize(fresh);
                ++fresh;
            }
        }
        if (fresh == blocks.size())
        {
            fresh = 0;
        }
    }

    // 長い末尾集合は丸ごと取り出さず、1文字の有無による差だけを共通の接尾辞で追う。
    // 元の後続aを除いた集合が共通部分。余分な末尾が先に置換されると、共通部分の後続が余る。
    std::pair<Maybe, Maybe> difference(Id root, Key x, std::span<const Key> suffix)
    {
        Maybe a = sets.successor(root, x), b = x;
        if (a == b)
        {
            return {};
        }
        // 接尾辞の値が全て余った末尾より大きいなら、その末尾は置き換わらない。
        if (std::all_of(suffix.begin(), suffix.end(),
                        [&](Key y)
                        {
                            return y > a.value_or(x);
                        }))
        {
            return {a, b};
        }
        const auto saved = sets.next;
        sets.freeze();
        if (a)
        {
            root = sets.drop(root, *a);
        }
        for (Key y : suffix)
        {
            Maybe z = sets.successor(root, y);
            if (a && *a >= y && (!z || *a < *z))
            {
                a = z;
            }
            // ループの先頭では b < a（なしは無限大）。b が z に移るとき、
            // a も z に移るか、既に z より大きい。b が消えた場合は必ず両者が一致する。
            if (*b >= y && (!z || *b < *z))
            {
                b = z;
            }
            if (a == b)
            {
                break;
            }
            root = sets.step(root, y, z);
        }
        sets.next = saved;
        return {a, b};
    }
    void propagate(std::size_t i, Maybe x, int sign)
    {
        if (!x)
        {
            return;
        }
        sets.freeze();
        auto &block = blocks[i];
        block.output = sets.toggle(block.output, *x, sign);
        while (++i < blocks.size())
        {
            x = blocks[i].pass(sets, input(i), *x, sign);
            if (!x)
            {
                return;
            }
        }
    }
    // 末尾の数がブロック幅と同程度なら、配列で走査して前後の差を取る。
    void rescan(std::size_t i)
    {
        auto &block = blocks[i];
        before.clear();
        after.clear();
        sets.append(block.output, before);
        sets.append(input(i), after);
        Frontiers::scan(after, block.items);
        // 新しい末尾が古い末尾より先に現れても、各集合は常に相異なる。
        auto old = before.begin(), cur = after.begin();
        while (old != before.end() || cur != after.end())
        {
            if (cur == after.end() || (old != before.end() && *old < *cur))
            {
                propagate(i, *old++, -1);
            }
            else if (old == before.end() || *cur < *old)
            {
                propagate(i, *cur++, 1);
            }
            else
            {
                ++old;
                ++cur;
            }
        }
    }
    std::size_t locate(std::size_t &pos, bool insert) const
    {
        std::size_t i = 0;
        for (;;)
        {
            auto n = blocks[i].items.size();
            if (pos < n || (insert && pos == n))
            {
                return i;
            }
            pos -= n;
            ++i;
        }
    }
    void edit(std::size_t pos, bool remove, Maybe next)
    {
        std::size_t i = locate(pos, !remove);
        auto &block = blocks[i];
        auto &a = block.items;
        if (remove && next == a[pos])
        {
            return;
        }
        bool short_input = std::size_t(sets.size(input(i))) <= 3 * width;
        std::pair<Maybe, Maybe> old, cur;
        if (!short_input)
        {
            auto saved = sets.next;
            auto word = std::span<const Key>(a);
            Id root = sets.replay(input(i), word.first(pos));
            auto suffix = word.subspan(pos + remove);
            if (remove)
            {
                old = difference(root, a[pos], suffix);
            }
            if (next)
            {
                cur = difference(root, *next, suffix);
            }
            sets.next = saved;
        }
        if (remove && next)
        {
            a[pos] = *next;
        }
        else if (remove)
        {
            a.erase(a.begin() + pos);
            --count;
        }
        else
        {
            a.insert(a.begin() + pos, *next);
            ++count;
        }
        if (i)
        {
            block.build(sets, input(i));
        }

        if (short_input)
        {
            rescan(i);
        }
        else if (old.first == cur.first)
        {
            if (old.second != cur.second)
            {
                propagate(i, old.second, -1);
                propagate(i, cur.second, 1);
            }
        }
        else
        {
            // いったん編集位置の文字がない状態を経由して、1要素の差を高々4回送る。
            if (old.first != old.second)
            {
                propagate(i, old.second, -1);
                propagate(i, old.first, 1);
            }
            if (cur.first != cur.second)
            {
                propagate(i, cur.first, -1);
                propagate(i, cur.second, 1);
            }
        }
        refresh();
    }
};
} // namespace detail

template <std::integral T = std::int64_t>
    requires(std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool> &&
             sizeof(T) <= sizeof(std::uint64_t))
class DynamicLIS
{
    using State = detail::DynamicLisState<T>;
    std::unique_ptr<State> state_;
    void edit(std::size_t i, bool remove, std::optional<T> x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i > size() || (remove && i == size()))
        {
            throw std::out_of_range("DynamicLIS: edit position");
        }
#endif
        if (!remove && size() == capacity())
        {
            throw std::length_error("DynamicLIS: full");
        }
        // 入力検査後にだけ状態を預ける。途中で領域確保に失敗したときは更新途中の根を残さない。
        auto current = std::move(state_);
        current->edit(i, remove, x);
        state_ = std::move(current);
    }

public:
    explicit DynamicLIS(std::size_t capacity) : DynamicLIS({}, capacity)
    {
    }
    explicit DynamicLIS(std::span<const T> initial) : DynamicLIS(initial, initial.size())
    {
    }
    DynamicLIS(std::span<const T> initial, std::size_t capacity)
    {
        if (initial.size() > capacity || capacity > std::size_t(std::numeric_limits<int>::max() / 4))
        {
            throw std::length_error("DynamicLIS: invalid capacity");
        }
        state_ = std::make_unique<State>(initial, capacity);
    }
    DynamicLIS(const DynamicLIS &other) : DynamicLIS(other.values(), other.capacity())
    {
    }
    DynamicLIS &operator=(const DynamicLIS &other)
    {
        if (this != &other)
        {
            *this = DynamicLIS(other);
        }
        return *this;
    }
    DynamicLIS(DynamicLIS &&) noexcept = default;
    DynamicLIS &operator=(DynamicLIS &&) noexcept = default;
    [[nodiscard]] std::size_t size() const noexcept
    {
        return state_ ? state_->count : 0;
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }
    [[nodiscard]] std::size_t capacity() const noexcept
    {
        return state_ ? state_->limit : 0;
    }
    [[nodiscard]] std::size_t length() const noexcept
    {
        return state_ ? std::size_t(state_->sets.size(state_->blocks.back().output)) : 0;
    }
    [[nodiscard]] T get(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("DynamicLIS: get position");
        }
#endif
        auto block = state_->locate(i, false);
        return state_->blocks[block].items[i];
    }
    [[nodiscard]] std::vector<T> values() const
    {
        std::vector<T> result;
        if (state_)
        {
            result.reserve(size());
            for (const auto &block : state_->blocks)
            {
                result.insert(result.end(), block.items.begin(), block.items.end());
            }
        }
        return result;
    }
    void insert(std::size_t i, T x)
    {
        edit(i, false, x);
    }
    void erase(std::size_t i)
    {
        edit(i, true, std::nullopt);
    }
    void set(std::size_t i, T x)
    {
        edit(i, true, x);
    }
};

template <class T>
DynamicLIS(const std::vector<T> &) -> DynamicLIS<T>;
template <class T>
DynamicLIS(const std::vector<T> &, std::size_t) -> DynamicLIS<T>;
#endif
