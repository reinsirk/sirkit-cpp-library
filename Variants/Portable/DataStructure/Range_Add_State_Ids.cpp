// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Add_State_Ids.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_add_state_ids.md
// 参考（Verify問題）: https://yukicoder.me/problems/no/469
//
// API一覧
// RangeAddStateIds(n=0): 長さnの全要素が0の数列を作る。O(1)時間・領域。
// size()/empty(): 要素数と空判定。id(): 現在の数列のID。state_count(): 初期列を含む登録数。各O(1)。
// 同一オブジェクトで数列が等しいときに限りIDが等しい。初期IDは0。新しい数列には順に連番を振る。
// restore(state): 登録済みIDの数列へ戻る。以降のIDも残る。O(1)。コピーは独立。移動元は空。
// add(first,last,delta): 半開区間[first,last)に法2^64で加算し、IDを返す。期待償却O(1+log(n+1))時間。
// q回の更新で追加領域は計O(1+q log(n+1))。履歴の照合や差分木への変換が1回の更新に集中しうる。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ADD_STATE_IDS_DEFINED
#define SIRKIT_RANGE_ADD_STATE_IDS_DEFINED

namespace detail
{
inline std::uint32_t checked_range_add_node_id(std::size_t count)
{
    if (count > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("RangeAddStateIds: node capacity");
    }
    return static_cast<std::uint32_t>(count);
}
}

class RangeAddStateIds
{
public:
    using state_type = std::uint32_t;

    explicit RangeAddStateIds(std::uint64_t n = 0) : size_(n)
    {
    }
    RangeAddStateIds(const RangeAddStateIds &) = default;
    RangeAddStateIds(RangeAddStateIds &&other) noexcept
    {
        swap(other);
    }
    RangeAddStateIds &operator=(RangeAddStateIds other) noexcept
    {
        swap(other);
        return *this;
    }

    [[nodiscard]] std::uint64_t size() const noexcept
    {
        return size_;
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return size_ == 0;
    }
    [[nodiscard]] state_type id() const noexcept
    {
        return current_;
    }
    [[nodiscard]] std::uint64_t state_count() const noexcept
    {
        if (size_ == 1)
        {
            return 1 + scalars_.count();
        }
        if (size_ == 2)
        {
            return 1 + tiny_.count();
        }
        return 1 + (levels_.empty() ? history_.count() : levels_.back().count());
    }

    void restore(state_type state)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (state >= state_count())
        {
            throw std::out_of_range("RangeAddStateIds: state");
        }
#endif
        current_ = state;
        if (size_ == 1)
        {
            tiny_value_[0] = scalars_.value(state);
        }
        if (size_ == 2)
        {
            tiny_value_ = tiny_.value(state);
        }
    }

    state_type add(std::uint64_t first, std::uint64_t last, std::int64_t delta)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (first > last || last > size_)
        {
            throw std::out_of_range("RangeAddStateIds: range");
        }
#endif
        if (first == last || delta == 0)
        {
            return current_;
        }
        // 要素が1個か2個なら数列そのものを辞書のキーにする。
        if (size_ == 1)
        {
            const auto next = tiny_value_[0] + static_cast<Word>(delta);
            current_ = scalars_.intern({next});
            tiny_value_[0] = next;
            return current_;
        }
        current_ = change(first, last, static_cast<Word>(delta));
        return current_;
    }

