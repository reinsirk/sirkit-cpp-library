#ifndef SIRKIT_DYNAMIC_STEINER_SUBTREE_DEFINED
#define SIRKIT_DYNAMIC_STEINER_SUBTREE_DEFINED

class DynamicSteinerSubtree
{
public:
    DynamicSteinerSubtree(int n, std::span<const std::pair<int, int>> edges, int root = 0)
        : layout_(n, edges, root), marks_(n > kWordBits ? n : 0), vertices_(marks_.size()), incoming_(layout_.size(), -1), gaps_(static_cast<int>(marks_.size()))
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (layout_.component_count() > 1)
        {
            throw std::invalid_argument("DynamicSteinerSubtree: expected a connected tree");
        }
#endif
        if (n > 0 && n <= kWordBits)
        {
            build_paths(n);
        }
    }

    DynamicSteinerSubtree(const DynamicSteinerSubtree &) = default;
    DynamicSteinerSubtree(DynamicSteinerSubtree &&) noexcept = default;

    DynamicSteinerSubtree &operator=(DynamicSteinerSubtree other) noexcept
    {
        swap_members(other);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return layout_.size();
    }

    // order_index は範囲の検査に使う。マークの有無は元の頂点番号で参照する。
    [[nodiscard]] bool marked(int v) const
    {
        static_cast<void>(layout_.order_index(v));
        return incoming_[v] != -1;
    }

    void set_marked(int v, bool marked = true)
    {
        const int i = layout_.order_index(v);
        if ((incoming_[v] != -1) != marked)
        {
            update_mark(i, v, marked);
        }
    }

    bool toggle(int v)
    {
        const int i = layout_.order_index(v);
        const bool activate = incoming_[v] == -1;
        update_mark(i, v, activate);
        return activate;
    }

    [[nodiscard]] int steiner_vertices() const
    {
        return layout_.empty() ? 0 : total_;
    }

    [[nodiscard]] int steiner_vertices(int v, int root) const
    {
        const auto [left, right] = layout_.subtree_range(v);
        const int root_index = layout_.order_index(root);
        if (v == root || total_ == 0)
        {
            return total_;
        }
        if (root_index < left || right <= root_index)
        {
            if (right - left == 1)
            {
                return incoming_[v] != -1;
            }
            if (!paths_.empty())
            {
                return small_count(active_ & range(left, right));
            }
            const auto first = marks_.next(left);
            if (!first || *first >= static_cast<std::size_t>(right))
            {
                return 0;
            }
            return count(static_cast<int>(*first), static_cast<int>(*marks_.prev(right - 1)));
        }
        const int distance = layout_.depth_of(root) - layout_.depth_of(v);
        const int excluded = layout_.kth_ancestor(root, static_cast<std::uint64_t>(distance - 1));
        const auto [a, b] = layout_.subtree_range(excluded);
        if (!paths_.empty())
        {
            return small_count(active_ & ~range(a, b));
        }
        const int first = next(b);
        if (a <= first && first < b)
        {
            return 0;
        }
        return count(first, prev(a - 1));
    }

