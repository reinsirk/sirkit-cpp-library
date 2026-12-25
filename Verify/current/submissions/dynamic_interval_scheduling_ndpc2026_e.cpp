#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 4391dc37926c07b4428ad00ec1b14e17351b5382991cdf1fd4f8b28e5db82378
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://atcoder.jp/contests/ndpc/tasks/ndpc2026_e
// Submission: https://atcoder.jp/contests/ndpc/submissions/81641103

// Library: DataStructure/Dynamic_Interval_Scheduling.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://github.com/iwiwi/algorithm-proofs/tree/main/07-Exact-dynamic-interval-scheduling-with-polylogarithmic-update-time
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_interval_scheduling.md
//
// API一覧
// 1台で重ならない半開区間を最大個数選ぶ。端点はint64_tでleft<right。同じ区間や端点で接する区間も登録できる。
// DynamicIntervalScheduling(capacity, intervals={}): 定員n>=1、初期m<=n個を入力順のIDで登録する。O((m+1)log(n+1))時間。
// insert(left,right): 登録してIDを返す。erase(id): 指定したIDを削除する。削除したIDは再利用する。各償却O(log^3(n+1))時間。
// size(), capacity(), contains(id): 登録数、定員、IDの登録状態を返す。各O(1)時間。
// max_count(): 全体で選べる最大個数を返す。O(1)時間。
// max_count(left,right): [left,right)に収まる区間から選べる最大個数を返す。O(log^2(n+1))時間。
// schedule(), schedule(left,right): 全体または指定範囲で最大個数kを達成するID列を時刻順に返す。O((k+1)log(n+1))時間。
// 更新中もO(n)領域。コピーはO(n log(n+1))時間、移動構築はO(1)時間。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_INTERVAL_SCHEDULING_DEFINED
#define SIRKIT_DYNAMIC_INTERVAL_SCHEDULING_DEFINED

class DynamicIntervalScheduling
{
    using Time = std::int64_t;
    static constexpr Time kFirst = std::numeric_limits<Time>::min();
    static constexpr int kLive = -2;

    struct Slot
    {
        Time finish;
        int next;
    };

    struct Key
    {
        Time finish;
        int id;
        auto operator<=>(const Key &) const = default;
    };

    struct Job
    {
        Key key;
        Time start;
    };

    // 葉は終了時刻とIDの組。削除時にも葉と分割位置を残す。
    struct Region
    {
        const Region *left, *right;
        Time finish;
        int id;
        unsigned size;

        Region() = default;

        Region(const Region *a, const Region *b, Key key, unsigned leaves)
            : left(a), right(b), finish(key.finish), id(key.id), size(leaves)
        {
        }

        Key split() const
        {
            return {finish, id};
        }
    };

    struct Result
    {
        Time finish;
        int count;
        bool operator==(const Result &) const = default;
    };

    // 区間ごとに一定の遷移をAVL木で持つ。stampは各部分木にある最新の印の世代。
    // 選べる個数が2未満の部分はkShortでまとめ、照会時に最初の区間を探す。
    struct Run
    {
        Result first;
        int height, stamp;
    };

    struct Fork : Run
    {
        const Run *left, *right;
        Time split;
        Result last;
    };

    static constexpr Run kShort{{0, 0}, 1, -1};

    // 高さ1の葉はRunそのもの、それより高い節点だけがFork。
    static const Fork *fork_of(const Run *map)
    {
        return static_cast<const Fork *>(map);
    }

    static Result tail(const Run *map)
    {
        return map->height == 1 ? map->first : fork_of(map)->last;
    }

    // 一つの世代までの登録状況を、終了時刻順に分割した領域ごとに保持する。
    // stampはその領域に残る最新の世代、batch_finishはその世代の最大終了時刻。
    struct Page
    {
        const Page *left, *right;
        const Run *map;
        Time min_finish, max_start, batch_finish;
        int stamp, id;
    };

    struct Frame
    {
        const Page *root;
        int stamp;
    };

    // 固定長のブロックを所有し、追記時にも既存の節点を移動しない。
    // 更新が失敗したら、この更新で確保した部分だけを巻き戻す。
    template <class T>
    struct Pool
    {
        static constexpr std::size_t kBlock = 128;
        std::vector<std::unique_ptr<T[]>> blocks;
        std::size_t size = 0;

        const T *append(T item)
        {
            const auto index = size % kBlock;
            if (index == 0)
            {
                blocks.push_back(std::make_unique_for_overwrite<T[]>(kBlock));
            }
            T *slot = blocks.back().get() + index;
            *slot = item;
            ++size;
            return slot;
        }

