#ifndef SIRKIT_DSU_ON_TREE_DEFINED
#define SIRKIT_DSU_ON_TREE_DEFINED

class DsuOnTree
{
public:
    explicit DsuOnTree(std::span<const int> parents)
    {
        const int n = detail::checked_subtree_interval_size(parents.size());
        for (int v = 0; v < n; ++v)
        {
            if (parents[v] < -1 || parents[v] >= v)
            {
                // 親が先に現れない場合は、閉路と範囲も検査する既存のDFSを使う。
                *this = DsuOnTree(SubtreeIntervals(parents));
                return;
            }
        }

        // 親が先なら、逆順に集計するだけで部分木の大きさと重い子を求められる。
        struct Subtree
        {
            int size = 1;
            int heavy = -1;
        };
        std::vector<Subtree> info(n);
        for (int v = n; v > 0;)
        {
            --v;
            const int p = parents[v];
            if (p != -1)
            {
                auto &parent = info[p];
                parent.size += info[v].size;
                if (parent.heavy == -1 || info[parent.heavy].size <= info[v].size)
                {
                    parent.heavy = v;
                }
            }
        }

        order_.resize(n);
        steps_.resize(n);
        int next_root = 0;
        for (int v = 0; v < n; ++v)
        {
            const int p = parents[v];
            const auto [count, heavy] = info[v];
            const bool keep = count < 0;
            const int length = keep ? -count : count;
            int first;
            if (p == -1)
            {
                first = next_root;
                next_root += length;
            }
            else if (keep)
            {
                first = info[p].heavy;
            }
            else
            {
                info[p].size -= length;
                first = info[p].size;
            }
            const int end = first + length;
            int light_begin = first + 1;
            if (heavy != -1)
            {
                light_begin += info[heavy].size;
                info[heavy].size = -info[heavy].size;
            }
            order_[first] = v;
            steps_[first] = {light_begin, keep ? ~end : end};
            // 配置済みの頂点では、sizeを軽い子に割り当てる区間の右端に、
            // heavyを重い子の開始位置に使う。重い子には大きさの符号で印を付ける。
            info[v] = {end, first + 1};
        }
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
        traverse<false>(add, remove, answer);
    }

    template <typename Add, typename Reset, typename Answer>
    void run_with_reset(Add &&add, Reset &&reset, Answer &&answer) const
    {
        traverse<true>(add, reset, answer);
    }

private:
    template <bool ResetAll, typename Add, typename Clear, typename Answer>
    void traverse(Add &add, Clear &clear, Answer &answer) const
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
                if constexpr (ResetAll)
                {
                    std::invoke(clear);
                }
                else
                {
                    for (int j = i; j < end; ++j)
                    {
                        std::invoke(clear, order_[j]);
                    }
                }
            }
        }
    }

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
