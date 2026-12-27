// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Offline_Li_Chao_Tree.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/offline_li_chao_tree.md
//
// API一覧
// OfflineLiChaoTree<X, Function=OfflineLiChaoLine<X>>(): 空のクエリ列を準備する。
// OfflineLiChaoLine<T>{slope,intercept}: slope*x+interceptを返す既定の関数型。
// add_line(function): 全域で有効な関数を追加し、削除用IDを返す。償却O(1)。
// add_segment(l,r,function): l<=x<rで有効な関数を追加し、削除用IDを返す。償却O(1)。
// erase(id): 有効なIDを削除する。O(1)。IDは追加したオブジェクトの履歴内で使用する。
// query(x): 現在の最小値照会を登録し、その回答の添字を返す。償却O(1)。
// solve(): 照会順に最小値（候補なしはnullopt）を返す。履歴は保持し、追記・再実行可。
// 関数の比較は任意の2関数について、両方が有効な区間で高々1回だけ真偽が変わること。
// 既定の整数型では登録済み座標への評価の中間・最終結果がすべて型内に収まること。
// Q=照会数、X=異なる照会座標数、A=全域追加数、S=区間追加数とする。
// 時間O(Q log(Q+1)+(A+S)log(X+1)+log(Q+1)*(A log(X+1)+S log^2(X+1)))。
// 追加領域O(Q+X+(A+S)log(Q+1)+A log(X+1)+S log^2(X+1))。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_OFFLINE_LI_CHAO_TREE_DEFINED
#define SIRKIT_OFFLINE_LI_CHAO_TREE_DEFINED

namespace detail
{
inline std::size_t offline_li_chao_time_base(std::size_t queries, std::size_t capacity)
{
    if (queries > std::bit_floor((capacity - 1) / 2))
    {
        throw std::length_error("OfflineLiChaoTree: too many queries");
    }
    return std::bit_ceil(queries);
}

inline void offline_li_chao_add_count(std::size_t &count, std::size_t increment, std::size_t capacity)
{
    if (increment > capacity - count)
    {
        throw std::length_error("OfflineLiChaoTree: too many active intervals");
    }
    count += increment;
}
}

template <class T>
struct OfflineLiChaoLine
{
    T slope;
    T intercept;

    [[nodiscard]] T operator()(const T &x) const
    {
        return slope * x + intercept;
    }
};

template <class X, class Function = OfflineLiChaoLine<X>>
class OfflineLiChaoTree
{
public:
    using value_type = std::remove_cvref_t<std::invoke_result_t<const Function &, const X &>>;
    using id_type = std::size_t;

    OfflineLiChaoTree() = default;
    OfflineLiChaoTree(const OfflineLiChaoTree &)
        requires std::is_copy_constructible_v<Function>
    = default;
    OfflineLiChaoTree(OfflineLiChaoTree &&) noexcept = default;

    OfflineLiChaoTree &operator=(OfflineLiChaoTree other) noexcept
    {
        functions_.swap(other.functions_);
        queries_.swap(other.queries_);
        return *this;
    }

    id_type add_line(Function function)
    {
        return add(std::move(function), std::nullopt);
    }

    id_type add_segment(X left, X right, Function function)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (right < left)
        {
            throw std::invalid_argument("OfflineLiChaoTree: reversed segment");
        }
#endif
        return add(std::move(function), std::pair{std::move(left), std::move(right)});
    }

    void erase(id_type id)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= functions_.size() || functions_[id].finish != kOngoing)
        {
            throw std::out_of_range("OfflineLiChaoTree: inactive function");
        }