private:
    using Word = std::uint64_t;
    struct Step
    {
        Word key, left, right, delta;
        state_type parent;
    };
    struct Tiny
    {
        std::array<Word, 2> key;
    };
    struct Node
    {
        Word key;
    };

    static constexpr Word kMultiplier = 0x9e3779b97f4a7c15ULL;
    static Word seed() noexcept
    {
        return (static_cast<Word>(std::chrono::steady_clock::now().time_since_epoch().count()) *
                kMultiplier) |
               Word{1};
    }
    // 単点区間の係数が常に奇数になるように、位置の最下位ビットを残す。
    Word token(Word x) const
    {
        Word a = (x ^ salt_) * kMultiplier;
        a = (a ^ (a >> 31)) * kMultiplier;
        return ((a ^ (a >> 33)) & ~Word{1}) | (x & 1);
    }

    // 各高さに専用の辞書を置く。スロットにはIDだけを入れ、0は空き。
    // キー0のIDは常に0。残りは登録順に1から振り、再配置でも変えない。
    template <class Entry>
    class Index
    {
        using Key = decltype(Entry::key);
        Word mul_ = seed();
        std::vector<Entry> entries_;
        std::vector<state_type> slots_;

        std::size_t position(Key key, const std::vector<state_type> &slots) const
        {
            std::size_t pos = 0;
            const auto shift = std::countr_zero(slots.size());
            if constexpr (std::is_same_v<Key, Word>)
            {
                // 表幅ごとにまとめ、同じ組にある近い整数には異なるスロットを割り当てる。
                const Word group = (key + slots.size() / 2) >> shift;
                pos = static_cast<std::size_t>((group * mul_ >> (64 - shift)) ^ (key * kMultiplier)) &
                      (slots.size() - 1);
            }
            else
            {
                const Word h = key[0] * mul_;
                pos = static_cast<std::size_t>(((h ^ (h >> 32) ^ key[1]) * (kMultiplier ^ (mul_ << 1))) >>
                                               (64 - shift));
            }
            while (slots[pos] && at(slots[pos]).key != key)
            {
                pos = (pos + 1) & (slots.size() - 1);
            }
            return pos;
        }
        void grow()
        {
            const auto capacity = std::max<std::size_t>(8, slots_.size() * 2);
            std::vector<state_type> slots(capacity);
            for (std::size_t i = 0; i < entries_.size(); ++i)
            {
                slots[position(entries_[i].key, slots)] = static_cast<state_type>(i + 1);
            }
            slots_.swap(slots);
        }

    public:
        const Entry &at(state_type id) const
        {
            return entries_[id - 1];
        }
        Word count() const noexcept
        {
            return entries_.size();
        }
        Key value(state_type id) const
        {
            return id ? at(id).key : Key{};
        }
        state_type intern(const Entry &e)
        {
            if (e.key == Key{})
            {
                return 0;
            }
            if (entries_.size() * 2 >= slots_.size())
            {
                grow();
            }
            auto &slot = slots_[position(e.key, slots_)];
            if (!slot)
            {
                const auto id = detail::checked_range_add_node_id(entries_.size() + 1);
                entries_.push_back(e);
                slot = id;
            }
            return slot;
        }
    };

    using Tree = std::vector<Index<Node>>;

    state_type change(Word first, Word last, Word d)
    {
        if (size_ == 2)
        {
            auto next = tiny_value_;
            if (!first)
            {
                next[0] += d;
            }
            if (last == 2)
            {
                next[1] += d;
            }
            const auto result = tiny_.intern({next});
            tiny_value_ = next;
            return result;
        }
        if (!levels_.empty())
        {
            return apply(levels_, current_, first, last, d);
        }
        // 親と同じ区間なら2回分をまとめる。親は新しい状態を最初に作ったときのもの。
        Step step{0, first, last, d, current_};
        if (current_)
        {
            const auto &p = history_.at(current_);
            if (p.left == first && p.right == last)
            {
                step.delta += p.delta;
                step.parent = p.parent;
                if (!step.delta)
                {
                    return p.parent;
                }
            }
        }
        // 異なるキーなら数列も異なる。同じキーだけでは同一と判定できない。
        step.key = history_.value(step.parent) + (token(last) - token(first)) * step.delta;
        const auto old = history_.count();
        const auto candidate = history_.intern(step);
        // 長い照合の総量を抑える。状態を再訪するときも2更新分ずつ貯める。
        credit_ = std::min(credit_ + 2, 2 * (old + 1));
        if (candidate > old)
        {
            return candidate;
        }
        if (candidate)
        {
            const auto &e = history_.at(candidate);
            if (e.parent == step.parent && e.left == first && e.right == last && e.delta == step.delta)
            {
                return candidate;
            }
        }
        if (same(candidate, step))
        {
            return candidate;
        }
        expand();
        return apply(levels_, current_, first, last, d);
    }

    // 2本の履歴を共通祖先までたどり、符号を逆にして境界の増分を照合する。
    // 衝突のほか、予算内に一致を証明できない場合にもfalseを返す。
    bool same(state_type target, const Step &s)
    {
        constexpr Word kShort = 8;
        const Word limit = std::max(kShort, std::min(credit_, size_));
        changes_.clear();
        auto append = [&](const Step &step, Word delta)
        {
            changes_.emplace_back(step.left, delta);
            changes_.emplace_back(step.right, Word{0} - delta);
        };
        append(s, s.delta);
        state_type a = s.parent, b = target;
        while (a != b)
        {
            if (changes_.size() / 2 >= limit)
            {
                return false;
            }
            auto &id = a > b ? a : b;
            const auto &step = history_.at(id);
            append(step, a > b ? step.delta : Word{0} - step.delta);
            id = step.parent;
        }
        if (changes_.size() / 2 > kShort)
        {
            credit_ -= changes_.size() / 2;
        }
        sort_changes();
        for (std::size_t i = 0; i < changes_.size();)
        {
            const auto pos = changes_[i].first;
            Word total = 0;
            do
            {
                total += changes_[i++].second;
            } while (i < changes_.size() && changes_[i].first == pos);
            if (total)
            {
                return false;
            }
        }
        return true;
    }

    // 長い履歴は境界位置を下位10ビットずつ安定に振り分ける。
    void sort_changes()
    {
        if (changes_.size() >= 1024)
        {
            constexpr int kBits = 10;
            constexpr int kRadix = 1 << kBits;
            std::vector<std::pair<Word, Word>> tmp(changes_.size());
            for (int shift = 0; shift < std::bit_width(size_); shift += kBits)
            {
                std::array<std::size_t, kRadix> count{};
                for (const auto &x : changes_)
                {
                    ++count[(x.first >> shift) & (kRadix - 1)];
                }
                std::size_t offset = 0;
                for (auto &total : count)
                {
                    const auto length = total;
                    total = offset;
                    offset += length;
                }
                for (const auto &x : changes_)
                {
                    tmp[count[(x.first >> shift) & (kRadix - 1)]++] = x;
                }
                changes_.swap(tmp);
            }
        }
        else
        {
            std::sort(changes_.begin(), changes_.end(),
                      [](const auto &x, const auto &y)
                      {
                          return x.first < y.first;
                      });
        }
    }

    // 1つの境界だけを更新する。節点のキーは左右の子のID、葉のキーは差分そのもの。
    static state_type update(Tree &levels, int h, state_type id, Word at, Word d)
    {
        auto &level = levels[h];
        const Word key = level.value(id);
        if (h == 0)
        {
            return level.intern({key + d});
        }
        auto l = static_cast<state_type>(key >> 32), r = static_cast<state_type>(key);
        auto &child = ((at >> (h - 1)) & 1) ? r : l;
        child = update(levels, h - 1, child, at, d);
        return level.intern({(Word{l} << 32) | r});
    }

    // 2つの境界が分かれるまでは根から1回だけたどる。途中の数列のIDは作らない。
    static state_type both(Tree &levels, int h, state_type id, Word first, Word last, Word d)
    {
        auto &level = levels[h];
        const Word key = level.value(id);
        auto l = static_cast<state_type>(key >> 32), r = static_cast<state_type>(key);
        const Word bit = Word{1} << (h - 1);
        if ((first ^ last) & bit)
        {
            l = update(levels, h - 1, l, first, d);
            r = update(levels, h - 1, r, last, Word{0} - d);
        }
        else
        {
            auto &child = (first & bit) ? r : l;
            child = both(levels, h - 1, child, first, last, d);
        }
        return level.intern({(Word{l} << 32) | r});
    }

    state_type apply(Tree &levels, state_type id, Word first, Word last, Word d)
    {
        // 広い添字は実際に現れた境界に連番を振る。末尾は差分を持たない。
        first = scalars_.intern({first});
        if (last != size_)
        {
            last = scalars_.intern({last});
            if (last < first)
            {
                std::swap(first, last);
                d = Word{0} - d;
            }
        }
        // 右半分を0で拡張し、既存の根のIDを順番どおり引き継ぐ。
        while (levels.size() <= static_cast<std::size_t>(std::bit_width(scalars_.count())))
        {
            Index<Node> top;
            for (Word i = 1; i <= levels.back().count(); ++i)
            {
                top.intern({i << 32});
            }
            levels.push_back(std::move(top));
        }
        const int h = static_cast<int>(levels.size()) - 1;
        return last == size_ ? update(levels, h, id, first, d) : both(levels, h, id, first, last, d);
    }

    // 異なる状態の最初の更新だけをID順に再生する。根のIDは従来のIDと一致する。
    void expand()
    {
        Tree levels(1);
        for (Word id = 1; id <= history_.count(); ++id)
        {
            const auto &s = history_.at(static_cast<state_type>(id));
            apply(levels, s.parent, s.left, s.right, s.delta);
        }
        levels_ = std::move(levels);
        history_ = {};
        decltype(changes_){}.swap(changes_);
    }

    void swap(RangeAddStateIds &other) noexcept
    {
        std::swap(scalars_, other.scalars_);
        std::swap(tiny_, other.tiny_);
        std::swap(tiny_value_, other.tiny_value_);
        std::swap(salt_, other.salt_);
        std::swap(size_, other.size_);
        std::swap(current_, other.current_);
        std::swap(history_, other.history_);
        levels_.swap(other.levels_);
        changes_.swap(other.changes_);
        std::swap(credit_, other.credit_);
    }

    std::vector<std::pair<Word, Word>> changes_;
    Word credit_ = 0;
    // 1要素なら値の辞書。それ以外の差分木では境界位置の辞書。
    Index<Node> scalars_;
    Index<Tiny> tiny_;
    std::array<Word, 2> tiny_value_{};
    Word salt_ = seed();
    Word size_ = 0;
    state_type current_ = 0;
    Index<Step> history_;
    Tree levels_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
