#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://yukicoder.me/problems/no/2295

// Library: DataStructure/Partially_Persistent_Union_Find.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: DataStructure/Partially_Persistent_Union_Find.cpp
// 参考（親が変わる時刻の記録）: https://blog.tiramister.net/posts/persistent-unionfind/
// 参考（2成分の頂点数を使う問題）: https://atcoder.jp/contests/agc002/tasks/agc002_d
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/partially_persistent_union_find.md
//
// API一覧
// PartiallyPersistentUnionFind(n=0): 0始まりのn頂点で、過去の成分サイズも記録する。
// PartiallyPersistentConnectivity(n=0): サイズの履歴は省き、過去の代表と連結性を調べる。
// どちらもn<=INT_MAX。初期化の時間と全履歴を含む領域はO(n+1)。
// 最新版にだけ結合を追加する。Versionはint。初期版は0。成功した結合ごとに1増える。
// version()/size()/empty()/component_count([t]): 最新の版番号・頂点数・空判定・成分数。各O(1)。
// unite(a,b[,on_merge])/merge(a,b): 結合したときtrue。償却O(log(n+1))。失敗時は版も変わらない。
//   on_merge(残る代表,吸収される代表)は結合の直前に1回呼ぶ。呼出時間は別。中から更新しない。
// root(v[,t])/leader(v[,t]): 代表。same(a,b[,t])/issame(a,b[,t]): 同じ成分か。tは0..version()。
// size(v)/union_size(a,b): 最新版での成分サイズと2成分の和集合の頂点数。tを省略した照会はすべて最新版。
// first_connected(a,b): 初めて連結になった版。まだ連結でなければnullopt。
// groups([t]): 成分ごとの頂点の昇順列。O(n+1)時間・領域。コピーは独立。移動元は空で版番号0。
// 頂点を指定する照会は以下も含め最悪O(log(n+1))。
// [PartiallyPersistentUnionFindだけで使える照会]
// size(v,t)/union_size(a,b,t): 版tでの成分サイズと和集合の頂点数。singleton_count([t]): 1頂点の成分数、O(1)。
// first_size_at_least(v,k)/first_union_size_at_least(a,b,k): サイズ・和集合がk頂点以上になる最初の版。未達ならnullopt。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PARTIALLY_PERSISTENT_UNION_FIND_DEFINED
#define SIRKIT_PARTIALLY_PERSISTENT_UNION_FIND_DEFINED
namespace detail
{
template <bool RecordSizes>
class PartialUnionFindImpl
{
public:
    using Version = int;

private:
    static constexpr int kNever = std::numeric_limits<int>::max();
    struct Link
    {
        int parent_or_size;
        int joined;
    };
    struct Vertex : Link
    {
        Vertex() : Link{-1, kNever}
        {
        }
        int entry = 0;
        int length = 0;
        std::size_t start = 0;
    };
    struct Event
    {
        int time;
        int count;
    };
    using Events = std::span<const Event>;
    inline static constexpr Event kInitial{0, 1};

    // 連結性だけを記録する場合は、初めて結合する区画だけを書き込む。
    // 初期化していない区画は全頂点が孤立している。コピーでもその内容を読まない。
    class Links
    {
        static constexpr std::size_t kBlock = 128;
        std::size_t size_ = 0;
        std::vector<unsigned char> ready_;
        std::unique_ptr<Link[]> data_;