#endif
        functions_[id].finish = queries_.size();
    }

    std::size_t query(X x)
    {
        queries_.push_back(std::move(x));
        return queries_.size() - 1;
    }

    [[nodiscard]] std::vector<std::optional<value_type>> solve() const
    {
        const auto q = queries_.size();
        std::vector<std::optional<value_type>> answers(q);
        if (q == 0)
        {
            return answers;
        }

        // 短い期間は時間木を使わずに照会点で直接比べる。
        std::size_t begin = q, end = 0;

        for (const auto &record : functions_)
        {
            const auto last = std::min(record.finish, q);
            if (last - record.start < kShort)
            {
                direct(record, record.start, last, answers);
            }
            else
            {
                begin = std::min(begin, record.start);
                end = std::max(end, last);
            }
        }
        if (begin == q)
        {
            return answers;
        }

        std::vector<X> coordinates(queries_.begin() + begin, queries_.begin() + end);
        if (!std::ranges::is_sorted(coordinates))
        {
            std::ranges::sort(coordinates);
        }
        coordinates.erase(std::unique(coordinates.begin(), coordinates.end()), coordinates.end());
        const auto index = [&](const X &x)
        {
            if (!(coordinates.front() < x))
            {
                return std::size_t{0};
            }
            if (coordinates.back() < x)
            {
                return coordinates.size();
            }
            auto offset = std::size_t{0};
            for (auto n = coordinates.size(); n > 1; n -= n / 2)
            {
                const auto step = n / 2;
                offset += (coordinates[offset + step] < x) ? step : 0;
            }
            return offset + 1;
        };
        std::vector<std::size_t> points;
        points.reserve(end - begin);
        for (auto t = begin; t < end; ++t)
        {
            points.push_back(index(queries_[t]));
        }

        SpatialTree tree(functions_, coordinates);
        const auto answer = [&](std::size_t t)
        {
            tree.query(points[t - begin], answers[t]);
        };
        std::vector<Range> middle;
        // 最初から有効な関数は、消える時刻ごとにつないで逆順に処理する。
        std::vector<id_type> heads(end - begin + 1, kEmpty), next(functions_.size());
        // 時間順の走査では、同時に消える関数だけを一緒に扱う。
        // 終了時刻の違う関数が重なるときは短い区間を直接評価し、残りを時間木へ送る。
        auto time = begin, until = begin;
        for (id_type id = 0; id < functions_.size(); ++id)
        {
            const auto &record = functions_[id];
            const auto last = std::min(record.finish, q);
            if (last - record.start < kShort)
            {
                continue;
            }
            if (record.start == begin)
            {
                next[id] = heads[last - begin];
                heads[last - begin] = id;
                continue;
            }
            if (record.start < until && last != until && last - record.start < 2 * kBlock)
            {
                direct(record, record.start, last, answers);
                continue;
            }
            const auto left = record.domain ? index(record.domain->first) : 0;
            const auto right = record.domain ? index(record.domain->second) : coordinates.size();
            if (left == right)
            {
                continue;
            }
            if (record.start >= until || last == until)
            {
                // 次の組を始める前に、今の組の照会を済ませて一括で戻す。
                if (last != until)
                {
                    while (time < until)
                    {
                        answer(time++);
                    }
                    tree.restart(last != end);
                    time = record.start;
                    until = last;
                }
                while (time < record.start)
                {
                    answer(time++);
                }
                tree.add(left, right, id);
            }
            else
            {
                const auto a = (record.start + kBlock - 1) / kBlock;
                const auto b = last / kBlock;
                direct(record, record.start, a * kBlock, answers);
                direct(record, b * kBlock, last, answers);
                middle.push_back({id, left, right, a, b});
            }
        }
        while (time < until)
        {
            answer(time++);
        }
        tree.reset(false);
        for (auto t = end; t > begin; --t)
        {
            for (auto id = heads[t - begin]; id != kEmpty; id = next[id])
            {
                const auto &domain = functions_[id].domain;
                const auto left = domain ? index(domain->first) : 0;
                const auto right = domain ? index(domain->second) : coordinates.size();
                if (left != right)
                {
                    tree.add(left, right, id);
                }
            }
            answer(t - 1);
        }
        if (!middle.empty())
        {
            tree.reset(true);
            solve_blocks(tree, middle, end / kBlock, answer);
        }
        return answers;
    }

