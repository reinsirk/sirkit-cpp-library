// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Segment_Tree_Divide_Conquer.cpp
// 参考: https://atcoder.jp/contests/abc363/editorial/10451
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/segment_tree_divide_conquer.md
//
// API一覧
// SegmentTreeDivideConquer<Event>(time_count): 時刻0以上T=time_count未満を扱う。T>=0。O(1)時間・領域。
// add(left, right, event): [left,right)で有効な操作を登録する。0<=left<=right<=T、空区間は無視する。償却O(1)時間。
// time_count(), size(): 時刻数と登録件数Nを返す。各O(1)時間。reserve(n), clear(): 予約、時刻数を保ち全件削除。O(N+1)時間。
// run(apply, undo, answer): apply(event)を逆順にundo(event)またはundo()で取り消す。
// run_with_rollback(snapshot, apply, rollback, answer): snapshot()の戻り値をrollbackに渡してまとめて戻す。
// 両実行ともanswer(t)を時刻順に各1回呼ぶ。eventはconst Event&。操作の適用順は不定。取り消しは例外を送出しないこと。
// 実行はコールバックの費用を除きO(1+T+N log(T+1))時間、O(1+T+N)作業領域。登録は保持する。
// Eventはコピー構築可能またはムーブ構築がnoexcept。操作の保存・移動・破棄は1件O(1)として計算する。
// コピーはO(N+1)時間・領域で独立。移動構築はO(1)時間で移動元の時刻数を保ち、登録件数を0にする。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <functional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SEGMENT_TREE_DIVIDE_CONQUER_DEFINED
#define SIRKIT_SEGMENT_TREE_DIVIDE_CONQUER_DEFINED

template <class Event>
class SegmentTreeDivideConquer
{
    static_assert(std::is_object_v<Event> && (std::is_copy_constructible_v<Event> || std::is_nothrow_move_constructible_v<Event>));

    struct Interval
    {
        int left, right;
        Event event;
    };

    using Batch = std::span<const Interval *const>;
    int times_;
    std::vector<Interval> intervals_;

    template <class F>
    struct OnExit
    {
        F restore;

        ~OnExit() noexcept
        {
            restore();
        }
    };

    template <class Save, class Apply, class Restore, class Answer>
    void execute(Save &save, Apply &apply, Restore &restore, Answer &answer) const
    {
        if (intervals_.empty())
        {
            for (int t = 0; t < times_; ++t)
            {
                std::invoke(answer, t);
            }
            return;
        }

        // 開始時刻で数え上げソートする。end[t]は、時刻tまでに始まる操作の総数。
        std::vector<std::size_t> end(times_);
        for (const auto &interval : intervals_)
        {
            ++end[interval.left];
        }
        std::size_t offset = 0;
        for (auto &value : end)
        {
            const std::size_t count = value;
            value = offset;
            offset += count;
        }
        std::vector<const Interval *> order(intervals_.size());
        for (const auto &interval : intervals_)
        {
            order[end[interval.left]++] = &interval;
        }

        // [first,end[l])は今から適用する候補。祖先で適用中の操作は含まない。
        // [l,r)から戻る際、rで引き続き有効な操作をend[r-1]の直前に集める。
        auto visit = [&](auto &self, int l, int r, std::size_t first) -> std::size_t
        {
            std::size_t split = first;
            for (std::size_t i = first; i < end[l]; ++i)
            {
                if (order[i]->right >= r)
                {
                    std::swap(order[i], order[split++]);
                }
            }

            auto descend = [&]
            {
                // 途中で操作の集合が変わらない区間は葉まで降りなくてよい。
                if (split == end[r - 1])
                {
                    for (int t = l; t < r; ++t)
                    {
                        std::invoke(answer, t);
                    }
                    return split;
                }
                const int m = l + (r - l) / 2;
                const auto middle = self(self, l, m, split);
                return self(self, m, r, middle);
            };
            if (split == first)
            {
                return descend();
            }

            std::size_t next;
            {
                const Batch batch(order.data() + first, split - first);
                auto token = std::invoke(save);
                std::size_t applied = 0;
                // applyやanswerが例外を送出しても、完了した分を巻き戻す。
                OnExit guard{[&] { restore(std::move(token), batch.first(applied)); }};
                for (; applied < batch.size(); ++applied)
                {
                    std::invoke(apply, batch[applied]->event);
                }
                next = descend();
            }
            // next >= split。後ろから詰めて未処理の項目を上書きしない。
            while (split > first)
            {
                const Interval *item = order[--split];
                if (item->right > r)
                {
                    order[--next] = item;
                }
            }
            return next;
        };
        visit(visit, 0, times_, 0);
    }

public:
    explicit SegmentTreeDivideConquer(int time_count) : times_(time_count)
    {
        if (time_count < 0)
        {
            throw std::length_error("SegmentTreeDivideConquer: negative time count");
        }
    }

    SegmentTreeDivideConquer(const SegmentTreeDivideConquer &) requires std::is_copy_constructible_v<Event> = default;
    SegmentTreeDivideConquer(SegmentTreeDivideConquer &&other) noexcept : times_(other.times_)
    {
        intervals_.swap(other.intervals_);
    }

    SegmentTreeDivideConquer &operator=(SegmentTreeDivideConquer other) noexcept
    {
        std::swap(times_, other.times_);
        intervals_.swap(other.intervals_);
        return *this;
    }

    int time_count() const noexcept
    {
        return times_;
    }

    std::size_t size() const noexcept
    {
        return intervals_.size();
    }

    void reserve(std::size_t n)
    {
        intervals_.reserve(n);
    }

    void clear() noexcept
    {
        intervals_.clear();
    }

    void add(int left, int right, Event event)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > times_)
        {
            throw std::out_of_range("SegmentTreeDivideConquer: interval");
        }
#endif
        if (left != right)
        {
            intervals_.emplace_back(left, right, std::move_if_noexcept(event));
        }
    }

    template <class Apply, class Undo, class Answer>
    void run(Apply &&apply, Undo &&undo, Answer &&answer) const
    {
        auto save = [] { return 0; };
        auto restore = [&](int, Batch batch)
        {
            for (auto it = batch.rbegin(); it != batch.rend(); ++it)
            {
                if constexpr (std::is_invocable_v<Undo &, const Event &>)
                {
                    std::invoke(undo, (*it)->event);
                }
                else
                {
                    std::invoke(undo);
                }
            }
        };
        execute(save, apply, restore, answer);
    }

    template <class Snapshot, class Apply, class Rollback, class Answer>
    void run_with_rollback(Snapshot &&snapshot, Apply &&apply, Rollback &&rollback, Answer &&answer) const
    {
        auto restore = [&](auto &&token, Batch)
        {
            std::invoke(rollback, std::move(token));
        };
        execute(snapshot, apply, restore, answer);
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