        void rewind(std::size_t mark)
        {
            size = mark;
            while (blocks.size() > (mark + kBlock - 1) / kBlock)
            {
                blocks.pop_back();
            }
        }
    };

    struct Storage
    {
        Pool<Region> regions;
        Pool<Page> pages;
        Pool<Run> runs;
        Pool<Fork> forks;

        std::size_t size() const
        {
            return regions.size + pages.size + runs.size + forks.size;
        }
    };

    struct State
    {
        const Region *region = nullptr;
        std::vector<Frame> frames;
        std::size_t fresh_size = 0;
        int age = 0;

        const Page *root() const
        {
            return frames.empty() ? nullptr : frames.back().root;
        }
    };

    int capacity_;
    int size_ = 0;
    int free_ = -1;
    std::vector<Slot> slots_;
    Storage storage_;
    State state_;

    // 隣り合う葉どうしの遷移が異なると分かっているときのAVL木の連結。
    const Run *branch(const Run *left, Time split, const Run *right)
    {
        return storage_.forks.append({{left->first, 1 + std::max(left->height, right->height), std::max(left->stamp, right->stamp)},
                                      left, right, split, tail(right)});
    }

    const Run *balance(const Run *left, Time split, const Run *right)
    {
        if (left->height > right->height + 1)
        {
            const auto *a = fork_of(left);
            if (a->left->height >= a->right->height)
            {
                return branch(a->left, a->split, branch(a->right, split, right));
            }
            const auto *b = fork_of(a->right);
            return branch(branch(a->left, a->split, b->left), b->split, branch(b->right, split, right));
        }
        if (right->height > left->height + 1)
        {
            const auto *a = fork_of(right);
            if (a->right->height >= a->left->height)
            {
                return branch(branch(left, split, a->left), a->split, a->right);
            }
            const auto *b = fork_of(a->left);
            return branch(branch(left, split, b->left), b->split, branch(b->right, a->split, a->right));
        }
        return branch(left, split, right);
    }

    const Run *join(const Run *left, Time split, const Run *right)
    {
        if (left->height > right->height + 1)
        {
            const auto *a = fork_of(left);
            return balance(a->left, a->split, join(a->right, split, right));
        }
        if (right->height > left->height + 1)
        {
            const auto *a = fork_of(right);
            return balance(join(left, split, a->left), a->split, a->right);
        }
        return branch(left, split, right);
    }

    static const Run *edge(const Run *root, bool last)
    {
        while (root->height != 1)
        {
            const auto *node = fork_of(root);
            root = last ? node->right : node->left;
        }
        return root;
    }

    // 端の葉を取り除き、残りの木と、取り除いた葉との境界を返す。
    std::pair<const Run *, Time> pop(const Run *root, bool last)
    {
        const auto *node = fork_of(root);
        const Run *child = last ? node->right : node->left;
        if (child->height == 1)
        {
            return {last ? node->left : node->right, node->split};
        }
        const auto [rest, cut] = pop(child, last);
        const auto *map = last ? balance(node->left, node->split, rest) : balance(rest, node->split, node->right);
        return {map, cut};
    }

    // 遷移が等しい境界では、新しい世代の印をその遷移の全区間に広げる。
    const Run *fuse(const Run *left, Time split, const Run *right)
    {
        if (tail(left) != right->first)
        {
            return join(left, split, right);
        }
        const int a = edge(left, true)->stamp;
        const int b = edge(right, false)->stamp;
        if (a > b || (a == b && left->height >= right->height))
        {
            if (right->height == 1)
            {
                return left;
            }
            const auto [rest, cut] = pop(right, false);
            return join(left, cut, rest);
        }
        if (left->height == 1)
        {
            return right;
        }
        const auto [rest, cut] = pop(left, true);
        return join(rest, cut, right);
    }

    std::pair<const Run *, const Run *> split(const Run *map, Time x)
    {
        if (map->height == 1)
        {
            return {map, map};
        }
        const auto *node = fork_of(map);
        if (x == node->split)
        {
            return {node->left, node->right};
        }
        if (x < node->split)
        {
            const auto [a, b] = split(node->left, x);
            return {a, b == node->left ? map : join(b, node->split, node->right)};
        }
        const auto [a, b] = split(node->right, x);
        return {a == node->right ? map : join(node->left, node->split, a), b};
    }

