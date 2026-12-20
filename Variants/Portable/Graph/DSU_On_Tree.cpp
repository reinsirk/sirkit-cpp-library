// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/DSU_On_Tree.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dsu_on_tree.md
//
// API一覧
// DsuOnTree(parents): 親配列の森を前処理。頂点は0始まり。根の親は-1。O(n)時間・領域。
// DsuOnTree(intervals): 構築済みのSubtreeIntervalsを共有して前処理。O(n)時間・追加領域。
// size(): 頂点数。O(1)。
// run(add,remove,answer): answer(v)でvの部分木全体が登録されるようにadd(u), remove(u)を呼ぶ。
//   呼び出し前後の集合は空。頂点ごとにanswerを1回呼ぶ。走査順は規定しない。
//   add/removeは逆操作。コールバックがO(1)なら O(n log(n+1)) 時間、O(1) 追加領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBTREE_INTERVALS_DEFINED
#define SIRKIT_SUBTREE_INTERVALS_DEFINED

namespace detail
{
inline int checked_subtree_interval_size(std::size_t size)
{
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("SubtreeIntervals: too many vertices");
    }
    return static_cast<int>(size);
}
}

class SubtreeIntervals
{
public:
    explicit SubtreeIntervals(std::span<const int> parents)
        : data_(std::make_shared<const Data>(parents))
    {
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(order().size());
    }

    [[nodiscard]] std::span<const int> order() const noexcept
    {
        return data_ ? std::span<const int>(data_->order) : std::span<const int>{};
    }

    [[nodiscard]] int index(int vertex) const
    {
        CheckIndex(vertex);
        return data_->first[vertex];
    }

    [[nodiscard]] std::pair<int, int> range(int vertex) const
    {
        const auto start = index(vertex);
        return {start, start + data_->count[vertex]};
    }

    [[nodiscard]] bool contains(int ancestor, int vertex) const
    {
        const auto [left, right] = range(ancestor);
        const auto at = index(vertex);
        return left <= at && at < right;
    }

    [[nodiscard]] int vertex_at(int position) const
    {
        CheckIndex(position);
        return data_->order[position];
    }

private:
    struct Data
    {
        std::vector<int> order;
        std::vector<int> first;
        std::vector<int> count;

        explicit Data(std::span<const int> parents)
        {
            const auto n = detail::checked_subtree_interval_size(parents.size());
            std::vector<int> child(n, -1), next(n, -1), work;
            work.reserve(n);
            for (int v = 0; v < n; ++v)
            {
                const int p = parents[v];
                if (p == -1)
                {
                    work.push_back(v);
                }
                else
                {
                    if (p < 0 || p >= n)
                    {
                        throw std::out_of_range("SubtreeIntervals: parent");
                    }
                    next[v] = child[p];
                    child[p] = v;
                }
            }

            first.resize(n);
            order.reserve(n);
            std::reverse(work.begin(), work.end());
            while (!work.empty())
            {
                const int v = work.back();
                work.pop_back();
                first[v] = static_cast<int>(order.size());
                order.push_back(v);
                for (int w = child[v]; w != -1; w = next[w])
                {
                    work.push_back(w);
                }
            }
            if (order.size() != parents.size())
            {
                throw std::invalid_argument("SubtreeIntervals: cycle");
            }

            count.assign(n, 1);
            for (auto current = order.rbegin(); current != order.rend(); ++current)
            {
                const int parent = parents[*current];
                if (parent != -1)
                {
                    count[parent] += count[*current];
                }
            }
        }
    };

    std::shared_ptr<const Data> data_;

    void CheckIndex([[maybe_unused]] int index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index < 0 || index >= size())
        {
            throw std::out_of_range("SubtreeIntervals: index");
        }
#endif
    }
};
#endif

#ifndef SIRKIT_DSU_ON_TREE_DEFINED
#define SIRKIT_DSU_ON_TREE_DEFINED

class DsuOnTree
{
public:
    explicit DsuOnTree(std::span<const int> parents)
        : DsuOnTree(SubtreeIntervals(parents))
    {
    }

    explicit DsuOnTree(SubtreeIntervals intervals)
    {
        const auto vertices = intervals.order();
        order_.reserve(vertices.size());
        steps_.resize(vertices.size());
        // 先頭から走査手順を確定し、末尾から未処理の部分木の元の区間を積む。
        // 未処理区間は互いに素で、各区間に未登録の頂点が1つ以上あるので重ならない。
        const int n = intervals.size();
        int pending = n;
        for (int root = 0; root < n;)
        {
            const int end = intervals.range(vertices[root]).second;
            steps_[--pending] = {root, end};
            root = end;
            while (pending < n)
            {
                auto [first, last] = steps_[pending++];
                bool keep = false;
                for (;;)
                {
                    // 最大の子だけを手元に残す。候補が交代したら元の候補も軽い子になる。
                    int heavy = first + 1;
                    int largest = 0;
                    for (int i = first + 1; i < last;)
                    {
                        const int next = intervals.range(vertices[i]).second;
                        if (next - i > largest)
                        {
                            if (largest != 0)
                            {
                                steps_[--pending] = {heavy, heavy + largest};
                            }
                            heavy = i;
                            largest = next - i;
                        }
                        else
                        {
                            steps_[--pending] = {i, next};
                        }
                        i = next;
                    }
                    // 新しい順序は親、重い部分木、軽い部分木の順。重い子は終了位置を反転して印を付ける。
                    const int finish = static_cast<int>(order_.size()) + (last - first);
                    order_.push_back(vertices[first]);
                    steps_[order_.size() - 1] = {static_cast<int>(order_.size()) + largest, keep ? ~finish : finish};
                    if (largest == 0)
                    {
                        break;
                    }
                    first = heavy;
                    last = heavy + largest;
                    keep = true;
                }
            }
        }
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(order_.size());
    }

    template <typename Add, typename Remove, typename Answer>
    void run(Add &&add, Remove &&remove, Answer &&answer) const
    {
        // 逆順では軽い部分木を先に処理し、親の直前に重い部分木の集計だけが残る。
        for (int i = size(); i > 0;)
        {
            --i;
            const auto step = steps_[i];
            const int end = step.end < 0 ? ~step.end : step.end;
            int vertex = order_[i];
            std::invoke(add, order_[i]);
            for (int j = step.light_begin; j < end; ++j)
            {
                std::invoke(add, order_[j]);
            }
            std::invoke(answer, vertex);
            if (step.end >= 0)
            {
                for (int j = i; j < end; ++j)
                {
                    std::invoke(remove, order_[j]);
                }
            }
        }
    }

private:
    struct Step
    {
        int light_begin;
        int end;
    };
    std::vector<int> order_;
    std::vector<Step> steps_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
