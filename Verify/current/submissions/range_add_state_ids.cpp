#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 19aad8134141552652aa851c773a1b1f94a13f176df77b449fca88b96248c700
// Verify: https://yukicoder.me/problems/no/469
// Submission: https://yukicoder.me/submissions/1208339

// Library: DataStructure/Range_Add_State_Ids.cpp
// SPDX-License-Identifier: CC0-1.0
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
#include <unordered_map>

int main()
{
    std::uint64_t n{};
    int q{};
    verify_in >> n >> q;
    sirkit::RangeAddStateIds states(n);
    std::unordered_map<sirkit::RangeAddStateIds::state_type, int> first{{states.id(), 0}};
    for (int step = 1; step <= q; ++step)
    {
        char kind{};
        verify_in >> kind;
        if (kind == '!')
        {
            std::uint64_t left{}, right{};
            std::int64_t delta{};
            verify_in >> left >> right >> delta;
            first.try_emplace(states.add(left, right, delta), step);
        }
        else
        {
            verify_out << first.at(states.id()) << '\n';
        }
    }
}