    static Result lookup(const Run *map, Time x)
    {
        while (map->height != 1)
        {
            const auto *node = fork_of(map);
            map = x < node->split ? node->left : node->right;
        }
        return map->first;
    }

    // (-count, finish) の辞書順で初めて目標に達する入力。0件・1件は同じ印で表す。
    static Time lower_bound(const Run *map, int count, Time finish)
    {
        Time begin = kFirst;
        while (map->height != 1)
        {
            const auto *node = fork_of(map);
            const auto left = tail(node->left);
            if (left.count < count || (left.count == count && left.finish >= finish))
            {
                map = node->left;
            }
            else
            {
                begin = node->split;
                map = node->right;
            }
        }
        return begin;
    }

    static std::optional<Time> paint_in(const Run *map, int stamp, Time a, Time b)
    {
        if (map->stamp != stamp)
        {
            return std::nullopt;
        }
        if (map->height == 1)
        {
            return map->first.finish;
        }
        const auto *node = fork_of(map);
        if (a < node->split)
        {
            if (const auto hit = paint_in(node->left, stamp, a, b))
            {
                return hit;
            }
        }
        return b < node->split ? std::nullopt : paint_in(node->right, stamp, a, b);
    }

    static const Run *map_of(const Page *page)
    {
        return page ? page->map : &kShort;
    }

    static const Page *first_job(const Page *page, Time start)
    {
        if (page == nullptr || page->max_start < start)
        {
            return nullptr;
        }
        while (page->id < 0)
        {
            page = page->left && page->left->max_start >= start ? page->left : page->right;
        }
        return page;
    }

    static Result scan(const Page *page, Time start)
    {
        const auto tag = lookup(map_of(page), start);
        if (tag.count >= 2)
        {
            return tag;
        }
        if (start == kFirst && page)
        {
            return {page->min_finish, 1};
        }
        if (const auto *job = first_job(page, start))
        {
            return {job->min_finish, 1};
        }
        return {start, 0};
    }

    // finish 未満に終わる全ての区間を飛ばせる最小の入力。
    static Time skip_before(const Page *page, Time finish)
    {
        if (page->min_finish >= finish)
        {
            return kFirst;
        }
        Time result = kFirst;
        while (page->id < 0)
        {
            if (page->right && page->right->min_finish < finish)
            {
                if (page->left)
                {
                    result = std::max(result, page->left->max_start + 1);
                }
                page = page->right;
            }
            else
            {
                page = page->left;
            }
        }
        return std::max(result, page->max_start + 1);
    }

    static Time inverse(const Page *page, int count, Time finish)
    {
        if (count == 0)
        {
            return page ? std::max(page->max_start + 1, finish) : finish;
        }
        const Run *map = map_of(page);
        if (count == 1)
        {
            return std::max(lower_bound(map, 1, kFirst), skip_before(page, finish));
        }
        return lower_bound(map, count, finish);
    }

    static bool owns(const Page *page, int stamp)
    {
        return page && page->stamp == stamp;
    }

    // この世代の区間を使う走査があれば、両端の結果の間にある終了時刻を一つ返す。
    // 逆は不要で、使わない場合にも条件を満たす時刻を返すことがある。
    static std::optional<Time> witness(const Page *page, int stamp, Time a, Time b, Result first, Result last)
    {
        if (first.count == 0 || !owns(page, stamp))
        {
            return std::nullopt;
        }
        if (first.count >= 2)
        {
            return paint_in(page->map, stamp, a, b);
        }
        if (page->batch_finish < first.finish)
        {
            return std::nullopt;
        }
        if (page->batch_finish <= last.finish)
        {
            return page->batch_finish;
        }
        while (page->id < 0)
        {
            page = owns(page->left, stamp) && page->left->batch_finish >= first.finish ? page->left : page->right;
        }
        return page->min_finish <= last.finish ? std::optional(page->min_finish) : std::nullopt;
    }

    enum class Action
    {
        Keep,
        Clear,
        Paint
    };

    struct Instruction
    {
        Time begin;
        Action action;
        Result result;
    };

    std::vector<Instruction> plan_;
    std::vector<std::pair<Time, Time>> pending_;

    void emit(Time a, Action action, Result result = {})
    {
        if (plan_.empty() || plan_.back().action != action || plan_.back().result != result)
        {
            plan_.push_back({a, action, result});
        }
    }

    // low < high かつ low <= hit <= high。hit + 1 を使う場合は必ず hit < high。
    static Time threshold(Time low, Time hit)
    {
        return low == hit ? hit + 1 : hit;
    }

