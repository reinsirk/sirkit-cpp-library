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
