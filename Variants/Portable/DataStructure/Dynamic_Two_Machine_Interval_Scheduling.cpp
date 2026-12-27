// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Dynamic_Two_Machine_Interval_Scheduling.cpp
// 参考（2台の貪欲法と遷移の表現、補題3.2）: https://hexagonmath.org/2612.06588v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_two_machine_interval_scheduling.md
//
// API一覧
// DynamicTwoMachineIntervalScheduling(intervals={}, capacity=INT_MAX): 同じ性能の2台へ半開区間を割り当てる。
// 初期m件を入力順のIDで登録する。定員は省略可。構築はO((m+1)log(m+2))時間。
// 端点はint64_tでleft<right。重複可。端点で接する区間は同じ台で選べる。
// nはこれまでに同時に登録した最大件数。平方分割でO(n+1)領域。コピーはO(n+1)時間、移動構築はO(1)時間。
// insert(left,right): 登録してIDを返す。erase(id): 削除する。各償却O(√(n+1) log(n+2))時間。IDは再利用する。
// size(), capacity(), contains(id): 登録数、定員、IDの登録状態を返す。各O(1)時間。
// max_count(): 全体から選べる最大件数を返す。O(1)時間。
// max_count(left,right): [left,right)に収まる区間から選べる最大件数を返す。O(√(n+1) log(n+2))時間。
// schedule(), schedule(left,right): 最大件数kを達成するID列を各台で時刻順に返す。
// 全体の復元はO(1+k log(2+n/(k+1)))時間。範囲指定ではさらにO(log(n+2))時間。
// SKIP_RUNTIME_CHECKS時は登録でleft<right、照会でleft<=right、削除で登録中のIDを呼び出し側が保証する。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_TWO_MACHINE_INTERVAL_SCHEDULING_DEFINED
#define SIRKIT_DYNAMIC_TWO_MACHINE_INTERVAL_SCHEDULING_DEFINED

class DynamicTwoMachineIntervalScheduling
{
    using Time = std::int64_t;
    static constexpr Time kFirst = std::numeric_limits<Time>::min();
    static constexpr Time kLast = std::numeric_limits<Time>::max();
    static constexpr int kLive = -2;

    struct Slot
    {
        Time finish;
        int next;
    };

    struct Job
    {
        Time left;
        Time right;
        int id;

        bool operator<(const Job &other) const
        {
            return std::pair{right, id} < std::pair{other.right, other.id};
        }
    };

    struct State
    {
        Time x = kFirst;
        Time y = kFirst;
        int count = 0;
    };

    // 開始時刻の最大値をブロック間とブロック内の木に持ち、選べる予約のない部分を飛ばす。
    struct MaxTree
    {
        std::vector<Time> tree;

        void reserve(std::size_t size)
        {
            tree.reserve(2 * std::bit_ceil(size));
        }

        void build(std::size_t size, auto left)
        {
            const std::size_t base = std::bit_ceil(size);
            tree.assign(2 * base, kFirst);
            for (std::size_t i = 0; i < size; ++i)
            {
                tree[base + i] = left(i);
            }
            for (std::size_t i = base - 1; i; --i)
            {
                tree[i] = std::max(tree[i * 2], tree[i * 2 + 1]);
            }
        }

        void set(std::size_t i, Time value)
        {
            i += tree.size() / 2;
            tree[i] = value;
            while ((i >>= 1) > 0)
            {
                tree[i] = std::max(tree[i * 2], tree[i * 2 + 1]);
            }
        }