    // 分割するときだけ右の区間の始点を返す。左の個数を先に固定し、右の境界を逆にたどる。
    std::optional<Time> fresh(const Page *left, const Page *right, int stamp, Time a, Time b, bool paint_all)
    {
        const auto u = scan(left, a);
        const auto v = a == b ? u : scan(left, b);
        if (u.count != v.count)
        {
            return inverse(left, v.count, kFirst);
        }
        const auto x = scan(right, u.finish);
        const auto y = u.finish == v.finish ? x : scan(right, v.finish);
        if (x.count != y.count)
        {
            return inverse(left, u.count, inverse(right, y.count, kFirst));
        }
        const int count = u.count + x.count;
        if (count >= 2)
        {
            std::optional<Time> hit;
            if (paint_all)
            {
                hit = x.finish;
            }
            else if (auto mid = witness(left, stamp, a, b, u, v))
            {
                hit = x.finish == y.finish ? x.finish : scan(right, *mid).finish;
            }
            else
            {
                hit = witness(right, stamp, u.finish, v.finish, x, y);
            }
            if (hit)
            {
                if (x.finish != y.finish)
                {
                    return inverse(left, u.count, inverse(right, x.count, threshold(x.finish, *hit)));
                }
                emit(a, Action::Paint, {x.finish, count});
                return std::nullopt;
            }
        }
        emit(a, Action::Clear);
        return std::nullopt;
    }

    // 削除した区間を選んだ旧走査は、必ず同じ時刻dirtyで終わる。
    std::optional<Time> revise(const Run *old, Time dirty, const Page *left, const Page *right, int stamp, Time a, Time b, bool paint_all)
    {
        const auto u = lookup(old, a);
        if (u.count == 0)
        {
            emit(a, Action::Clear);
            return std::nullopt;
        }
        const auto v = lookup(old, b);
        if (u.count != v.count)
        {
            return lower_bound(old, std::max(1, v.count), kFirst);
        }
        if (dirty < u.finish || v.finish < dirty)
        {
            emit(a, Action::Keep);
            return std::nullopt;
        }
        if (u.finish != v.finish)
        {
            return lower_bound(old, u.count, threshold(u.finish, dirty));
        }
        return fresh(left, right, stamp, a, b, paint_all);
    }

    // 指示の中央で両方の参照元を切る。まとめて適用すれば、同じ経路のコピーを繰り返さずに済む。
    const Run *apply(std::span<const Instruction> plan, int stamp, const Run *old, const Run *base)
    {
        if (plan.size() == 1)
        {
            const auto [begin, action, result] = plan.front();
            if (action == Action::Keep)
            {
                return old;
            }
            if (action == Action::Clear)
            {
                return base;
            }
            return storage_.runs.append({result, 1, stamp});
        }
        const auto mid = plan.size() / 2;
        const auto cut = plan[mid].begin;
        const auto [u, v] = split(old, cut);
        const auto [x, y] = split(base, cut);
        const Run *left = apply(plan.first(mid), stamp, u, x);
        const Run *right = apply(plan.subspan(mid), stamp, v, y);
        return fuse(left, cut, right);
    }

    const Run *compose(const Page *left, const Page *right, const Page *base, int stamp,
                       Time limit, const Page *old, Time dirty)
    {
        if (old)
        {
            const auto first = old->map->first;
            const auto last = tail(old->map);
            // 全て同じ個数なら終了時刻は単調。最大が2個のときも、明示した部分は全て2個。
            if ((first.count == last.count && (dirty < first.finish || last.finish < dirty)) ||
                (first.count == 2 && dirty < first.finish))
            {
                return old->map;
            }
        }
        // 前の世代まででは2個選べなければ、2個以上選ぶ走査は必ずこの世代を使う。
        const bool paint_all = map_of(base) == &kShort;
        plan_.clear();
        Time a = kFirst, b = limit;
        for (;;)
        {
            const auto cut = old ? revise(old->map, dirty, left, right, stamp, a, b, paint_all)
                                 : fresh(left, right, stamp, a, b, paint_all);
            if (cut)
            {
                pending_.emplace_back(*cut, b);
                b = *cut - 1;
                continue;
            }
            if (pending_.empty())
            {
                break;
            }
            a = pending_.back().first;
            b = pending_.back().second;
            pending_.pop_back();
        }
        return apply(plan_, stamp, map_of(old), map_of(base));
    }

