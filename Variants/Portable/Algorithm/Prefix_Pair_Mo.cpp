// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Prefix_Pair_Mo.cpp
// 参考（2列に対するMoのアルゴリズム）: https://atcoder.jp/contests/abc384/editorial/11548
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prefix_pair_mo.md
//
// API一覧
// PrefixPairMo(n,m): 長さn,mの2列の接頭辞に対する照会をまとめる。要素や集計は呼び出し側が管理。
// add_query(x,y): 長さx,yの接頭辞の組を登録し、0始まりのIDを返す。0<=x<=n, 0<=y<=m。償却O(1)。
// first_size(), second_size(), query_count(), empty(): 各列の長さ、照会数、照会がないか。O(1)。
// query(id), queries(): Query{first,second}を1件、または登録順に読み取り専用のspanで返す。O(1)。
// reserve_queries(q), clear_requests(): 照会の容量を確保、または全照会を消去。O(q+1)以内。
// order(b=0): 処理順のID列を返す。幅bは0なら自動、正なら第1列を幅bで区切る。O(q+1)時間・領域。
// run(add_first,erase_first,add_second,erase_second,answer,b=0): 空から実行し、処理順で最後のQueryを返す。
// 追加・削除には0始まりの要素番号、answerには照会IDを渡す。空なら{0,0}。実行中は照会を変更しない。
// 自動なら追加・削除は合計O(n+m+√(nmq))回。ほかにO(q+1)時間・領域。qは照会数。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PREFIX_PAIR_MO_DEFINED
#define SIRKIT_PREFIX_PAIR_MO_DEFINED

class PrefixPairMo
{
public:
    struct Query
    {
        int first, second;
        bool operator==(const Query &) const = default;
    };

    PrefixPairMo(int first_size, int second_size)
        : first_size_(first_size), second_size_(second_size)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (first_size < 0 || second_size < 0)
        {
            throw std::invalid_argument("PrefixPairMo: negative length");
        }
#endif
    }

    [[nodiscard]] int first_size() const noexcept
    {
        return first_size_;
    }
    [[nodiscard]] int second_size() const noexcept
    {
        return second_size_;
    }
    [[nodiscard]] std::size_t query_count() const noexcept
    {
        return queries_.size();
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return queries_.empty();
    }
    [[nodiscard]] std::span<const Query> queries() const noexcept
    {
        return queries_;
    }
    [[nodiscard]] Query query(std::size_t id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= query_count())
        {
            throw std::out_of_range("PrefixPairMo: unknown id");
        }
#endif
        return queries_[id];
    }
    void reserve_queries(std::size_t n)
    {
        queries_.reserve(n);
    }
    void clear_requests() noexcept
    {
        queries_.clear();
    }

    std::size_t add_query(int first, int second)
    {
#ifndef SKIP_RUNTIME_CHECKS
        // 列の長さは非負なので、負の長さも符号なしで比べれば上限を超える。
        if (unsigned(first) > unsigned(first_size_) || unsigned(second) > unsigned(second_size_))
        {
            throw std::out_of_range("PrefixPairMo: prefix length out of bounds");
        }
#endif
        queries_.emplace_back(first, second);
        return query_count() - 1;
    }

    [[nodiscard]] std::vector<std::size_t> order(int block_size = 0) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (block_size < 0)
        {
            throw std::invalid_argument("PrefixPairMo: negative block size");
        }