    public:
        Links() = default;
        Links(Links &&src) noexcept
            : size_(std::exchange(src.size_, 0)), ready_(std::move(src.ready_)), data_(std::move(src.data_))
        {
        }
        Links(const Links &src)
            : size_(src.size_), ready_(src.ready_),
              data_(std::make_unique_for_overwrite<Link[]>(ready_.size() * kBlock))
        {
            for (std::size_t j = 0; j < ready_.size(); ++j)
            {
                if (ready_[j])
                {
                    std::copy_n(src.data_.get() + j * kBlock, kBlock, data_.get() + j * kBlock);
                }
            }
        }
        void swap(Links &other) noexcept
        {
            std::swap(size_, other.size_);
            ready_.swap(other.ready_);
            data_.swap(other.data_);
        }
        void resize(std::size_t n)
        {
            size_ = n;
            ready_.resize((n + kBlock - 1) / kBlock);
            data_ = std::make_unique_for_overwrite<Link[]>(ready_.size() * kBlock);
        }
        std::size_t size() const noexcept
        {
            return size_;
        }
        bool empty() const noexcept
        {
            return size_ == 0;
        }
        bool ready(int v) const
        {
            return ready_[v / kBlock] != 0;
        }
        void ensure(int v)
        {
            const auto j = v / kBlock;
            if (!ready_[j])
            {
                std::fill_n(data_.get() + j * kBlock, kBlock, Link{-1, kNever});
                ready_[j] = 1;
            }
        }
        const Link &operator[](int v) const
        {
            return data_[v];
        }
        Link &operator[](int v)
        {
            return data_[v];
        }
    };
    std::conditional_t<RecordSizes, std::vector<Vertex>, Links> forest_;
    bool ready(int v) const
    {
        if constexpr (RecordSizes)
        {
            return true;
        }
        else
        {
            return forest_.ready(v);
        }
    }
    int current_size(int r) const
    {
        return ready(r) ? -forest_[r].parent_or_size : 1;
    }

    // 各代表が他成分を吸収したときの版と、直後の成分サイズを記録する。
    std::vector<Event> changes_;
    std::vector<int> singletons_; // 版t>=1で1頂点だけの成分数を添字t-1に置く。

    int version_ = 0;

    // 代表ごとの履歴を連続して置く。容量は長さ以上で最小の2のべき。
    // 末尾にあればそのまま延ばし、なければ末尾に倍の領域を取る。
    struct Allocation
    {
        std::size_t start, end;
    };
    Allocation prepare(const Vertex &v)
    {
        const auto length = static_cast<std::size_t>(v.length);
        const auto end = changes_.size();
        Allocation next{v.start, end};
        if (length == 0)
        {
            next = {end, end + 1};
        }
        else if (std::has_single_bit(length))
        {
            if (v.start + length == end)
            {
                next.end += length;
            }
            else
            {
                next = {end, end + length * 2};
            }
        }
        // コピー先では元の空き容量が引き継がれるとは限らない。
        if (next.end > changes_.capacity())
        {
            changes_.reserve(std::max(next.end, 2 * end));
        }
        if (singletons_.size() == singletons_.capacity())
        {
            singletons_.reserve(size());
        }
        return next;
    }
    void append(const Allocation &next, Vertex &v, Vertex &absorbed)
    {
        changes_.resize(next.end);
        if (next.start != v.start)
        {
            std::copy_n(changes_.data() + v.start, v.length, changes_.data() + next.start);
            v.start = next.start;
        }
        absorbed.entry = v.length;
        changes_[v.start + v.length++] = {version_ + 1, -v.parent_or_size - absorbed.parent_or_size};
        singletons_.push_back(singleton_count() - (v.parent_or_size == -1) - (absorbed.parent_or_size == -1));
    }
    bool non_trivial(int v, int t) const
    {
        const auto &r = forest_[v];
        return r.length > 0 && changes_[r.start].time <= t;
    }

    Events events(int v) const
    {
        const Vertex &r = forest_[v];
        return Events(changes_).subspan(r.start, r.length);
    }

    void check_vertex([[maybe_unused]] int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(v) >= forest_.size())
        {
            throw std::out_of_range("PartiallyPersistentUnionFind: vertex");
        }
#endif
    }
    void check_version([[maybe_unused]] int t) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(t) > static_cast<unsigned>(version_))
        {
            throw std::out_of_range("PartiallyPersistentUnionFind: version");
        }