    const Page *combine(const Page *left, const Page *right, const Page *base, int stamp,
                        Time limit, const Page *old = nullptr, Time dirty = kFirst)
    {
        if (!owns(left, stamp) && !owns(right, stamp))
        {
            return base;
        }
        const auto min_finish = left ? left->min_finish : right->min_finish;
        const auto max_start = std::max(left ? left->max_start : kFirst, right ? right->max_start : kFirst);
        const auto batch_finish = owns(right, stamp) ? right->batch_finish : left->batch_finish;
        const Run *map = &kShort;
        if (min_finish <= max_start)
        {
            // 左で最初に選べる区間より前に右の全てが始まれば、2個以上の走査は左だけで終わる。
            map = left && (!right || right->max_start < left->min_finish)
                      ? left->map
                      : compose(left, right, base, stamp, limit, old, dirty);
        }
        return storage_.pages.append({left, right, map, min_finish, max_start, batch_finish, stamp, -1});
    }

    static const Page *child(const Page *page, bool right)
    {
        return page == nullptr ? nullptr : right ? page->right : page->left;
    }

    const Page *build(const Region *region, std::span<Job> jobs, const Page *base, int stamp, Time limit)
    {
        if (jobs.empty())
        {
            return base;
        }
        if (region->left == nullptr)
        {
            const auto [key, start] = jobs.front();
            return storage_.pages.append({nullptr, nullptr, &kShort, key.finish, start, key.finish, stamp, key.id});
        }
        const auto mid = std::partition(jobs.begin(), jobs.end(), [&](const Job &job)
        {
            return job.key < region->split();
        });
        const Page *left = build(region->left, {jobs.begin(), mid}, child(base, false), stamp, limit);
        const Page *right = build(region->right, {mid, jobs.end()}, child(base, true), stamp, region->finish);
        return combine(left, right, base, stamp, limit);
    }

    // stamp が負なら全区間、それ以外は指定した世代で追加した区間だけを列挙する。
    static void list(const Page *page, int stamp, std::vector<Job> &jobs)
    {
        if (!page || (stamp >= 0 && page->stamp != stamp))
        {
            return;
        }
        if (page->id >= 0)
        {
            jobs.push_back({{page->min_finish, page->id}, page->max_start});
            return;
        }
        list(page->left, stamp, jobs);
        list(page->right, stamp, jobs);
    }

    static void keys(const Region *region, std::vector<Key> &out)
    {
        if (!region->left)
        {
            out.push_back(region->split());
            return;
        }
        keys(region->left, out);
        keys(region->right, out);
    }

    template <class T, class F>
    const Region *median(std::span<T> jobs, F key)
    {
        if (jobs.size() == 1)
        {
            return storage_.regions.append({nullptr, nullptr, key(jobs.front()), 1});
        }
        const auto mid = jobs.size() / 2;
        const auto *left = median(jobs.first(mid), key);
        const auto *right = median(jobs.subspan(mid), key);
        return storage_.regions.append({left, right, key(jobs[mid]), left->size + right->size});
    }

    // 片方の子に葉が3/4より多く集まる最も上の節点を作り直す。
    // 4(i+1)>3(s+1) と i>=s-floor(s/4) は同値。乗算による桁あふれを避ける。
    const Region *grow(const Region *region, Key key, const Region *&removed)
    {
        const bool right = !(key < region->split());
        const auto *next = right ? region->right : region->left;
        if (next == nullptr || next->size >= region->size - region->size / 4)
        {
            removed = region;
            std::vector<Key> all;
            all.reserve(static_cast<std::size_t>(region->size) + 1);
            keys(region, all);
            all.insert(std::lower_bound(all.begin(), all.end(), key), key);
            return median(std::span(all), [](Key x)
            {
                return x;
            });
        }
        const Region *adjusted = grow(next, key, removed);
        return storage_.regions.append({right ? region->left : adjusted, right ? adjusted : region->right,
                                        region->split(), region->size + 1});
    }

    // 区間の追加前に、各世代の同じ領域だけを新しい分割へ移す。祖先の遷移は変わらない。
    const Page *transport(const Region *old, const Region *region, const Region *removed,
                          const Page *page, const Page *base, int stamp, Time limit)
    {
        if (!owns(page, stamp))
        {
            return base;
        }
        if (old == removed)
        {
            std::vector<Job> jobs;
            list(page, stamp, jobs);
            return build(region, jobs, base, stamp, limit);
        }
        Page copy = *page;
        if (old->left != region->left)
        {
            copy.left = transport(old->left, region->left, removed, page->left, child(base, false), stamp, limit);
        }
        else
        {
            copy.right = transport(old->right, region->right, removed, page->right, child(base, true), stamp, region->finish);
        }
        return copy.left == page->left && copy.right == page->right ? page : storage_.pages.append(copy);
    }

