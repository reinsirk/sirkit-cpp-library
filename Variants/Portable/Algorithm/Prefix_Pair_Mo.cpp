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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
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
        if (first < 0 || first > first_size_ || second < 0 || second > second_size_)
        {
            throw std::out_of_range("PrefixPairMo: prefix length out of bounds");
        }
#endif
        queries_.push_back({first, second});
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
        std::vector<std::size_t> ids(query_count());
        std::iota(ids.begin(), ids.end(), std::size_t{});
        if (ids.size() < 2)
        {
            return ids;
        }

        const bool automatic = block_size == 0;
        int origin = 0;
        if (automatic)
        {
            auto low = queries_.front(), high = low;
            bool monotone = true;
            for (const auto point : queries_)
            {
                if (point.first < high.first || point.second < high.second)
                {
                    monotone = false;
                }
                low.first = std::min(low.first, point.first);
                low.second = std::min(low.second, point.second);
                high.first = std::max(high.first, point.first);
                high.second = std::max(high.second, point.second);
            }
            if (monotone)
            {
                return ids;
            }
            origin = low.first;
            const int x = high.first - low.first, y = high.second - low.second;
            // 均一な分布での見積もり qX/(3k)+kY を最小にするブロック数 k を丸める。
            block_size = 1;
            if (y > 0)
            {
                const auto k = std::max(1.0, std::round(std::sqrt(double(query_count()) * x / (3.0 * y))));
                const double width = std::ceil((x + 1.0) / k);
                block_size = static_cast<int>(std::min<double>(width, std::numeric_limits<int>::max()));
            }
        }
        sort_blocks(ids, origin, block_size);
        if (automatic)
        {
            orient(ids, origin, block_size);
            shorten(ids);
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
    void sort_blocks(std::vector<std::size_t> &ids, int origin, int width) const
    {
        std::vector<std::uint64_t> keys;
        keys.reserve(ids.size());
        std::uint64_t varied = 0;
        for (auto [x, y] : queries_)
        {
            const auto block = static_cast<std::uint64_t>((x - origin) / width);
            const auto rank = (block & 1) ? 0x7fffffffu - static_cast<unsigned>(y) : static_cast<unsigned>(y);
            keys.push_back((block << 32) | rank);
            varied |= keys.back() ^ keys.front();
        }
        if (ids.size() <= 128)
        {
            std::sort(ids.begin(), ids.end(), [&](auto i, auto j)
                      {
                          return keys[i] == keys[j] ? i < j : keys[i] < keys[j];
                      });
            return;
        }
        // 下位バイトから安定に整列する。全件で共通の桁には触れない。
        std::vector<std::size_t> spare(ids.size());
        for (int shift = 0; varied != 0; shift += 8, varied >>= 8)
        {
            if ((varied & 255) == 0)
            {
                continue;
            }
            std::array<std::size_t, 256> positions{};
            const auto digit = [&](std::size_t id)
            {
                return (keys[id] >> shift) & 255;
            };
            for (const auto id : ids)
            {
                ++positions[digit(id)];
            }
            std::exclusive_scan(positions.begin(), positions.end(), positions.begin(), std::size_t{});
            for (const auto id : ids)
            {
                spare[positions[digit(id)]++] = id;
            }
            ids.swap(spare);
        }
    }
    static std::int64_t distance(Query a, Query b) noexcept
    {
        return static_cast<std::int64_t>(std::abs(a.first - b.first)) + std::abs(a.second - b.second);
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
                std::reverse(ids.begin() + i, ids.begin() + j);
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
    void shorten(std::vector<std::size_t> &ids) const
    {
        Query prev{};
        for (std::size_t i = 0; i + 1 < ids.size(); ++i)
        {
            const auto first = queries_[ids[i]];
            const auto initial = distance(prev, first);
            auto best = i;
            std::int64_t gain = 0;
            for (std::size_t j = i + 1; j < std::min(i + 5, ids.size()); ++j)
            {
                const auto last = queries_[ids[j]];
                auto saving = initial - distance(prev, last);
                if (j + 1 < ids.size())
                {
                    const auto next = queries_[ids[j + 1]];
                    saving += distance(last, next) - distance(first, next);
                }
                if (saving > gain)
                {
                    gain = saving;
                    best = j;
                }
            }
            if (best > i)
            {
                std::reverse(ids.begin() + i, ids.begin() + best + 1);
            }
            prev = queries_[ids[i]];
        }
    }

    int first_size_, second_size_;
    std::vector<Query> queries_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
