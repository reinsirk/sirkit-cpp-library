#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef SIRKIT_PERSISTENT_LI_CHAO_TREE_DEFINED
#define SIRKIT_PERSISTENT_LI_CHAO_TREE_DEFINED

template <std::signed_integral T = std::int64_t>
class PersistentLiChaoTree
{
    using Index = std::size_t;
    using Unsigned = std::make_unsigned_t<T>;

public:
    struct Line
    {
        T slope;
        T intercept;
    };

    class Version
    {
        friend class PersistentLiChaoTree;

    public:
        Version() = default;

    private:
        explicit Version(Index index)
            : index_(index)
        {
        }

        Index index_ = 0;
    };

    explicit PersistentLiChaoTree(std::vector<T> coordinates)
        : xs_(std::move(coordinates))
    {
        if (!std::ranges::is_sorted(xs_))
        {
            if constexpr (detail::RadixInteger<T>)
            {
                RadixSort(xs_);
            }
            else
            {
                std::ranges::sort(xs_);
            }
        }
        xs_.erase(std::unique(xs_.begin(), xs_.end()), xs_.end());
        if (xs_.size() >= 256)
        {
            // 座標を同じ幅の区間に分け、各区間に属する座標の添字を累積和で求める。
            const auto top = static_cast<Unsigned>(static_cast<Unsigned>(xs_.back()) - static_cast<Unsigned>(xs_.front()));
            const auto bits = std::min<Index>(15, std::bit_width(xs_.size() / 16));
            shift_ = std::bit_width(top) - std::min<Index>(std::bit_width(top), bits);
            blocks_.resize(Bucket(xs_.back()) + 2);
            for (const auto x : xs_)
            {
                ++blocks_[Bucket(x) + 1];
            }
            for (Index i = 1; i < blocks_.size(); ++i)
            {
                blocks_[i] += blocks_[i - 1];
            }
        }
    }

    // 書き込み済みの節点は不変。コピー先が追加する節点には新しい配列を使う。
    PersistentLiChaoTree(const PersistentLiChaoTree &other)
        : xs_(other.xs_), blocks_(other.blocks_), shift_(other.shift_), nodes_(other.nodes_), slots_(other.node_count()), entries_(other.entries_)
    {
    }
    PersistentLiChaoTree(PersistentLiChaoTree &&other) noexcept
        : xs_(std::move(other.xs_)), blocks_(std::move(other.blocks_)), shift_(other.shift_), nodes_(std::move(other.nodes_)), cursor_(std::exchange(other.cursor_, nullptr)),
          free_(std::exchange(other.free_, 0)), slots_(std::exchange(other.slots_, 0)),
          next_page_(std::exchange(other.next_page_, 16)), entries_(std::move(other.entries_))
    {
    }

    PersistentLiChaoTree &operator=(PersistentLiChaoTree other) noexcept
    {
        xs_.swap(other.xs_);
        blocks_.swap(other.blocks_);
        std::swap(shift_, other.shift_);
        nodes_.swap(other.nodes_);
        std::swap(cursor_, other.cursor_);
        std::swap(free_, other.free_);
        std::swap(slots_, other.slots_);
        std::swap(next_page_, other.next_page_);
        entries_.swap(other.entries_);
        return *this;
    }

    [[nodiscard]] Index node_count() const
    {
        return slots_ - free_;
    }

    [[nodiscard]] auto snapshot(Version version) const
    {
        CheckVersion(version);
        PersistentLiChaoTree copy(xs_);
        if (const Node *root = Root(version))
        {
            const Node *new_root = CopySubtree(root, copy);
            copy.entries_.back().root = new_root;
        }
        const Version result(copy.entries_.size());
        return std::pair{std::move(copy), result};
    }

    Version add_line(Version version, Line line)
    {
        CheckVersion(version);
        if (xs_.empty())
        {
            return {};
        }
        const auto *root = Root(version);
        if (root && root->line && !CanImprove(line, root->line, 0, xs_.size()))
        {
            return version;
        }
        return Update(version, 0, xs_.size(), line);
    }