#endif
    }
    int ancestor(int v, int t) const
    {
        if (!ready(v))
        {
            return v;
        }
        while (forest_[v].joined <= t)
        {
            v = forest_[v].parent_or_size;
        }
        return v;
    }
    int count_at(int r, int t) const
    {
        const auto list = events(r);
        const auto it = std::upper_bound(list.begin(), list.end(), t,
                                         [](int time, const Event &event)
                                         {
                                             return time < event.time;
                                         });
        return it == list.begin() ? 1 : (it - 1)->count;
    }
    static int reach(Events events, int k)
    {
        if (k <= events.front().count)
        {
            return events.front().time;
        }
        if (k == events.back().count)
        {
            return events.back().time;
        }
        // 全増分が1なら直接位置を引ける。
        if (events.back().count - events.front().count == static_cast<int>(events.size()) - 1)
        {
            return events[k - events.front().count].time;
        }
        return std::lower_bound(events.begin(), events.end(), k,
                                [](const Event &event, int count)
                                {
                                    return event.count < count;
                                })
            ->time;
    }
    // 1頂点のサイズ履歴は、各代表の履歴のうちその成分に入った時点以降をつないだもの。
    class Cursor
    {
        const PartialUnionFindImpl &uf_;
        int v_;
        Events block_{&kInitial, 1};
        Events next_;
        void parent()
        {
            const auto &node = uf_.forest_[v_];
            if (node.parent_or_size < 0)
            {
                next_ = {};
                return;
            }
            v_ = node.parent_or_size;
            next_ = uf_.events(v_).subspan(node.entry);
        }

    public:
        Cursor(const PartialUnionFindImpl &uf, int v) : uf_(uf), v_(v), next_(uf.events(v))
        {
            if (next_.empty())
            {
                parent();
            }
        }
        bool single() const
        {
            return next_.empty() && block_.size() == 1;
        }
        const Event &pivot() const
        {
            return next_.empty() ? block_[block_.size() / 2] : next_.front();
        }
        // ピボットより前を捨てる。ブロックが1つなら残る要素数をほぼ半分にする。
        void drop_before()
        {
            if (next_.empty())
            {
                block_ = block_.subspan(block_.size() / 2);
            }
            else
            {
                block_ = next_;
                parent();
            }
        }
        // ピボット以降を捨てる。後続ブロックがあれば現在のブロックだけ残る。
        void drop_from()
        {
            if (next_.empty())
            {
                block_ = block_.first(block_.size() / 2);
            }
            else
            {
                next_ = {};
            }
        }
        int first(int k)
        {
            while (block_.back().count < k)
            {
                if (next_.empty())
                {
                    return kNever;
                }
                drop_before();
            }
            return reach(block_, k);
        }
    };
    // 同じ成分も二度数えて、サイズの和がk以上になる最初の版を探す。
    // 条件を満たすイベント対のmax(時刻)の最小値を求めればよい。
    // 和が足りれば遅い方のピボット以降は改善しない。
    // 足りなければ早い方のピボットより前を使う解は、ピボットで置き換えられる。
    int first_sum(int u, int v, int k) const
    {
        Cursor a(*this, u), b(*this, v);
        Cursor *early = &a, *late = &b;
        int best = kNever;
        while (!early->single() && !late->single())
        {
            if (early->pivot().time > late->pivot().time)
            {
                std::swap(early, late);
            }
            const auto x = early->pivot(), y = late->pivot();
            if (x.count >= k - y.count)
            {
                best = std::min(best, y.time);
                late->drop_from();
            }
            else
            {
                early->drop_before();
            }
        }
        if (!early->single())
        {
            std::swap(early, late);
        }
        const auto x = early->pivot();
        return std::min(best, std::max(x.time, late->first(k - x.count)));
    }

