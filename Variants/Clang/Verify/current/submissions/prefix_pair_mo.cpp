#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://atcoder.jp/contests/abc384/tasks/abc384_g

// Library: Algorithm/Prefix_Pair_Mo.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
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


// Library: DataStructure/Fenwick_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: DataStructure/Fenwick_Tree.cpp
// 参考（データ構造・検証問題）: https://nyaannyaan.github.io/library/data-structure/binary-indexed-tree.hpp
// 参考（公開API）: https://atcoder.github.io/ac-library/production/document_ja/fenwicktree.html
// 参考（キャッシュ競合を抑えるパディング、§6.2）: https://arxiv.org/html/1904.12370#S6.SS2
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/fenwick_tree.md
//
// API一覧
// [FenwickTree<T>]
// FenwickTree()/FenwickTree(int n)/FenwickTree(vector<T>): 空列/n要素の0/列から構築。O(n+1)時間・領域。
// add(int p,T x): 点加算。sum(int l,int r): 半開区間[l,r)の和をT値で返す。O(log(n+1))、空区間はT{}。
// 点添字は0<=p<size()、区間は0<=l<=r<=size()。
// ACL形式の公開APIをsirkit内に定義する。bool以外の整数は内部を符号なしにして型幅のmod 2^bitで計算する。
// その他のTはT{}が単位元の可換加法群とし、加減算・コピーをO(1)とする。要素数はintの範囲内。
// size()/empty(): 要素数/空か、O(1)。get(int p)/set(int p,T value): 点取得/代入、O(log(n+1))。
// lower_bound(target)/upper_bound(target): sum(0,i+1)>=target/>targetとなる最小int添字、なければsize()。O(log(n+1))。
// 境界探索は全要素が非負で、途中の和がTに収まり、加算と順序が整合すること。全要素の検査はしない。
// values(): 列を復元して返す。O(n+1)時間・追加O(n)。reset(int n)/reset(): n要素/現在の長さを0にする。O(旧n+n+1)。
// clear()/swap(other): 空にして容量保持/交換。O(旧n+1)/O(1)。コピーは独立、移動元は空として使える。
// 添字・区間は既定で検査しSKIP_RUNTIME_CHECKSで除く。容量・添字のオーバーフロー対策は残す。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
#define SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ { template<class Range> struct HldFenwickAccess; }
#endif

#ifndef SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
#define SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template<class T, bool = std::is_integral_v<T> && !std::is_same_v<T, bool>>
struct FenwickStorage { using type = T; };
template<class T>
struct FenwickStorage<T, true> { using type = std::make_unsigned_t<T>; };
#if defined(__SIZEOF_INT128__)
template<> struct FenwickStorage<__int128> { using type = unsigned __int128; };
template<> struct FenwickStorage<unsigned __int128> { using type = unsigned __int128; };
#endif
}
#endif

#ifndef SIRKIT_FENWICK_TREE_DEFINED
#define SIRKIT_FENWICK_TREE_DEFINED
namespace detail {
inline std::size_t CheckedFenwickStorageSize(std::size_t n, std::size_t limit) {
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()) || n >= limit)
        throw std::length_error("FenwickTree: size");
    return n == 0 ? 0 : n + 1;
}
}

template<class T>
class FenwickTree {
    // HLD所有時の読取り専用接続。通常のFenwick操作には使わない。
    using HldFenwickTag = void;
    template<class> friend struct /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::HldFenwickAccess;
    using Storage = typename /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FenwickStorage<T>::type;
    std::vector<Storage> tree_;
    static constexpr bool can_pad = sizeof(Storage) == 8 && std::is_integral_v<T>;
    struct SizeFromStorage {};
    using StoredSize = std::conditional_t<can_pad, int, SizeFromStorage>;
    [[no_unique_address]] StoredSize size_{};
    static constexpr StoredSize stored_size(int n) noexcept {
        if constexpr (can_pad) return n;
        else return {};
    }
    // 大きな64ビット整数木では、512要素ごとに1要素空ける。
    static constexpr bool uses_padding(std::size_t n) noexcept {
        return can_pad && n >= (std::size_t{1} << 20);
    }
    template<bool Padded>
    static constexpr std::size_t offset(std::size_t index) noexcept {
        if constexpr (Padded) return index + (index >> 9);
        else return index;
    }
    static decltype(auto) to_storage(const T& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<Storage>(value);
    }
    static decltype(auto) from_storage(Storage& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<T>(value);
    }
    static std::size_t checked_size(int n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("FenwickTree: negative size");
#endif
        return static_cast<std::size_t>(n);
    }
    static std::size_t storage_size(std::size_t n) {
        const auto limit = std::vector<Storage>{}.max_size();
        const auto ordinary = detail::CheckedFenwickStorageSize(n, limit);
        if (!uses_padding(n)) return ordinary;
        const auto extent = offset<true>(n);
        if (extent >= limit)
            throw std::length_error("FenwickTree: size");
        return extent + 1;
    }
    static std::size_t lowbit(std::size_t x) noexcept { return x & (~x + 1); }
    void check_index(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= size()) throw std::out_of_range("FenwickTree: index");
#else
        (void)i;
#endif
    }
    void check_range(int l, int r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || r > size()) throw std::out_of_range("FenwickTree: range");