private:
    using Mask = std::uint64_t;
    static constexpr int kWordBits = std::numeric_limits<Mask>::digits;

    static Mask range(int left, int right)
    {
        return (~Mask{0} << left) & (~Mask{0} >> (kWordBits - right));
    }

    void build_paths(int n)
    {
        // 位置 j の頂点とその祖先に対応するビットを立てる。根のビットも含む。
        paths_.resize(n);
        for (int v = 0; v < n; ++v)
        {
            const auto [l, r] = layout_.subtree_range(v);
            for (int j = l; j < r; ++j)
            {
                paths_[j] |= Mask{1} << l;
            }
        }
    }

    int small_count(Mask mask) const
    {
        if ((mask & (mask - 1)) == 0)
        {
            return mask != 0;
        }
        // 連続してマークした各区間の先頭から根までの道を加える。
        // 最初と最後の道が重なる部分は全点に共通なので除く。
        const Mask common = paths_[std::countr_zero(mask)] & paths_[std::bit_width(mask) - 1];
        Mask joined = mask;
        for (Mask starts = mask & ~(mask << 1); starts != 0; starts &= starts - 1)
        {
            joined |= paths_[std::countr_zero(starts)];
        }
        return 1 + std::popcount(joined ^ common);
    }

    void swap_members(DynamicSteinerSubtree &other) noexcept
    {
        layout_.swap(other.layout_);
        std::swap(marks_, other.marks_);
        vertices_.swap(other.vertices_);
        incoming_.swap(other.incoming_);
        gaps_.swap(other.gaps_);
        std::swap(total_, other.total_);
        paths_.swap(other.paths_);
        std::swap(active_, other.active_);
    }

    // ここからはマークが 1 個以上あるときの巡回順。位置 i も探索に含める。
    int prev(int i) const
    {
        auto p = marks_.prev(i);
        if (!p)
        {
            p = marks_.prev(size());
        }
        return static_cast<int>(*p);
    }

    int next(int i) const
    {
        auto p = marks_.next(i);
        if (!p)
        {
            p = marks_.next(0);
        }
        return static_cast<int>(*p);
    }

    // u から v へ向かう道で親から子へ下る辺の本数。
    int gap(int u, int v) const
    {
        return layout_.depth_of(v) - layout_.depth_of(layout_.get(u, v));
    }

    void assign(int i, int v, int value)
    {
        const int delta = value - incoming_[v];
        if (delta != 0)
        {
            incoming_[v] = value;
            gaps_.add(i, delta);
            total_ += delta;
        }
    }

    int count(int first, int last) const
    {
        if (first == last)
        {
            return 1;
        }
        // 先頭に入る辺数は使わず、末尾から先頭までの道で巡回を閉じる。
        const int length = first < last ? gaps_.sum(first + 1, last + 1) : total_ - 1 - gaps_.sum(last + 1, first + 1);
        return length + gap(vertices_[last], vertices_[first]) + 1;
    }

    void update_mark(int i, int v, bool activate)
    {
        if (!paths_.empty())
        {
            incoming_[v] = activate ? 0 : -1;
            active_ ^= Mask{1} << i;
            total_ = small_count(active_);
        }
        else
        {
            update_cycle(i, v, activate);
        }
    }

    void update_cycle(int i, int v, bool activate)
    {
        // 追加前または削除後の集合から、v の直前の u と直後の w を探す。
        if (activate)
        {
            incoming_[v] = 0;
            vertices_[i] = v;
        }
        else
        {
            marks_.erase(i);
        }
        if (marks_.empty())
        {
            total_ = activate ? 1 : 0;
        }
        else
        {
            const int u = vertices_[prev(i)];
            const int j = next(i);
            const int w = vertices_[j];
            // 追加時は w の値を先に置き換え、削除時は v の値を先に消す。
            // この順なら更新中も部分木の頂点数は n を超えない。
            if (activate)
            {
                assign(j, w, gap(v, w));
                assign(i, v, gap(u, v));
            }
            else
            {
                assign(i, v, 0);
                assign(j, w, gap(u, w));
            }
        }
        if (activate)
        {
            marks_.insert(i);
        }
        else
        {
            incoming_[v] = -1;
        }
    }

    LCA layout_;
    HierarchicalBitset marks_;
    // マークのある位置から頂点番号を引く。未マークの位置は参照しない。
    std::vector<int> vertices_;
    // 頂点ごとに直前のマークから下る辺数を持つ。未マークは -1。
    // 1 ワードに収まる木ではマークの有無だけを 0 と -1 で区別する。
    std::vector<int> incoming_;
    // sum は非 const のメンバーだが、ここでは値を読み出すだけ。
    mutable FenwickTree<int> gaps_;
    int total_ = 0; // 木全体の答え
    std::vector<Mask> paths_;
    Mask active_ = 0;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