    void prepare(State &state, Key key)
    {
        const auto *leaf = state.region;
        if (leaf == nullptr)
        {
            state.region = storage_.regions.append({nullptr, nullptr, key, 1});
            return;
        }
        while (leaf->left)
        {
            leaf = key < leaf->split() ? leaf->left : leaf->right;
        }
        if (key == leaf->split())
        {
            return;
        }
        const Region *removed = nullptr;
        const auto *region = grow(state.region, key, removed);
        const Page *base = nullptr;
        for (auto &frame : state.frames)
        {
            base = transport(state.region, region, removed, frame.root, base, frame.stamp, kFirst);
            frame.root = base;
        }
        state.region = region;
    }

    // 木を3段下がると葉の個数が半分未満になる。前の世代と共通の部分木では、
    // 前の世代で計算した削除の影響もそのまま使える。
    using Ends = std::array<Time, 1 + 3 * std::numeric_limits<unsigned>::digits>;

    const Page *remove(const Region *region, Key key, const Page *old,
                       const Page *base, int stamp, Time limit, Time *ends)
    {
        if (!owns(old, stamp))
        {
            return base;
        }
        if (!region->left)
        {
            *ends = key.finish;
            return nullptr;
        }
        if (key < region->split())
        {
            const auto *left = remove(region->left, key, old->left, child(base, false), stamp, limit, ends + 1);
            *ends = scan(old->right, ends[1]).finish;
            return combine(left, old->right, base, stamp, limit, old, *ends);
        }
        const auto *right = remove(region->right, key, old->right, child(base, true), stamp, region->finish, ends + 1);
        *ends = ends[1];
        return combine(old->left, right, base, stamp, limit, old, *ends);
    }

    void erase_from_frames(State &state, Key key)
    {
        const Region *region = state.region;
        const Page *leaf = state.root();
        while (region->left)
        {
            const bool right = !(key < region->split());
            region = right ? region->right : region->left;
            leaf = child(leaf, right);
        }
        Ends ends;
        const Page *base = nullptr;
        for (auto &frame : state.frames)
        {
            if (frame.stamp >= leaf->stamp)
            {
                frame.root = remove(state.region, key, frame.root, base, frame.stamp, kFirst, ends.data());
            }
            base = frame.root;
        }
        std::erase_if(state.frames, [](const Frame &frame)
        {
            return !owns(frame.root, frame.stamp);
        });
    }

    // 更新回数の最下位の1ビットを落とすと、新しい世代の直前の時点が分かる。
    // まとめ直す世代は先に取り出し、削除の反映も分割の変更も存続する世代だけに行う。
    void carry(State &state, Job edit, bool insert)
    {
        std::vector<Job> batch;
        const int before = state.age & (state.age - 1);
        while (!state.frames.empty() && state.frames.back().stamp > before)
        {
            const auto frame = state.frames.back();
            state.frames.pop_back();
            list(frame.root, frame.stamp, batch);
        }
        if (insert)
        {
            prepare(state, edit.key);
            batch.push_back(edit);
        }
        else
        {
            const auto it = std::ranges::find(batch, edit.key, &Job::key);
            if (it == batch.end())
            {
                erase_from_frames(state, edit.key);
            }
            else
            {
                batch.erase(it);
            }
        }
        if (!batch.empty())
        {
            const auto *root = build(state.region, batch, state.root(), state.age, kFirst);
            state.frames.push_back({root, state.age});
        }
    }

    // 新しい保管領域にはこの世代の印がある部分だけを移し、残りは移動済みの直前の世代と共有する。
    void extract(const Run *map, int stamp, Time begin)
    {
        if (map->stamp != stamp)
        {
            emit(begin, Action::Clear);
        }
        else if (map->height == 1)
        {
            emit(begin, Action::Paint, map->first);
        }
        else
        {
            const auto *node = fork_of(map);
            extract(node->left, stamp, begin);
            extract(node->right, stamp, node->split);
        }
    }

    const Run *copy_map(const Run *map)
    {
        if (map->height == 1)
        {
            return map == &kShort ? map : storage_.runs.append(*map);
        }
        const Fork *parts = fork_of(map);
        return branch(copy_map(parts->left), parts->split, copy_map(parts->right));
    }