#else
        (void)l; (void)r;
#endif
    }
    template<bool Padded>
    Storage prefix(std::size_t r) const {
        Storage result{};
        for (; r; r -= lowbit(r)) result += tree_[offset<Padded>(r)];
        return result;
    }
    Storage prefix_unchecked(std::size_t r) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return prefix<true>(r);
        return prefix<false>(r);
    }
    template<bool Padded>
    Storage get_node(std::size_t i) const {
        auto node = i + 1;
        Storage result = tree_[offset<Padded>(node)];
        const auto begin = node - lowbit(node);
        for (--node; node > begin; node -= lowbit(node)) result -= tree_[offset<Padded>(node)];
        return result;
    }
    Storage get_unchecked(std::size_t i) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return get_node<true>(i);
        return get_node<false>(i);
    }
    template<bool Padded>
    void add_node(std::size_t i, std::size_t n, const Storage& delta) {
        for (++i;;) {
            tree_[offset<Padded>(i)] += delta;
            const auto step = lowbit(i);
            if (step > n - i) break;
            i += step;
        }
    }
    void add_unchecked(std::size_t i, const Storage& delta) {
        const auto n = static_cast<std::size_t>(size());
        if (uses_padding(n)) add_node<true>(i, n, delta);
        else add_node<false>(i, n, delta);
    }
    template<bool Padded>
    void build(const std::vector<T>& values) {
        const auto n = values.size();
        for (std::size_t i = 1; i <= n; ++i) {
            tree_[offset<Padded>(i)] += to_storage(values[i - 1]);
            const auto step = lowbit(i);
            if (step <= n - i) tree_[offset<Padded>(i + step)] += tree_[offset<Padded>(i)];
        }
    }
    template<bool Padded, class Skip>
    int find_boundary(std::size_t n, Skip skip) const {
        std::size_t index = 0;
        Storage current{};
        for (auto jump = std::bit_floor(n); jump; jump >>= 1) {
            if (jump <= n - index) {
                const auto next = index + jump;
                Storage candidate = current + tree_[offset<Padded>(next)];
                if (skip(candidate)) { current = std::move(candidate); index = next; }
            }
        }
        return static_cast<int>(index);
    }
    std::vector<T> copy_nodes(std::size_t n) const {
        if constexpr (can_pad) {
            if (uses_padding(n)) {
                std::vector<T> result;
                result.reserve(n);
                for (std::size_t i = 1; i <= n; ++i)
                    result.push_back(static_cast<T>(tree_[offset<true>(i)]));
                return result;
            }
        }
        return std::vector<T>(tree_.begin() + 1, tree_.end());
    }