public:
    explicit PartialUnionFindImpl(std::size_t n = 0)
    {
        if (n > static_cast<std::size_t>(kNever))
        {
            throw std::length_error("PartiallyPersistentUnionFind: vertex count");
        }
        forest_.resize(n);
        if constexpr (RecordSizes)
        {
            changes_.reserve(2 * n);
            singletons_.reserve(n);
        }
    }
    PartialUnionFindImpl(const PartialUnionFindImpl &) = default;
    PartialUnionFindImpl(PartialUnionFindImpl &&other) noexcept
        : forest_(std::move(other.forest_)), changes_(std::move(other.changes_)),
          singletons_(std::move(other.singletons_)), version_(std::exchange(other.version_, 0))
    {
    }
    PartialUnionFindImpl &operator=(PartialUnionFindImpl other) noexcept
    {
        forest_.swap(other.forest_);
        changes_.swap(other.changes_);
        singletons_.swap(other.singletons_);
        std::swap(version_, other.version_);
        return *this;
    }

    [[nodiscard]] Version version() const noexcept
    {
        return version_;
    }
    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(forest_.size());
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return forest_.empty();
    }
    [[nodiscard]] int component_count() const noexcept
    {
        return size() - version_;
    }
    [[nodiscard]] int component_count(Version t) const
    {
        check_version(t);
        return size() - t;
    }
    [[nodiscard]] int singleton_count() const
        requires(RecordSizes)
    {
        return version_ == 0 ? size() : singletons_[version_ - 1];
    }
    [[nodiscard]] int singleton_count(Version t) const
        requires(RecordSizes)
    {
        check_version(t);
        return t == 0 ? size() : singletons_[t - 1];
    }
    [[nodiscard]] int root(int v) const
    {
        check_vertex(v);
        if (!ready(v))
        {
            return v;
        }
        while (forest_[v].parent_or_size >= 0)
        {
            v = forest_[v].parent_or_size;
        }
        return v;
    }
    [[nodiscard]] int root(int v, Version t) const
    {
        check_vertex(v);
        check_version(t);
        return ancestor(v, t);
    }
    [[nodiscard]] int leader(int v) const
    {
        return root(v);
    }
    [[nodiscard]] int leader(int v, Version t) const
    {
        return root(v, t);
    }
    [[nodiscard]] int size(int v) const
    {
        return current_size(root(v));
    }
    [[nodiscard]] int size(int v, Version t) const
        requires(RecordSizes)
    {
        return count_at(root(v, t), t);
    }
    [[nodiscard]] bool same(int a, int b) const
    {
        return root(a) == root(b);
    }
    [[nodiscard]] bool same(int a, int b, Version t) const
    {
        return root(a, t) == root(b, t);
    }
    [[nodiscard]] bool issame(int a, int b) const
    {
        return same(a, b);
    }
    [[nodiscard]] bool issame(int a, int b, Version t) const
    {
        return same(a, b, t);
    }
    [[nodiscard]] int union_size(int a, int b) const
    {
        a = root(a);
        b = root(b);
        return current_size(a) + (a == b ? 0 : current_size(b));
    }
    [[nodiscard]] int union_size(int a, int b, Version t) const
        requires(RecordSizes)
    {
        a = root(a, t);
        b = root(b, t);
        return count_at(a, t) + (a == b ? 0 : count_at(b, t));
    }
    template <class OnMerge>
    bool unite(int a, int b, OnMerge &&on_merge)
    {
        a = root(a);
        b = root(b);
        if (a == b)
        {
            return false;
        }
        if constexpr (!RecordSizes)
        {
            forest_.ensure(a);
            forest_.ensure(b);
        }
        if (forest_[a].parent_or_size > forest_[b].parent_or_size)
        {
            std::swap(a, b);
        }
        // 必要な容量を先に確保して、結合前の状態でコールバックを呼ぶ。
        Allocation next{};
        if constexpr (RecordSizes)
        {
            next = prepare(forest_[a]);
        }
        std::invoke(std::forward<OnMerge>(on_merge), int(a), int(b));
        if constexpr (RecordSizes)
        {
            append(next, forest_[a], forest_[b]);
        }
        ++version_;
        forest_[a].parent_or_size += forest_[b].parent_or_size;
        forest_[b].parent_or_size = a;
        forest_[b].joined = version_;
        return true;
    }
    bool unite(int a, int b)
    {
        return unite(a, b,
                     [](int, int)
                     {
                     });
    }
    bool merge(int a, int b)
    {
        return unite(a, b);
    }
    [[nodiscard]] std::optional<Version> first_connected(int a, int b) const
    {
        check_vertex(a);
        check_vertex(b);
        if (a == b)
        {
            return 0;
        }
        if (version_ == 0 || !ready(a) || !ready(b))
        {
            return std::nullopt;
        }
        int time = 0;
        while (a != b)
        {
            // 親が付いた時刻が早い側だけ進める。時刻が同じなら両方とも根。
            const Link x = forest_[a], y = forest_[b];
            if (x.joined < y.joined)
            {
                time = x.joined;
                a = x.parent_or_size;
            }
            else if (y.joined != kNever)
            {
                time = y.joined;
                b = y.parent_or_size;
            }
            else
            {
                return std::nullopt;
            }
        }
        return time;
    }
    [[nodiscard]] std::optional<Version> first_size_at_least(int v, int k) const
        requires(RecordSizes)
    {
        check_vertex(v);
        if (k <= 1)
        {
            return 0;
        }
        if (k - 1 > version_)
        {
            return std::nullopt;
        }
        Cursor history(*this, v);
        const int result = history.first(k);
        if (result == kNever)
        {
            return std::nullopt;
        }
        return result;
    }
    // 2つのサイズの和が初めてkに届いたとき、すでに連結なら以後は1成分のサイズだけを調べる。
    [[nodiscard]] std::optional<Version> first_union_size_at_least(int a, int b, int k) const
        requires(RecordSizes)
    {
        check_vertex(a);
        check_vertex(b);
        if (a == b)
        {
            return first_size_at_least(a, k);
        }
        if (k <= 2)
        {
            return 0;
        }
        // 2成分でk頂点を覆うにはk-2回以上の結合が必要。そこまでの祖先に進んでよい。
        if (k - 2 > version_)
        {
            return std::nullopt;
        }
        const int t = k - 2;
        a = ancestor(a, t);
        b = ancestor(b, t);
        if (a == b)
        {
            return first_size_at_least(a, k);
        }
        // この版で2頂点以上の成分をすべて覆うなら、和集合の大きさはちょうどk。
        const int multi = size() - t - singletons_[t - 1];
        if (multi <= 2 && multi == int(non_trivial(a, t)) + int(non_trivial(b, t)))
        {
            return t;
        }
        const int time = first_sum(a, b, k);
        if (time == kNever)
        {
            return std::nullopt;
        }
        if (ancestor(a, time) == ancestor(b, time))
        {
            return first_size_at_least(a, k);
        }
        return time;
    }
    [[nodiscard]] std::vector<std::vector<int>> groups(Version t) const
    {
        check_version(t);
        std::vector<int> label(size(), -1);
        std::vector<std::vector<int>> result;
        result.reserve(size() - t);
        for (int i = 0; i < size(); ++i)
        {
            if (!ready(i))
            {
                result.push_back({i});
                continue;
            }
            int a = i;
            while (label[a] == -1 && forest_[a].joined <= t)
            {
                a = forest_[a].parent_or_size;
            }
            if (label[a] == -1)
            {
                label[a] = static_cast<int>(result.size());
                result.emplace_back();
            }
            const int id = label[a];
            for (int v = i; v != a; v = forest_[v].parent_or_size)
            {
                label[v] = id;
            }
            result[id].push_back(i);
        }
        return result;
    }
    [[nodiscard]] std::vector<std::vector<int>> groups() const
    {
        return groups(version_);
    }
};
} // namespace detail