        // 左から条件を満たす葉を列挙する。emitでstartが上がれば以降の枝刈りにも使う。
        // 節点iの処理後は i+1 の末尾の0をすべて除き、未訪問の右部分木に移る。1なら終了。
        template <class Visitor>
        bool visit(const Time &start, std::size_t size, Visitor &emit) const
        {
            const std::size_t base = tree.size() / 2;
            if (!size)
            {
                return true;
            }
            std::size_t i = 1;
            do
            {
                if (tree[i] >= start)
                {
                    if (i < base)
                    {
                        i *= 2;
                        continue;
                    }
                    if (i - base >= size)
                    {
                        return true;
                    }
                    if (!emit(i - base))
                    {
                        return false;
                    }
                }
                ++i;
                i >>= std::countr_zero(i);
            } while (i > 1);
            return true;
        }
    };

    struct Step
    {
        Time limit;
        Time time;
        int count;
        int position = -1; // 1点を共有するブロックに限り、選んだ予約の位置を持つ。
    };

    // 入力の上限を降順に並べる。先頭の上限を超えるときは時刻を変えず0件。
    struct Map
    {
        std::vector<Step> table;

        Step at(std::size_t pos, Time t) const
        {
            return pos ? table[pos - 1] : Step{t, t, 0};
        }

        Step descend(std::size_t &cursor, Time t) const
        {
            while (cursor < table.size() && table[cursor].limit >= t)
            {
                ++cursor;
            }
            return at(cursor, t);
        }

        Step query(Time t) const
        {
            if (table.empty() || t > table.front().limit)
            {
                return {t, t, 0};
            }
            if (t <= table.back().limit)
            {
                return table.back();
            }
            const auto it = std::partition_point(table.begin(), table.end(), [t](const Step &s) { return s.limit >= t; });
            return at(it - table.begin(), t);
        }

        void assign(Time until, Step s)
        {
            while (!table.empty() && table.back().limit <= until)
            {
                table.pop_back();
            }
            if (table.empty() || table.back().time != s.time || table.back().count != s.count)
            {
                table.push_back({until, s.time, s.count});
            }
        }
    };

    struct Block
    {
        Time max_left = kFirst;
        Time finish = kFirst;
        std::vector<Job> jobs;
        Map f;
        Map g;
        MaxTree bounds;
        State after;

        void build()
        {
            max_left = jobs.back().left; // 最後の予約だけで共通部分が空と分かる場合がある。
            if (max_left < jobs.front().right)
            {
                for (const Job &job : jobs)
                {
                    max_left = std::max(max_left, job.left);
                }
            }
            finish = jobs.back().right;
            f.table.clear();
            g.table.clear();
            if (max_left < jobs.front().right)
            {
                // 全予約が1点を共有する。開始時刻の最大値と2番目の値が更新されたときだけ記録する。
                Time first = jobs.front().left;
                Time second = kFirst;
                f.table.push_back({first, jobs.front().right, 1, 0});
                for (std::size_t i = 1; i < jobs.size(); ++i)
                {
                    const Job &job = jobs[i];
                    if (i > 1 && job.left <= second)
                    {
                        continue;
                    }
                    if (i == 1 || second < first)
                    {
                        second = std::min(first, job.left);
                        g.table.push_back({second, job.right, 1, static_cast<int>(i)});
                        if (second == max_left)
                        {
                            break;
                        }
                    }
                    if (first < job.left)
                    {
                        first = job.left;
                        f.table.push_back({first, job.right, 1, static_cast<int>(i)});
                    }
                }
                std::ranges::reverse(f.table);
                std::ranges::reverse(g.table);
                return;
            }
            bounds.build(jobs.size(), [&](std::size_t i) { return jobs[i].left; });
            max_left = bounds.tree[1];
            // Fは1台の貪欲法、Gは2台を同じ時刻から動かしたときのF以外の分。
            std::size_t a = 0, b = 0;
            for (auto it = jobs.rbegin(); it != jobs.rend(); ++it)
            {
                const Time left = it->left;
                auto first = f.descend(a, it->right);
                auto diag = g.descend(b, it->right);
                auto i = f.table.size();
                while (i > 0 && f.table[i - 1].limit < left)
                {
                    --i;
                }
                if (i > 0)
                {
                    --i;
                }
                // t <= left に対する H_r(t)。時刻も件数も一致する部分は G(t) をそのまま使う。
                ++diag.count;
                for (; i < f.table.size(); ++i)
                {
                    const auto s = f.table[i];
                    if (s.time != first.time)
                    {
                        g.assign(std::min(s.limit, left), s);
                    }
                    else if (s.count != first.count)
                    {
                        g.assign(std::min(s.limit, left), diag);
                    }
                }
                ++first.count;
                f.assign(left, first);
            }
            // 入力時刻は最初の終了時刻e以下。上限がe以上の項目は、上限が最小のものだけ残す。
            // 最後に書き換えたのはe未満の上限だけなので、aとbはそのまま使える。
            if (a > 1)
            {
                f.table.erase(f.table.begin(), f.table.begin() + (a - 1));
            }
            if (b > 1)
            {
                g.table.erase(g.table.begin(), g.table.begin() + (b - 1));
            }
        }