    const Page *copy_page(const Page *page, const Page *base, int stamp)
    {
        if (!owns(page, stamp))
        {
            return base;
        }
        Page copy = *page;
        copy.left = copy_page(page->left, child(base, false), stamp);
        copy.right = copy_page(page->right, child(base, true), stamp);
        if (page->map->stamp != stamp)
        {
            copy.map = map_of(base);
        }
        else if (map_of(base) == &kShort)
        {
            copy.map = copy_map(page->map);
        }
        else
        {
            plan_.clear();
            extract(page->map, stamp, kFirst);
            copy.map = apply(plan_, stamp, &kShort, map_of(base));
        }
        return storage_.pages.append(copy);
    }

    const Region *copy_region(const Region *region)
    {
        Region copy = *region;
        if (region->left)
        {
            copy.left = copy_region(region->left);
            copy.right = copy_region(region->right);
        }
        return storage_.regions.append(copy);
    }

    void compact(State &state)
    {
        DynamicIntervalScheduling next(capacity_);
        state.region = next.copy_region(state.region);
        const Page *base = nullptr;
        for (auto &frame : state.frames)
        {
            base = next.copy_page(frame.root, base, frame.stamp);
            frame.root = base;
        }
        storage_ = std::move(next.storage_);
        state.fresh_size = storage_.size();
    }

    void initialize(std::span<Job> jobs)
    {
        if (jobs.empty())
        {
            return;
        }
        state_.region = median(jobs, [](const Job &job)
        {
            return job.key;
        });
        const auto *root = build(state_.region, jobs, nullptr, 0, kFirst);
        state_.frames.push_back({root, 0});
        state_.fresh_size = storage_.size();
    }

    // 削除済みの葉を全て捨て、編集後の区間を一つの世代にまとめる。
    void restart(Job edit, bool insert)
    {
        std::vector<Job> jobs;
        jobs.reserve(static_cast<std::size_t>(size_) + static_cast<int>(insert));
        list(state_.root(), -1, jobs);
        const auto pos = std::ranges::lower_bound(jobs, edit.key, {}, &Job::key);
        if (insert)
        {
            jobs.insert(pos, edit);
        }
        else
        {
            jobs.erase(pos);
        }
        DynamicIntervalScheduling next(capacity_);
        next.initialize(jobs);
        storage_ = std::move(next.storage_);
        state_ = std::move(next.state_);
    }

    // 定員が大きく実際の登録数が少ないときは、発行済みのID数に応じて再構築を早める。
    // 世代が増え、再構築を償却できる回数を更新済みなら、一つにまとめて以後の修復を減らす。
    void update(Job edit, bool insert)
    {
        const auto limit = std::min(static_cast<unsigned>(capacity_), 2U * static_cast<unsigned>(slots_.size()));
        const int period = static_cast<int>(limit);
        if (state_.age + 1 == period)
        {
            restart(edit, insert);
            return;
        }
        const auto regions = storage_.regions.size;
        const auto pages = storage_.pages.size;
        const auto runs = storage_.runs.size;
        const auto forks = storage_.forks.size;
        State state = state_;
        try
        {
            ++state.age;
            carry(state, edit, insert);
            if ((storage_.size() - state.fresh_size) / 8 >= limit)
            {
                const int min_age = period / (2 * std::bit_width(limit));
                if (state.frames.size() >= 3 && state.age >= min_age)
                {
                    restart(edit, insert);
                    return;
                }
                compact(state);
            }
            state_ = std::move(state);
        }
        catch (...)
        {
            storage_.regions.rewind(regions);
            storage_.pages.rewind(pages);
            storage_.runs.rewind(runs);
            storage_.forks.rewind(forks);
            pending_.clear();
            throw;
        }
    }

    // 開始・終了の境界をまたぐ節点だけ分ける。1個以下しか選べない節点では
    // 入力が遷移の定義域を超えても最初の候補を直接探せる。
    static int within(const Region *region, const Page *page, Time limit, Time &start, Time end)
    {
        if (!page || page->max_start < start || end < page->min_finish)
        {
            return 0;
        }
        if (start <= limit || page->map == &kShort)
        {
            const auto result = scan(page, start);
            if (result.finish <= end)
            {
                start = result.finish;
                return result.count;
            }
            if (result.count == 1)
            {
                return 0;
            }
        }
        const int left = within(region->left, page->left, limit, start, end);
        return left + within(region->right, page->right, region->finish, start, end);
    }