public:
    FenwickTree() = default;
    explicit FenwickTree(int n) : tree_(storage_size(checked_size(n)), Storage{}), size_(stored_size(n)) {}
    template<class Values> requires std::is_same_v<Values, std::vector<T>>
    explicit FenwickTree(const Values& values) : tree_(storage_size(values.size()), Storage{}), size_(stored_size(static_cast<int>(values.size()))) {
        if (uses_padding(values.size())) build<true>(values);
        else build<false>(values);
    }
    FenwickTree(const FenwickTree&) = default;
    FenwickTree& operator=(const FenwickTree&) = default;
    FenwickTree(FenwickTree&& other) noexcept : tree_(std::move(other.tree_)), size_(std::exchange(other.size_, StoredSize{})) { other.tree_.clear(); }
    FenwickTree& operator=(FenwickTree&& other) noexcept {
        if (this != &other) { tree_ = std::move(other.tree_); size_ = std::exchange(other.size_, StoredSize{}); other.tree_.clear(); }
        return *this;
    }
    int size() const noexcept {
        if constexpr (can_pad) return size_;
        else return tree_.empty() ? 0 : static_cast<int>(tree_.size() - 1);
    }
    bool empty() const noexcept { return size() == 0; }
    void add(int i, T delta) {
        check_index(i);
        add_unchecked(static_cast<std::size_t>(i), to_storage(delta));
    }
    T get(int i) const { check_index(i); return static_cast<T>(get_unchecked(static_cast<std::size_t>(i))); }
    void set(int i, T value) {
        check_index(i);
        const Storage delta = to_storage(value) - get_unchecked(static_cast<std::size_t>(i));
        add_unchecked(static_cast<std::size_t>(i), delta);
    }
    T sum(int l, int r) {
        check_range(l, r);
        return static_cast<T>(prefix_unchecked(static_cast<std::size_t>(r)) - prefix_unchecked(static_cast<std::size_t>(l)));
    }
    int lower_bound(const T& target) const {
        if (!(T{} < target)) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return from_storage(candidate) < target; };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    int upper_bound(const T& target) const {
        if (target < T{}) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return !(target < from_storage(candidate)); };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    std::vector<T> values() const {
        if (tree_.empty()) return {};
        const auto n = static_cast<std::size_t>(size());
        auto result = copy_nodes(n);
        for (auto i = n; i; --i) {
            const auto step = lowbit(i);
            if (step <= n - i) {
                if constexpr (std::is_same_v<T, Storage>) result[i + step - 1] -= result[i - 1];
                else {
                    const Storage difference = static_cast<Storage>(result[i + step - 1]) - static_cast<Storage>(result[i - 1]);
                    result[i + step - 1] = static_cast<T>(difference);
                }
            }
        }
        return result;
    }
    void reset(int n) {
        std::vector<Storage> replacement(storage_size(checked_size(n)), Storage{});
        tree_.swap(replacement);
        size_ = stored_size(n);
    }
    void reset() { std::fill(tree_.begin(), tree_.end(), Storage{}); }
    void clear() noexcept { tree_.clear(); size_ = StoredSize{}; }
    void swap(FenwickTree& other) noexcept { tree_.swap(other.tree_); std::swap(size_, other.size_); }
};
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

#include <algorithm>
#include <cstdint>
#include <vector>

namespace
{
struct Moments
{
    std::int64_t count{}, sum{};

    Moments &operator+=(const Moments &other)
    {
        count += other.count;
        sum += other.sum;
        return *this;
    }

    Moments operator-(const Moments &other) const
    {
        return {count - other.count, sum - other.sum};
    }
};

struct Sequence
{
    std::vector<int> value, rank;
    sirkit::FenwickTree<Moments> tree;
    Moments total;

    void read(int n, std::vector<int> &keys)
    {
        value.resize(n);
        for (auto &v : value)
        {
            verify_in >> v;
            keys.push_back(v);
        }
    }

    void prepare(const std::vector<int> &keys)
    {
        tree.reset(static_cast<int>(keys.size()));
        rank.reserve(value.size());
        for (int v : value)
        {
            rank.push_back(static_cast<int>(std::lower_bound(keys.begin(), keys.end(), v) - keys.begin()));
        }
    }

    std::int64_t change(int i, int sign, Sequence &other)
    {
        const auto v = static_cast<std::int64_t>(value[i]);
        const int r = rank[i];
        const auto lower = other.tree.sum(0, r);
        const Moments delta{sign, sign * v};
        tree.add(r, delta);
        total += delta;
        return sign * ((2 * lower.count - other.total.count) * v + other.total.sum - 2 * lower.sum);
    }
};
}

int main()
{
    int n{};
    verify_in >> n;
    Sequence a, b;
    std::vector<int> keys;
    keys.reserve(2 * n);
    a.read(n, keys);
    b.read(n, keys);
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    a.prepare(keys);
    b.prepare(keys);
    int q{};
    verify_in >> q;
    sirkit::PrefixPairMo mo(n, n);
    mo.reserve_queries(q);
    for (int i = 0; i < q; ++i)
    {
        int x{}, y{};
        verify_in >> x >> y;
        mo.add_query(x, y);
    }
    std::int64_t current = 0;
    std::vector<std::int64_t> answers(q);
    mo.run([&](int i)
           {
               current += a.change(i, 1, b);
           },
           [&](int i)
           {
               current += a.change(i, -1, b);
           },
           [&](int j)
           {
               current += b.change(j, 1, a);
           },
           [&](int j)
           {
               current += b.change(j, -1, a);
           },
           [&](std::size_t id)
           {
               answers[id] = current;
           });
    for (const auto answer : answers)
    {
        verify_out << answer << '\n';
    }
}