        State apply(State input) const
        {
            if (max_left < input.x)
            {
                return input;
            }
            const auto p = f.query(input.x);
            auto q = input.y <= p.limit ? p : f.query(input.y); // 同じ項目を引くなら再探索を省く。
            // 終了時刻が等しければ、最後の予約IDが違っても補題3.2で2台目の結果をGから求める。
            if (p.time == q.time)
            {
                q = g.query(p.count == q.count ? input.x : input.y);
            }
            return {std::min(p.time, q.time), std::max(p.time, q.time), input.count + p.count + q.count};
        }
    };

    int score_ = 0;
    int size_ = 0;
    int free_ = -1;
    int capacity_;
    std::size_t width_ = 8;
    std::vector<Slot> slots_;
    std::vector<Block> blocks_;
    MaxTree bounds_;
    Block scratch_;

    static void check(Time left, Time right, bool window)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (window ? left > right : left >= right)
        {
            throw std::invalid_argument("DynamicTwoMachineIntervalScheduling: invalid interval");
        }
#else
        (void)left;
        (void)right;
        (void)window;
#endif
    }

    // 終了時刻が2台とも更新前と一致したら、後続ブロックの採用件数は変わらない。
    void propagate(std::size_t first, std::size_t last, State former)
    {
        auto state = first ? blocks_[first - 1].after : State{};
        for (std::size_t i = first; i < blocks_.size(); ++i)
        {
            auto &block = blocks_[i];
            if (i >= last)
            {
                former = block.after;
                score_ -= former.count;
            }
            state.count = 0;
            state = block.apply(state);
            score_ += state.count;
            block.after = state;
            if (i + 1 >= last && former.x == state.x && former.y == state.y)
            {
                break;
            }
        }
    }

    void refresh()
    {
        bounds_.build(blocks_.size(), [&](std::size_t i) { return blocks_[i].max_left; });
    }

    // 2Bを超えたら分割し、削除後にB/2を下回ったら隣と合わせる。Bの倍増時は全体を組み直さない。
    // scratch_ と second で準備し、ブロック数の増加に必要な確保が済んでから登録状態を変える。
    void update(Job job, bool adding)
    {
        auto pos = std::lower_bound(blocks_.begin(), blocks_.end(), job,
                                    [](const Block &b, const Job &j) { return b.jobs.back() < j; });
        std::size_t i = pos - blocks_.begin();
        if (i == blocks_.size() && i > 0)
        {
            --i;
        }
        std::size_t take = blocks_.empty() ? 0 : 1;
        if (!adding && blocks_.size() > 1 && blocks_[i].jobs.size() <= width_ / 2)
        {
            if (i)
            {
                --i;
            }
            take = 2;
        }
        auto &jobs = scratch_.jobs;
        jobs.clear();
        for (std::size_t j = i; j < i + take; ++j)
        {
            jobs.insert(jobs.end(), blocks_[j].jobs.begin(), blocks_[j].jobs.end());
        }
        const auto here = std::lower_bound(jobs.begin(), jobs.end(), job);
        if (adding)
        {
            jobs.insert(here, job);
        }
        else
        {
            jobs.erase(here);
        }
        const std::size_t put = jobs.empty() ? 0 : jobs.size() > 2 * width_ ? 2 : 1;
        Block second;
        if (put == 2)
        {
            auto mid = jobs.begin() + jobs.size() / 2;
            second.jobs.assign(mid, jobs.end());
            second.build();
            jobs.erase(mid, jobs.end());
        }
        if (put > 0)
        {
            scratch_.build();
        }
        const State former = take ? blocks_[i + take - 1].after : State{};
        int old_score = 0;
        for (std::size_t j = i; j < i + take; ++j)
        {
            old_score += blocks_[j].after.count;
        }
        if (put > take)
        {
            bounds_.reserve(blocks_.size() + 1);
            blocks_.emplace(blocks_.begin() + i);
        }
        else if (put < take)
        {
            blocks_.erase(blocks_.begin() + i);
        }
        if (put > 0)
        {
            std::swap(blocks_[i], scratch_);
        }
        if (put == 2)
        {
            blocks_[i + 1] = std::move(second);
        }
        if (put != take)
        {
            refresh();
        }
        else
        {
            for (std::size_t j = i; j < i + put; ++j)
            {
                bounds_.set(j, blocks_[j].max_left);
            }
        }
        score_ -= old_score;
        propagate(i, i + put, former);
    }

    void grow()
    {
        if (static_cast<std::uint64_t>(size_) > 4 * std::uint64_t{width_} * width_)
        {
            width_ *= 2;
        }
    }

    void swap(DynamicTwoMachineIntervalScheduling &other) noexcept
    {
        std::swap(score_, other.score_);
        std::swap(size_, other.size_);
        std::swap(capacity_, other.capacity_);
        std::swap(free_, other.free_);
        std::swap(width_, other.width_);
        slots_.swap(other.slots_);
        blocks_.swap(other.blocks_);
        std::swap(bounds_, other.bounds_);
        std::swap(scratch_, other.scratch_);
    }