#endif
        if (query_count() < 2)
        {
            return std::vector<std::size_t>(query_count());
        }
        std::vector<std::size_t> spare;
        if (block_size != 0)
        {
            return sorted({}, {first_size_, second_size_}, block_size, spare);
        }

        // 両方の接頭辞を伸ばすだけで済むときは、そのまま登録順か逆順で処理する。
        const auto monotone = [](auto first, auto last)
        {
            auto p = *first;
            while (++first != last)
            {
                if (p.first > first->first || p.second > first->second)
                {
                    return false;
                }
                p = *first;
            }
            return true;
        };
        const auto increasing = monotone(queries_.begin(), queries_.end());
        if (increasing || monotone(queries_.rbegin(), queries_.rend()))
        {
            std::vector<std::size_t> ids(query_count());
            if (increasing)
            {
                std::iota(ids.begin(), ids.end(), std::size_t{});
            }
            else
            {
                std::iota(ids.rbegin(), ids.rend(), std::size_t{});
            }
            return ids;
        }
        auto low = queries_.front(), high = low;
        for (auto p : queries_)
        {
            low.first = std::min(low.first, p.first);
            low.second = std::min(low.second, p.second);
            high.first = std::max(high.first, p.first);
            high.second = std::max(high.second, p.second);
        }
        const int x = high.first - low.first, y = high.second - low.second;
        if (x == 0 || y == 0)
        {
            return sorted(low, high, 1, spare);
        }

        // 均一な分布での見積もり qX/(3k)+kY を最小にするブロック数 k を丸める。
        const auto k = std::max(1.0, std::round(std::sqrt(double(query_count()) * x / (3.0 * y))));
        const double width = std::ceil((x + 1.0) / k);
        block_size = static_cast<int>(std::min<double>(width, std::numeric_limits<int>::max()));
        auto ids = sorted(low, high, block_size, spare);
        orient(ids, low.first, block_size);
        Query previous{};
        for (auto id : ids)
        {
            const auto next = queries_[id];
            if (previous.first > next.first || previous.second > next.second)
            {
                shorten(ids, low, unsigned(x) + unsigned(y));
                sort_levels(ids, spare);
                break;
            }
            previous = next;
        }
        return ids;
    }

    template <class AddFirst, class EraseFirst, class AddSecond, class EraseSecond, class Answer>
    Query run(AddFirst &&add_first, EraseFirst &&erase_first,
              AddSecond &&add_second, EraseSecond &&erase_second, Answer &&answer, int block_size = 0) const
    {
        Query active{};
        for (const auto id : order(block_size))
        {
            const auto [a, b] = queries_[id];
            while (active.first > a)
            {
                std::invoke(erase_first, --active.first);
            }
            while (active.second > b)
            {
                std::invoke(erase_second, --active.second);
            }
            while (active.first < a)
            {
                std::invoke(add_first, active.first);
                ++active.first;
            }
            while (active.second < b)
            {
                std::invoke(add_second, active.second);
                ++active.second;
            }
            std::invoke(answer, id);
        }
        return active;
    }