using PartiallyPersistentUnionFind = detail::PartialUnionFindImpl<true>;
using PartiallyPersistentConnectivity = detail::PartialUnionFindImpl<false>;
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
#include <vector>

int main()
{
    constexpr std::int64_t mod = 998244353;
    int n{}, x{}, q{};
    verify_in >> n >> x >> q;
    sirkit::PartiallyPersistentConnectivity uf(n);
    std::vector<int> weights{0};
    weights.reserve(n);
    std::vector<std::int64_t> totals(n);
    while (q--)
    {
        int type{};
        verify_in >> type;
        if (type == 1)
        {
            int v{}, w{};
            verify_in >> v >> w;
            if (uf.unite(x, v,
                         [&](int a, int b)
                         {
                             const auto extra = std::int64_t{w} * uf.size(a) % mod * uf.size(b) % mod;
                             totals[a] = (totals[a] + totals[b] + extra) % mod;
                         }))
            {
                weights.push_back(w);
            }
        }
        else if (type == 2)
        {
            int u{}, v{};
            verify_in >> u >> v;
            if (const auto t = uf.first_connected(u, v))
            {
                verify_out << weights[*t] << '\n';
                x = (x + weights[*t]) % n;
            }
            else
            {
                verify_out << -1 << '\n';
            }
        }
        else if (type == 3)
        {
            int v{};
            verify_in >> v;
            verify_out << totals[uf.root(v)] << '\n';
        }
        else
        {
            int delta{};
            verify_in >> delta;
            x = (x + delta) % n;
        }
    }
}