public:
    explicit DynamicTwoMachineIntervalScheduling(std::span<const std::pair<Time, Time>> intervals = {},
                                                int capacity = std::numeric_limits<int>::max())
        : capacity_(capacity)
    {
        if (capacity < 0 || intervals.size() > static_cast<std::size_t>(capacity))
        {
            throw std::length_error("DynamicTwoMachineIntervalScheduling: invalid capacity");
        }
        std::vector<Job> jobs;
        jobs.reserve(intervals.size());
        slots_.reserve(intervals.size());
        for (auto [left, right] : intervals)
        {
            check(left, right, false);
            slots_.push_back({right, kLive});
            jobs.push_back({left, right, size_++});
            grow();
        }
        std::sort(jobs.begin(), jobs.end());
        for (std::size_t i = 0; i < jobs.size(); i += width_)
        {
            auto &block = blocks_.emplace_back();
            block.jobs.assign(jobs.begin() + i, jobs.begin() + std::min(i + width_, jobs.size()));
            block.build();
        }
        refresh();
        propagate(0, blocks_.size(), {});
    }

    DynamicTwoMachineIntervalScheduling(const DynamicTwoMachineIntervalScheduling &) = default;

    DynamicTwoMachineIntervalScheduling(DynamicTwoMachineIntervalScheduling &&other) noexcept
        : capacity_(other.capacity_)
    {
        swap(other);
    }

    DynamicTwoMachineIntervalScheduling &operator=(DynamicTwoMachineIntervalScheduling other) noexcept
    {
        swap(other);
        return *this;
    }

    int size() const noexcept
    {
        return size_;
    }

    int capacity() const noexcept
    {
        return capacity_;
    }

    bool contains(int id) const noexcept
    {
        return 0 <= id && static_cast<std::size_t>(id) < slots_.size() && slots_[id].next == kLive;
    }

    int insert(Time left, Time right)
    {
        check(left, right, false);
        if (size_ == capacity_)
        {
            throw std::length_error("DynamicTwoMachineIntervalScheduling: full");
        }
        const int id = free_ < 0 ? size_ : free_;
        if (free_ < 0)
        {
            slots_.push_back({right, kLive});
        }
        try
        {
            update({left, right, id}, true);
        }
        catch (...)
        {
            if (free_ < 0)
            {
                slots_.pop_back();
            }
            throw;
        }
        if (free_ >= 0)
        {
            free_ = slots_[id].next;
            slots_[id] = {right, kLive};
        }
        ++size_;
        grow();
        return id;
    }

    void erase(int id)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!contains(id))
        {
            throw std::out_of_range("DynamicTwoMachineIntervalScheduling: inactive ID");
        }