    Version add_segment(Version version, T left, T right, Line line)
    {
        CheckVersion(version);
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right)
        {
            throw std::invalid_argument("PersistentLiChaoTree: reversed segment");
        }
#endif
        if (xs_.empty())
        {
            return {};
        }
        return Update(version, LowerBound(left), LowerBound(right), line);
    }

    std::optional<T> get(Version version, T x) const
    {
        CheckVersion(version);
        const Node *node = Root(version);
        if (!node)
        {
            return std::nullopt;
        }
#if defined(__GNUC__) || defined(__clang__)
        __builtin_prefetch(node);
#endif
        const Index position = LowerBound(x);
        if (position == xs_.size() || xs_[position] != x)
        {
            return std::nullopt;
        }
        Index from = 0;
        Index to = xs_.size();

        T best = std::numeric_limits<T>::max();
        bool found = false;
        while (node)
        {
            const auto &current = *node;
            if (current.line)
            {
                const T y = Evaluate(current.line, x);
                found = true;
                best = std::min(best, y);
            }
            const Index mid = from + (to - from) / 2;
            const bool left = position < mid;
            node = left ? current.left : current.right;
            from = left ? from : mid;
            to = left ? mid : to;
        }
        if (!found)
        {
            return std::nullopt;
        }
        return best;
    }

