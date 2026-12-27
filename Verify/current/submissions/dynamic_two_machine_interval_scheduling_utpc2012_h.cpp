#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 857d0d8ec8f524e8b78b7b401a6fb8932ac8ac92c0b43b48fa6c7c690b9b19fd
// Verify: https://atcoder.jp/contests/utpc2012/tasks/utpc2012_08
// Submission: https://atcoder.jp/contests/utpc2012/submissions/81714565

// Library: DataStructure/Dynamic_Two_Machine_Interval_Scheduling.cpp
// SPDX-License-Identifier: CC0-1.0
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

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    std::size_t n = 0, q = 0;
    verify_in >> n >> q;
    // 同じ仕事を2件ずつ登録すれば、各台で1台の最適解をそのまま選べる。
    // 逆にどちらの台も単独の最適件数を超えられない。
    std::vector<std::pair<std::int64_t, std::int64_t>> jobs(2 * n);
    for (std::size_t i = 0; i < n; ++i)
    {
        verify_in >> jobs[i].first >> jobs[i].second;
        jobs[n + i] = jobs[i];
    }
    const sirkit::DynamicTwoMachineIntervalScheduling index(jobs);
    for (std::size_t i = 0; i < q; ++i)
    {
        std::int64_t left = 0, right = 0;
        verify_in >> left >> right;
        const int both = index.max_count(left, right);
        if (both % 2 != 0)
        {
            return 1;
        }
        verify_out << both / 2 << '\n';
    }
}