#endif
        update({0, slots_[id].finish, id}, false);
        slots_[id].next = free_;
        free_ = id;
        --size_;
    }

    int max_count() const noexcept
    {
        return score_;
    }

    int max_count(Time left, Time right) const
    {
        check(left, right, true);
        State state{left, left};
        auto it = std::partition_point(blocks_.begin(), blocks_.end(),
                                       [left](const Block &b) { return b.finish <= left; });
        const auto first = it;
        for (; it != blocks_.end(); ++it)
        {
            const Block &block = *it;
            if (block.finish <= right && (it != first || block.jobs.front().right >= left))
            {
                state = block.apply(state);
                continue;
            }
            for (const Job &job : block.jobs)
            {
                if (job.right > right)
                {
                    return state.count;
                }
                if (job.left >= state.x)
                {
                    if (job.left < state.y)
                    {
                        state.x = state.y;
                    }
                    state.y = job.right;
                    ++state.count;
                }
            }
        }
        return state.count;
    }

    std::array<std::vector<int>, 2> schedule() const
    {
        return schedule(kFirst, kLast);
    }

    // 全終了時刻が照会範囲内なら空き時刻の違いで減る採用数は高々2件。密なブロックは直接調べる。
    // 全予約が1点を共有するときは、1件目はF(x)、2件目はF(y)かG(x)から直接復元できる。
    std::array<std::vector<int>, 2> schedule(Time left, Time right) const
    {
        check(left, right, true);
        std::array<std::vector<int>, 2> result;
        State state{left, left};
        int earlier = 0;
        const bool whole = left == kFirst && right == kLast;
        if (whole)
        {
            result[0].reserve(score_);
            result[1].reserve(score_);
        }
        auto choose = [&](const Job &job)
        {
            if (job.left < state.y)
            {
                state.x = state.y;
                earlier ^= 1;
            }
            state.y = job.right;
            result[earlier ^ 1].push_back(job.id);
        };
        auto emit = [&](std::size_t b)
        {
            const Block &block = blocks_[b];
            if (static_cast<std::size_t>(block.after.count) > block.jobs.size() / 8 &&
                block.jobs.front().right >= left && block.finish <= right)
            {
                for (const Job &job : block.jobs)
                {
                    if (job.left >= state.x)
                    {
                        choose(job);
                    }
                }
                return true;
            }
            auto accept = [&](std::size_t i)
            {
                const Job &job = block.jobs[i];
                if (job.right > right)
                {
                    return false;
                }
                choose(job);
                return true;
            };
            if (block.max_left < block.jobs.front().right)
            {
                const auto first = block.f.query(state.x);
                const auto second = first.limit >= state.y ? block.g.query(state.x) : block.f.query(state.y);
                return accept(first.position) && (!second.count || accept(second.position));
            }
            return block.bounds.visit(state.x, block.jobs.size(), accept);
        };
        bounds_.visit(state.x, blocks_.size(), emit);
        return result;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