private:
    struct Node
    {
        Index line;
        const Node *left;
        const Node *right;
    };

    // 新しい版を作った直線と、その版の根を一緒に保存する。添字 0 は空の版。
    struct Entry
    {
        Line line;
        const Node *root;
    };
    static constexpr Node kEmpty{};
    std::vector<T> xs_;
    std::vector<Index> blocks_;
    unsigned shift_ = 0;
    std::vector<std::shared_ptr<Node[]>> nodes_;
    Node *cursor_ = nullptr;
    Index free_ = 0;
    Index slots_ = 0;
    Index next_page_ = 16;
    std::vector<Entry> entries_;

    // 最小値との差は符号なし整数で取る。両端に T の最小値と最大値があってもよい。
    [[nodiscard]] Index Bucket(T x) const
    {
        return static_cast<Unsigned>(static_cast<Unsigned>(x) - static_cast<Unsigned>(xs_.front())) >> shift_;
    }

    [[nodiscard]] const Node *Root(Version version) const
    {
        return version.index_ ? entries_[version.index_ - 1].root : nullptr;
    }

    [[nodiscard]] T Evaluate(Index line, T x) const
    {
        const auto &[slope, intercept] = entries_[line - 1].line;
        return static_cast<T>(slope * x + intercept);
    }

    // 2直線の差は単調なので、候補に有利な端だけを調べればよい。
    [[nodiscard]] bool CanImprove(Line candidate, Index current, Index first, Index last) const
    {
        const auto x = xs_[candidate.slope > entries_[current - 1].line.slope ? first : last - 1];
        return candidate.slope * x + candidate.intercept < Evaluate(current, x);
    }

    [[nodiscard]] Index LowerBound(T x) const
    {
        if (x <= xs_.front())
        {
            return 0;
        }
        if (xs_.back() < x)
        {
            return xs_.size();
        }
        const T *current = xs_.data();
        Index n = xs_.size();
        if (!blocks_.empty())
        {
            const auto bucket = Bucket(x);
            const auto lo = blocks_[bucket];
            const auto hi = blocks_[bucket + 1];
            if (lo == hi || x <= current[lo])
            {
                return lo;
            }
            current += lo;
            n = hi - lo;
        }
        // x 未満の最後の座標を探す。どちらに進んでも次に調べる区間の長さは同じ。
        for (; n > 1; n -= n / 2)
        {
            const auto half = n / 2;
            current += current[half] < x ? half : 0;
        }
        return static_cast<Index>(current - xs_.data()) + 1;
    }

    // 更新の途中では配列を確保しない。節点のアドレスは次の配列に移っても変わらない。
    void Reserve(Index required)
    {
        if (free_ < required)
        {
            // 次の確保までに半分以上を使えるよう、1回分の上限の2倍を下限にする。
            const Index amount = std::max(2 * required, next_page_);
            nodes_.push_back(std::make_shared_for_overwrite<Node[]>(amount));
            cursor_ = nodes_.back().get();
            slots_ = node_count() + amount;
            free_ = amount;
            next_page_ = std::min<Index>(8192, next_page_ * 2);
        }
    }

    const Node *Store(Node node)
    {
        *cursor_ = node;
        --free_;
        return cursor_++;
    }

    // 1つの版の節点は木をなす。その版から見える直線だけを新しい木に写す。
    const Node *CopySubtree(const Node *node, PersistentLiChaoTree &copy) const
    {
        if (!node)
        {
            return nullptr;
        }
        const Node *left = CopySubtree(node->left, copy);
        const Node *right = CopySubtree(node->right, copy);
        Index line = 0;
        if (node->line)
        {
            copy.entries_.push_back({entries_[node->line - 1].line, nullptr});
            line = copy.entries_.size();
        }
        copy.Reserve(1);
        return copy.Store({line, left, right});
    }

    const Node *InsertLine(const Node *id, Index candidate, Index from, Index to)
    {
        Node next = id ? *id : kEmpty;
        if (next.line == 0)
        {
            next.line = candidate;
            return Store(next);
        }
        const auto strictly_better = [&](Index at)
        {
            return Evaluate(candidate, xs_[at]) < Evaluate(next.line, xs_[at]);
        };
        const bool wins_left = strictly_better(from);
        const bool wins_right = strictly_better(to - 1);
        if (!wins_left && !wins_right)
        {
            return id;
        }
        if (wins_left && wins_right)
        {
            next.line = candidate;
            return Store(next);
        }
        const Index mid = from + (to - from) / 2;
        const bool wins_mid = strictly_better(mid);
        if (wins_mid)
        {
            std::swap(next.line, candidate);
        }
        const bool left = wins_left != wins_mid;
        const Node *&child = left ? next.left : next.right;
        const Node *before = child;
        child = left ? InsertLine(before, candidate, from, mid)
                     : InsertLine(before, candidate, mid, to);
        if (!wins_mid && child == before)
        {
            return id;
        }
        return Store(next);
    }

    const Node *InsertSegment(const Node *id, Index line, Index from, Index to, Index first, Index last)
    {
        if (first <= from && to <= last)
        {
            return InsertLine(id, line, from, to);
        }
        const Node old = id ? *id : kEmpty;
        if (old.line && !CanImprove(entries_[line - 1].line, old.line, std::max(from, first), std::min(to, last)))
        {
            return id;
        }
        Node next = old;
        const Index mid = from + (to - from) / 2;
        if (first < mid)
        {
            next.left = InsertSegment(old.left, line, from, mid, first, last);
        }
        if (last > mid)
        {
            next.right = InsertSegment(old.right, line, mid, to, first, last);
        }
        if (next.left == old.left && next.right == old.right)
        {
            return id;
        }
        return Store(next);
    }

    Version Update(Version version, Index first, Index last, Line line)
    {
        if (first == last)
        {
            return version;
        }
        // 区間の境界上と、分解した各区間への直線追加で複製する節点を数える。
        const Index depth = std::bit_width(xs_.size() - 1) + 1;
        const bool full = first == 0 && last == xs_.size();
        Reserve(full ? depth : 2 * depth * (depth + 1));
        const auto *before = Root(version);
        entries_.push_back({line, nullptr});
        const Node *root = full ? InsertLine(before, entries_.size(), 0, xs_.size())
                                : InsertSegment(before, entries_.size(), 0, xs_.size(), first, last);
        if (root == before)
        {
            entries_.pop_back();
            return version;
        }
        entries_.back().root = root;
        return Version(entries_.size());
    }

    void CheckVersion([[maybe_unused]] Version version) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (version.index_ > entries_.size())
        {
            throw std::out_of_range("PersistentLiChaoTree: invalid version");
        }
#endif
    }
};

#endif