private:
    static constexpr std::size_t kOngoing = std::numeric_limits<std::size_t>::max();
    static constexpr id_type kEmpty = std::numeric_limits<id_type>::max();

    struct Record
    {
        Function function;
        std::optional<std::pair<X, X>> domain;
        std::size_t start;
        std::size_t finish;
    };

    static_assert(std::is_copy_constructible_v<X>);
    static_assert(std::is_copy_constructible_v<Record> || std::is_nothrow_move_constructible_v<Record>);

    class SpatialTree
    {
    public:
        SpatialTree(const std::vector<Record> &records, const std::vector<X> &coordinates)
            : records_(records), x_(coordinates), base_(std::bit_ceil(coordinates.size())), nodes_(2 * base_, kEmpty)
        {
        }

        void restart(bool rollback)
        {
            roll_back(0);
            rollback_ = rollback;
        }

        void reset(bool rollback)
        {
            journal_.clear();
            std::ranges::fill(nodes_, kEmpty);
            rollback_ = rollback;
        }

        [[nodiscard]] std::size_t snapshot() const noexcept
        {
            return journal_.size();
        }

        void roll_back(std::size_t before) noexcept
        {
            while (journal_.size() > before)
            {
                const auto [node, old] = journal_.back();
                nodes_[node] = old;
                journal_.pop_back();
            }
        }

        void add(std::size_t first, std::size_t last, id_type id)
        {
            // 完全二分木の余りの葉には最後の照会座標を割り当てる。
            if (last == x_.size())
            {
                if (first == 0)
                {
                    add_line(1, 0, base_, id);
                    return;
                }
                last = base_;
            }
            auto a = base_ + first, b = base_ + last;
            for (std::size_t width = 1; a < b; width *= 2, a /= 2, b /= 2)
            {
                if (a & 1)
                {
                    add_line(a++, first, first + width, id);
                    first += width;
                }
                if (b & 1)
                {
                    add_line(--b, last - width, last, id);
                    last -= width;
                }
            }
        }

        void query(std::size_t point, std::optional<value_type> &best) const
        {
            for (auto node = base_ + point; node; node /= 2)
            {
                if (nodes_[node] != kEmpty)
                {
                    consider(best, eval(nodes_[node], point));
                }
            }
        }

    private:
        [[nodiscard]] value_type eval(id_type id, std::size_t point) const
        {
            return records_[id].function(x_[std::min(point, x_.size() - 1)]);
        }

        void write(std::size_t node, id_type id)
        {
            if (rollback_)
            {
                journal_.emplace_back(node, nodes_[node]);
            }
            nodes_[node] = id;
        }

        void add_line(std::size_t node, std::size_t left, std::size_t right, id_type id)
        {
            auto current = nodes_[node];
            if (current == kEmpty)
            {
                write(node, id);
                return;
            }
            const bool left_wins = eval(id, left) < eval(current, left);
            const bool right_wins = eval(id, right - 1) < eval(current, right - 1);
            if (left_wins == right_wins)
            {
                if (left_wins)
                {
                    write(node, id);
                }
                return;
            }

            const auto middle = left + (right - left) / 2;
            const bool center_wins = eval(id, middle) < eval(current, middle);
            if (center_wins)
            {
                write(node, id);
                id = current;
            }
            if (left_wins != center_wins)
            {
                add_line(2 * node, left, middle, id);
            }
            else
            {
                add_line(2 * node + 1, middle, right, id);
            }
        }

        const std::vector<Record> &records_;
        const std::vector<X> &x_;
        std::size_t base_;
        bool rollback_ = false;
        std::vector<id_type> nodes_;
        std::vector<std::pair<std::size_t, id_type>> journal_;
    };

    static constexpr std::size_t kBlock = 64;
    static constexpr std::size_t kShort = 8;

    struct Range
    {
        id_type id;
        std::size_t left, right, first, last;
    };

    static void consider(std::optional<value_type> &best, value_type candidate)
    {
        if (!best || candidate < *best)
        {
            best.emplace(std::move(candidate));
        }
    }

    void direct(const Record &record, std::size_t first, std::size_t last, std::vector<std::optional<value_type>> &answers) const
    {
        for (auto t = first; t < last; ++t)
        {
            const auto &x = queries_[t];
            if (!record.domain || (!(x < record.domain->first) && x < record.domain->second))
            {
                consider(answers[t], record.function(x));
            }
        }
    }

    // 時間木の葉は kBlock 個の連続した照会。端数は direct で処理済み。
    template <class Answer>
    static void solve_blocks(SpatialTree &tree, const std::vector<Range> &ranges, std::size_t blocks, Answer answer)
    {
        const auto capacity = std::vector<std::size_t>().max_size();
        const auto base = detail::offline_li_chao_time_base(blocks, capacity);
        std::vector<std::size_t> offsets(2 * base + 1);
        const auto split = [&](const Range &r, auto visit)
        {
            auto l = base + r.first, h = base + r.last;
            for (; l < h; l /= 2, h /= 2)
            {
                if (l & 1)
                {
                    visit(l++);
                }
                if (h & 1)
                {
                    visit(--h);
                }
            }
        };
        for (const auto &r : ranges)
        {
            split(r, [&](auto node)
                  {
                      detail::offline_li_chao_add_count(offsets[node], 1, capacity);
                  });
        }
        for (std::size_t i = 1; i < offsets.size(); ++i)
        {
            detail::offline_li_chao_add_count(offsets[i], offsets[i - 1], capacity);
        }
        // 累積した終端を右から埋める。処理後の offsets は各節点の先頭を指す。
        std::vector<std::size_t> ids(offsets.back());
        for (auto i = ranges.size(); i > 0; --i)
        {
            split(ranges[i - 1], [&](auto node)
                  {
                      ids[--offsets[node]] = i - 1;
                  });
        }

        const auto search = [&](const auto &visit, std::size_t node) -> void
        {
            const auto before = tree.snapshot();
            for (auto i = offsets[node]; i < offsets[node + 1]; ++i)
            {
                const auto &r = ranges[ids[i]];
                tree.add(r.left, r.right, r.id);
            }
            if (node < base)
            {
                visit(visit, 2 * node);
                visit(visit, 2 * node + 1);
            }
            // 区間を割り当てた葉だけが有効な照会範囲内にある。
            else if (tree.snapshot() != 0)
            {
                const auto first = (node - base) * kBlock;
                for (auto t = first; t < first + kBlock; ++t)
                {
                    answer(t);
                }
            }
            tree.roll_back(before);
        };
        search(search, 1);
    }

    id_type add(Function function, std::optional<std::pair<X, X>> domain)
    {
        const auto id = functions_.size();
        functions_.push_back({std::move(function), std::move(domain), queries_.size(), kOngoing});
        return id;
    }

    std::vector<Record> functions_;
    std::vector<X> queries_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