    static void check_window(Time left, Time right)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right)
        {
            throw std::invalid_argument("DynamicIntervalScheduling: reversed window");
        }
#else
        (void)left;
        (void)right;
#endif
    }

    static void check_interval(Time left, Time right)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left >= right)
        {
            throw std::invalid_argument("DynamicIntervalScheduling: empty or reversed interval");
        }
#else
        (void)left;
        (void)right;
#endif
    }

    void swap(DynamicIntervalScheduling &other) noexcept
    {
        std::swap(capacity_, other.capacity_);
        std::swap(size_, other.size_);
        std::swap(free_, other.free_);
        std::swap(slots_, other.slots_);
        std::swap(storage_, other.storage_);
        std::swap(state_, other.state_);
        std::swap(plan_, other.plan_);
        std::swap(pending_, other.pending_);
    }

public:
    explicit DynamicIntervalScheduling(int capacity, std::span<const std::pair<std::int64_t, std::int64_t>> intervals = {})
        : capacity_(capacity)
    {
        if (capacity < 1 || intervals.size() > static_cast<std::size_t>(capacity))
        {
            throw std::length_error("DynamicIntervalScheduling: invalid capacity");
        }
        std::vector<Job> jobs;
        jobs.reserve(intervals.size());
        slots_.reserve(intervals.size());
        for (const auto &[left, right] : intervals)
        {
            check_interval(left, right);
            slots_.push_back({right, kLive});
            jobs.push_back({{right, size_++}, left});
        }
        std::ranges::sort(jobs, {}, &Job::key);
        initialize(jobs);
    }

    DynamicIntervalScheduling(const DynamicIntervalScheduling &other)
        : capacity_(other.capacity_), size_(other.size_), free_(other.free_), slots_(other.slots_)
    {
        std::vector<Job> jobs;
        jobs.reserve(size_);
        list(other.state_.root(), -1, jobs);
        initialize(jobs);
    }

    DynamicIntervalScheduling(DynamicIntervalScheduling &&other) noexcept
        : capacity_(other.capacity_)
    {
        swap(other);
    }

    DynamicIntervalScheduling &operator=(DynamicIntervalScheduling other) noexcept
    {
        swap(other);
        return *this;
    }

    int capacity() const noexcept
    {
        return capacity_;
    }

    int size() const noexcept
    {
        return size_;
    }

    bool contains(int id) const noexcept
    {
        return 0 <= id && static_cast<std::size_t>(id) < slots_.size() && slots_[id].next == kLive;
    }

    int insert(std::int64_t left, std::int64_t right)
    {
        check_interval(left, right);
        if (size_ == capacity_)
        {
            throw std::length_error("DynamicIntervalScheduling: full");
        }
        const int id = free_ < 0 ? size_ : free_;
        if (free_ < 0)
        {
            slots_.push_back({right, kLive});
        }
        try
        {
            update({{right, id}, left}, true);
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
        return id;
    }

    void erase(int id)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!contains(id))
        {
            throw std::out_of_range("DynamicIntervalScheduling: inactive ID");
        }
#endif
        update({{slots_[id].finish, id}, 0}, false);
        slots_[id].next = free_;
        free_ = id;
        --size_;
    }

    int max_count() const noexcept
    {
        const Page *page = state_.root();
        return page ? std::max(1, page->map->first.count) : 0;
    }

    int max_count(std::int64_t left, std::int64_t right) const
    {
        check_window(left, right);
        return within(state_.region, state_.root(), kFirst, left, right);
    }

    std::vector<int> schedule(std::int64_t left, std::int64_t right) const
    {
        check_window(left, right);
        std::vector<int> result;
        while (const Page *page = first_job(state_.root(), left))
        {
            if (page->min_finish > right)
            {
                break;
            }
            result.push_back(page->id);
            left = page->min_finish;
        }
        return result;
    }

    std::vector<int> schedule() const
    {
        return schedule(kFirst, std::numeric_limits<Time>::max());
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

#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n = 0, m = 0, q = 0;
    verify_in >> n >> m >> q;
    std::vector<std::pair<std::int64_t, std::int64_t>> events(m);
    for (auto &[left, right] : events)
    {
        verify_in >> left >> right;
        ++right;
    }
    const sirkit::DynamicIntervalScheduling schedule(m, events);
    for (int i = 0; i < q; ++i)
    {
        std::int64_t left = 0, right = 0;
        verify_in >> left >> right;
        verify_out << schedule.max_count(left, right + 1) << '\n';
    }
}