private:
    using Key = std::uint64_t;

    // 小さな範囲では、1 桁当たりの値の種類数を要素数の 2 倍以内に抑える。
    static unsigned digit_limit(std::size_t size) noexcept
    {
        return std::min(9u, unsigned(std::bit_width(size)));
    }

    // 下位の桁から安定に整列する。skip は ID の桁数、vary はキーのうち変化しうるビット。
    template <class Read>
    static void radix(std::span<std::size_t> values, std::vector<std::size_t> &storage, Read read, unsigned skip, Key vary)
    {
        if (vary == 0)
        {
            return;
        }
        if (values.size() <= 16)
        {
            std::sort(values.begin(), values.end(), [&](auto i, auto j)
                      {
                          const auto a = read(i), b = read(j);
                          return a == b ? i < j : a < b;
                      });
            return;
        }
        const auto base = unsigned(std::countr_zero(vary));
        const auto span = unsigned(std::bit_width(vary)) - base;
        // 8 ビットずつでも 2 桁なら、度数表の大きさを半分に抑える。
        const unsigned bits = std::min(digit_limit(values.size()), span > 9 && span <= 16 ? 8u : span);
        const auto mask = (std::size_t{1} << bits) - 1;
        if (storage.size() < values.size())
        {
            storage.resize(values.size());
        }
        auto spare = std::span(storage).first(values.size());
        auto *const data = values.data();
        // 並べ替えても各桁の度数は変わらないので、複数の桁を一度に数える。
        std::array<std::size_t, 512 * 4> positions;
        const auto size = mask + 1;
        while (vary != 0)
        {
            std::array<unsigned, 4> shifts;
            unsigned count = 0;
            // 変化する最下位ビットから桁を切り出し、全件で等しい部分は飛ばす。
            do
            {
                const auto low = unsigned(std::countr_zero(vary));
                shifts[count++] = skip + low;
                vary &= ~(Key{mask} << low);
            } while (count < shifts.size() && vary != 0);
            std::fill_n(positions.begin(), count * size, 0);
            for (auto id : values)
            {
                const auto key = read(id);
                ++positions[std::size_t(key >> shifts[0]) & mask];
                if (count >= 2)
                {
                    ++positions[size + (std::size_t(key >> shifts[1]) & mask)];
                }
                if (count >= 3)
                {
                    ++positions[2 * size + (std::size_t(key >> shifts[2]) & mask)];
                }
                if (count >= 4)
                {
                    ++positions[3 * size + (std::size_t(key >> shifts[3]) & mask)];
                }
            }
            for (unsigned j = 0; j < count; ++j)
            {
                const auto shift = shifts[j];
                auto row = positions.data() + j * size;
                std::exclusive_scan(row, row + size, row, std::size_t{});
                for (auto id : values)
                {
                    const auto digit = std::size_t(read(id) >> shift) & mask;
                    spare[row[digit]++] = id;
                }
                std::swap(values, spare);
            }
        }
        if (data != values.data())
        {
            std::copy(values.begin(), values.end(), data);
        }
    }

    std::vector<std::size_t> sorted(Query low, Query high, int width,
                                    std::vector<std::size_t> &spare) const
    {
        const auto x = unsigned(high.first - low.first), y = unsigned(high.second - low.second);
        const auto y_bits = unsigned(std::bit_width(y));
        const auto id_bits = unsigned(std::bit_width(query_count() - 1));
        const auto d = unsigned(width);
        // x < 2^31 なので、逆数を切り上げたときの x/d の誤差は 1/d 未満。
        // 整数の商が変わらず、x と scale の積も 64 ビットに収まる。
        const auto shift = 31u + unsigned(std::bit_width(d - 1));
        const Key scale = ((Key{1} << shift) + d - 1) / d;
        // 降順のブロックでは第 2 座標の有効なビットだけを反転する。
        const unsigned reverse = (1u << y_bits) - 1;
        const auto key = [&](Query p)
        {
            const auto block = (unsigned(p.first - low.first) * scale) >> shift;
            const auto rank = unsigned(p.second - low.second) ^ (block & 1 ? reverse : 0u);
            return (block << y_bits) | rank;
        };
        std::vector<std::size_t> ids(query_count());
        Key vary = 0;
        const auto first = key(queries_.front());
        // 収まるならキーと ID を一緒に移し、収まらないときだけキーを別に持つ。
        if (unsigned(std::bit_width(x / d)) + y_bits + id_bits <= std::numeric_limits<std::size_t>::digits)
        {
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                const auto k = key(queries_[i]);
                vary |= k ^ first;
                ids[i] = static_cast<std::size_t>(k << id_bits) | i;
            }
        }
        else
        {
            std::vector<Key> keys(ids.size());
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                keys[i] = key(queries_[i]);
                vary |= keys[i] ^ first;
            }
            // 1 桁で済むときは ID をキーに詰め直さず、各 ID を返却先へ直接書く。
            const auto bits = unsigned(std::bit_width(vary));
            if (bits <= digit_limit(ids.size()))
            {
                const auto count = std::size_t{1} << bits;
                const auto mask = count - 1;
                std::array<std::size_t, 512> positions;
                std::fill_n(positions.begin(), count, 0);
                for (auto k : keys)
                {
                    ++positions[std::size_t(k) & mask];
                }
                std::exclusive_scan(positions.begin(), positions.begin() + count, positions.begin(), std::size_t{});
                for (std::size_t i = 0; i < ids.size(); ++i)
                {
                    ids[positions[std::size_t(keys[i]) & mask]++] = i;
                }
                return ids;
            }
            // 宣言された長さが大きくても、全件で一致する上位ビットは整列に不要。
            if (bits + id_bits > std::numeric_limits<std::size_t>::digits)
            {
                std::iota(ids.begin(), ids.end(), std::size_t{});
                radix(ids, spare, [&](std::size_t id)
                      {
                          return keys[id];
                      },
                      0, vary);
                return ids;
            }
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                ids[i] = static_cast<std::size_t>(keys[i] << id_bits) | i;
            }
        }
        radix(ids, spare, std::identity{}, id_bits, vary);
        const auto mask = (std::size_t{1} << id_bits) - 1;
        for (auto &id : ids)
        {
            id &= mask;
        }
        return ids;
    }

    template <class Cost = std::int64_t>
    static Cost distance(Query a, Query b) noexcept
    {
        return static_cast<Cost>(std::abs(a.first - b.first)) + std::abs(a.second - b.second);
    }

    // ブロックをどちらからたどるかは、直前の照会に近い端で決める。
    void orient(std::vector<std::size_t> &ids, int origin, int width) const
    {
        Query prev{};
        for (std::size_t i = 0; i < ids.size();)
        {
            const auto first = queries_[ids[i]];
            const auto end = first.first - (first.first - origin) % width;
            std::size_t j = i + 1;
            while (j < ids.size() && queries_[ids[j]].first - end < width)
            {
                ++j;
            }
            const auto last = queries_[ids[j - 1]];
            if (distance(prev, last) < distance(prev, first))
            {
                std::reverse(ids.data() + i, ids.data() + j);
                prev = first;
            }
            else
            {
                prev = last;
            }
            i = j;
        }
    }

    // 短い区間の反転では、両端の外側にある2つの移動だけが変わる。
    template <class Cost>
    void reverse_short_runs(std::vector<std::size_t> &ids, Query prev) const
    {
        const auto point = [&](std::size_t i)
        {
            return queries_[ids[i]];
        };
        const auto n = ids.size();
        for (std::size_t i = 0; i + 1 < n; ++i)
        {
            const auto first = point(i);
            Cost cost = distance<Cost>(prev, first);
            auto best = i;
            const auto check = [&](std::size_t j, Query last, Query next)
            {
                const auto proposal = distance<Cost>(prev, last) + distance<Cost>(first, next) - distance<Cost>(last, next);
                best = proposal < cost ? j : best;
                cost = std::min(cost, proposal);
            };
            if (i + 5 < n)
            {
                const auto b = point(i + 1), c = point(i + 2), d = point(i + 3), e = point(i + 4), f = point(i + 5);
                check(i + 1, b, c);
                check(i + 2, c, d);
                check(i + 3, d, e);
                check(i + 4, e, f);
            }
            else
            {
                for (std::size_t j = i + 1; j + 1 < n; ++j)
                {
                    check(j, point(j), point(j + 1));
                }
                if (distance<Cost>(prev, point(n - 1)) < cost)
                {
                    best = n - 1;
                }
            }
            // 反転の長さは高々 5 なので、交換は多くても 2 回で済む。
            if (best != i)
            {
                std::swap(ids[i], ids[best]);
                if (best >= i + 3)
                {
                    std::swap(ids[i + 1], ids[best - 1]);
                }
            }
            prev = point(i);
        }
    }

    void shorten(std::vector<std::size_t> &ids, Query low, unsigned sum) const
    {
        // 出発点を low に移すと、どの候補の総距離も low.first + low.second だけ短くなる。
        // こうして移動範囲を絞り、距離を 2 つ足しても収まるなら int で計算する。
        if (sum <= unsigned(std::numeric_limits<int>::max() / 2))
        {
            reverse_short_runs<int>(ids, low);
        }
        else
        {
            reverse_short_runs<std::int64_t>(ids, low);
        }
    }

    // 第 2 座標が同じ照会を、両隣に合わせて第 1 座標の昇順か降順に並べる。
    void sort_levels(std::vector<std::size_t> &ids, std::vector<std::size_t> &spare) const
    {
        const auto at = [&](std::size_t i)
        {
            return queries_[ids[i]];
        };

        for (std::size_t i = 0; i < ids.size();)
        {
            const auto first = at(i);
            std::size_t end = i + 1;
            while (end < ids.size() && at(end).second == first.second)
            {
                ++end;
            }
            // 反転の候補より長い部分だけをまとめて整列する。
            if (end - i >= 6)
            {
                const int previous = i == 0 ? 0 : at(i - 1).first;
                auto part = std::span(ids).subspan(i, end - i);
                int low = first.first, high = first.first;
                for (auto id : part)
                {
                    const auto x = queries_[id].first;
                    low = std::min(low, x);
                    high = std::max(high, x);
                }
                // 補助の整列は 3 桁以内で済む範囲に限る。
                const unsigned span = unsigned(std::bit_width(unsigned(high - low)));
                if (span != 0 && span <= 3 * digit_limit(part.size()))
                {
                    const auto read = [&](std::size_t id)
                    {
                        return unsigned(queries_[id].first - low);
                    };
                    if (span == 1)
                    {
                        // 最大値と最小値の差が 1 なら、2 種類に振り分けるだけでよい。
                        std::partition(part.begin(), part.end(), [&](std::size_t id)
                                       {
                                           return queries_[id].first == low;
                                       });
                    }
                    else
                    {
                        radix(part, spare, read, 0, (Key{1} << span) - 1);
                    }
                    const bool descending = end < ids.size()
                                                ? previous > at(end).first
                                                : std::abs(previous - at(end - 1).first) < std::abs(previous - at(i).first);
                    if (descending)
                    {
                        std::reverse(part.begin(), part.end());
                    }
                }
            }
            i = end;
        }
    }

    int first_size_, second_size_;
    std::vector<Query> queries_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
