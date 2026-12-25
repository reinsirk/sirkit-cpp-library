#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 95b8b4f24f2140ec74247f36c25159c90f97152e6d5a9540b06701e3772a5d15
// Verify: https://atcoder.jp/contests/arc133/tasks/arc133_b
// Submission: https://atcoder.jp/contests/arc133/submissions/81641189

// Library: Algorithm/Weighted_Monotone_Matching.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/weighted_monotone_matching.md
//
// API一覧
// WeightedMatchEdge{left,right,weight}: 両側の位置と選んだときの重み。
// maximum_weight_monotone_matching(edges): 左右とも位置が狭義に増加するように組を選ぶ。
// WeightedMonotoneMatchingのweightは重みの最大和、indicesは選んだ組の0始まり入力添字（左右の位置順）。
// 空の選択も可。複数解の選択は任意。重みの最大和がint64_tを超えるとoverflow_error。
// 異なるrightの個数はINT_MAX以下。候補n個でO((n+1)log(n+2))時間・O(n+1)領域。
//
// [同梱のSegment Tree]
// [SegmentTree<S, op, e>（ACL形式、sirkit内に定義）]
// SegmentTree()/SegmentTree(int n)/SegmentTree(vector<S>): 空列/n個の単位元/列から構築。0<=n<=INT_MAX、O(n+1)時間・領域。
// S op(S,S)は結合的、S e()は左右の単位元。同じ呼び出し形式の関数オブジェクトも可。演算/コピーはO(1)。
// 点添字は0<=p<size()、区間は0<=l<=r<=size()の半開区間。
// set(int p,S x): 点代入、O(log(n+1))。get(int p): 点のS値、O(1)。prod(int l,int r): 左からの区間積、O(log(n+1))。
// all_prod(): 全積のS値、O(1)。空区間・空列の積はe()。積は非可換でもよい。
// max_right<pred>(int l)/min_left<pred>(int r): bool pred(S)を使う境界探索。述語を第2引数に渡す形式も可。戻り値はint、O(log(n+1))。
// 探索はpred(e())==trueで、区間を延ばすと真から偽へ一度だけ変化すること。述語に副作用を持たせない。
// [追加機能]
// size()/empty(): intの要素数/空か、O(1)。transform(int p,f): 点をf(現在値)へ更新、O(log(n+1))。
// values(): 列のコピー、O(n+1)。assign(vector<S>)/reset(int n)/reset(): 列/n個/現在の長さの単位元へ再構築、O(旧n+n+1)。
// clear()/swap(other): 容量を保持して空へ/交換、O(旧n+1)/O(1)。コピーは独立、移動元は空。値の演算等が投げる場合は内容の強い保証なし。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <array>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HLD_SEGMENT_ACCESS_FORWARD_DEFINED
#define SIRKIT_HLD_SEGMENT_ACCESS_FORWARD_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ { template<class Range> struct HldSegmentAccess; }
#endif

#ifndef SIRKIT_SEGMENT_ARRAY_CAPACITY_DEFINED
#define SIRKIT_SEGMENT_ARRAY_CAPACITY_DEFINED
namespace detail {
inline std::size_t CheckedSegmentLeafBase(std::size_t count, std::size_t limit, const char* error) {
    if (count == 0) return 1;
    if (count > std::bit_floor(limit)) throw std::length_error(error);
    return std::bit_ceil(count);
}

inline int CheckedSegmentArrayCount(std::size_t count, const char* error) {
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw std::length_error(error);
    return static_cast<int>(count);
}
}
#endif

#ifndef SIRKIT_SEGMENT_TREE_DEFINED
#define SIRKIT_SEGMENT_TREE_DEFINED
template<class S, auto op, auto e>
class SegmentTree {
    static_assert(std::is_invocable_r_v<S, decltype(op), S, S>, "SegmentTree: op(S,S) must return S");
    static_assert(std::is_invocable_r_v<S, decltype(e)>, "SegmentTree: e() must return S");
    using HldSegmentTag = void;
    template<class> friend struct /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::HldSegmentAccess;
    S identity_;
    std::size_t n_ = 0, base_ = 1;
    std::vector<S> data_;
    static std::size_t leaf_base(std::size_t n) {
        return detail::CheckedSegmentLeafBase(n, std::vector<S>{}.max_size() / 2, "SegmentTree: size");
    }
    static std::size_t checked_size(int n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("SegmentTree: negative size");
#endif
        return static_cast<std::size_t>(n);
    }
    static int vector_size(const std::vector<S>& values) {
        return detail::CheckedSegmentArrayCount(values.size(), "SegmentTree: int size overflow");
    }
    void check_index(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || static_cast<std::size_t>(i) >= n_) throw std::out_of_range("SegmentTree: index");
#else
        (void)i;
#endif
    }
    void check_range(int l, int r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || static_cast<std::size_t>(r) > n_) throw std::out_of_range("SegmentTree: range");
#else
        (void)l; (void)r;
#endif
    }
    static unsigned aligned_node(unsigned value) {
        if (value == 0) std::unreachable();
        return value >> std::countr_zero(value);
    }
    void rebuild() {
        for (auto p = base_; p > 1;) {
            --p;
            data_[p] = std::invoke(op, data_[2 * p], data_[2 * p + 1]);
        }
    }
    void update_carried_ancestors(std::size_t p) {
        if (p <= 1) return;
        S value = std::as_const(data_)[p];
        while (p > 1) {
            const S sibling = std::as_const(data_)[p ^ 1];
            const S left = (p & 1) ? sibling : value;
            const S right = (p & 1) ? value : sibling;
            value = std::invoke(op, left, right);
            p >>= 1;
            data_[p] = std::as_const(value);
        }
    }
    void update_ancestors(std::size_t p) {
        if constexpr (std::is_trivially_copyable_v<S> && std::is_copy_constructible_v<S> &&
                      std::is_copy_assignable_v<S> && sizeof(S) <= 16 &&
                      std::is_invocable_r_v<S, decltype(op), const S&, const S&>) {
#if defined(__clang__)
            if constexpr (sizeof(S) > 8) {
                // 照会を含む呼び出し側のコードが膨らむのを抑える。
                [[clang::noinline]] update_carried_ancestors(p);
                return;
            }
#endif
            update_carried_ancestors(p);
        } else {
            for (p >>= 1; p; p >>= 1) data_[p] = std::invoke(op, data_[2 * p], data_[2 * p + 1]);
        }
    }
public:
    SegmentTree() : SegmentTree(0) {}
    explicit SegmentTree(int n)
        : identity_(std::invoke(e)), n_(checked_size(n)), base_(leaf_base(n_)),
          data_(n_ ? 2 * base_ : 0, identity_) {}
    explicit SegmentTree(const std::vector<S>& values) : SegmentTree(vector_size(values)) {
        if (!n_) return;
        std::copy(values.begin(), values.end(), data_.begin() + base_);
        rebuild();
    }
    SegmentTree(const SegmentTree&) = default;
    SegmentTree& operator=(const SegmentTree& other) {
        if (this != &other) { SegmentTree replacement(other); swap(replacement); }
        return *this;
    }
    SegmentTree(SegmentTree&& other)
        : identity_(other.identity_), n_(other.n_), base_(other.base_), data_(std::move(other.data_)) {
        other.n_ = 0; other.base_ = 1; other.data_.clear();
    }
    SegmentTree& operator=(SegmentTree&& other) {
        if (this != &other) { SegmentTree replacement(std::move(other)); swap(replacement); }
        return *this;
    }
    int size() const noexcept { return static_cast<int>(n_); }
    bool empty() const noexcept { return n_ == 0; }
    S get(int i) const { check_index(i); return data_[base_ + static_cast<std::size_t>(i)]; }
    void set(int i, S value) {
        check_index(i);
        const auto p = base_ + static_cast<std::size_t>(i);
        data_[p] = std::move(value);
        update_ancestors(p);
    }
    template<class F> void transform(int i, F&& f) {
        check_index(i);
        const auto p = base_ + static_cast<std::size_t>(i);
        data_[p] = std::invoke(std::forward<F>(f), std::as_const(data_)[p]);
        update_ancestors(p);
    }
    S prod(int l, int r) const {
        check_range(l, r);
        if (l == r) return identity_;
        // n<=INT_MAXなので葉番号はunsignedに収まり、両端は常に正。
        unsigned first = static_cast<unsigned>(base_) + static_cast<unsigned>(l);
        unsigned last = static_cast<unsigned>(base_) + static_cast<unsigned>(r);
        auto step = first & (~first + 1);
        if (step > last - first) {
            // firstの整列幅より残りが短ければ、右端の下位bitを落としてfirstへ戻れる。
            S result = data_[aligned_node(last) - 1];
            last -= last & (~last + 1);
            while (first < last) {
                result = std::invoke(op, data_[aligned_node(last) - 1], result);
                last -= last & (~last + 1);
            }
            return result;
        }
        // 左から最大の整列ブロックを選ぶ。最初は節点をコピーし、単位元との積を省く。
        S left = data_[aligned_node(first)];
        first += step;
        if (first == last) return left;
        // 短い残区間では分割点の計算を省く。
        if (last - first <= 32) {
            while (first < last && (step = first & (~first + 1)) <= last - first) {
                left = std::invoke(op, left, data_[aligned_node(first)]);
                first += step;
            }
            if (first == last) return left;
            S right = data_[aligned_node(last) - 1];
            last -= last & (~last + 1);
            while (first < last) {
                right = std::invoke(op, data_[aligned_node(last) - 1], right);
                last -= last & (~last + 1);
            }
            return std::invoke(op, left, right);
        }
        // 左走査が止まる整列境界を先に求め、独立な左右の積を交互に進める。
        const unsigned stop = last & (0U - std::bit_floor((first - 1) ^ (last - 1)));
        if (stop == last) {
            while (first < stop) {
                left = std::invoke(op, left, data_[aligned_node(first)]);
                first += first & (~first + 1);
            }
            return left;
        }
        S right = data_[aligned_node(last) - 1];
        last -= last & (~last + 1);
        while (first < stop && last > stop) {
            left = std::invoke(op, left, data_[aligned_node(first)]);
            first += first & (~first + 1);
            right = std::invoke(op, data_[aligned_node(last) - 1], right);
            last -= last & (~last + 1);
        }
        while (first < stop) {
            left = std::invoke(op, left, data_[aligned_node(first)]);
            first += first & (~first + 1);
        }
        while (last > stop) {
            right = std::invoke(op, data_[aligned_node(last) - 1], right);
            last -= last & (~last + 1);
        }
        return std::invoke(op, left, right);
    }
    S all_prod() const { return n_ ? data_[1] : identity_; }
    template<bool (*Pred)(S)> int max_right(int l) const { return max_right(l, Pred); }
    template<class Pred> int max_right(int l, Pred pred) const {
        check_range(l, l);
#ifndef SKIP_RUNTIME_CHECKS
        if (!std::invoke(pred, identity_)) throw std::invalid_argument("SegmentTree: predicate(e())");
#endif
        if (static_cast<std::size_t>(l) == n_) return size();
        S accumulated = identity_;
        auto node = base_ + static_cast<std::size_t>(l);
        while (true) {
            while (!(node & 1)) node >>= 1;
            S candidate = std::invoke(op, accumulated, data_[node]);
            if (!std::invoke(pred, candidate)) {
                while (node < base_) {
                    node *= 2;
                    S next = std::invoke(op, accumulated, data_[node]);
                    if (std::invoke(pred, next)) { accumulated = std::move(next); ++node; }
                }
                return static_cast<int>(std::min(n_, node - base_));
            }
            accumulated = std::move(candidate);
            ++node;
            if ((node & (node - 1)) == 0) return size();
        }
    }
    template<bool (*Pred)(S)> int min_left(int r) const { return min_left(r, Pred); }
    template<class Pred> int min_left(int r, Pred pred) const {
        check_range(r, r);
#ifndef SKIP_RUNTIME_CHECKS
        if (!std::invoke(pred, identity_)) throw std::invalid_argument("SegmentTree: predicate(e())");
#endif
        if (r == 0) return 0;
        S accumulated = identity_;
        auto node = base_ + static_cast<std::size_t>(r);
        while (true) {
            --node;
            while (node > 1 && (node & 1)) node >>= 1;
            S candidate = std::invoke(op, data_[node], accumulated);
            if (!std::invoke(pred, candidate)) {
                while (node < base_) {
                    node = 2 * node + 1;
                    S next = std::invoke(op, data_[node], accumulated);
                    if (std::invoke(pred, next)) { accumulated = std::move(next); --node; }
                }
                return static_cast<int>(node + 1 - base_);
            }
            accumulated = std::move(candidate);
            if ((node & (node - 1)) == 0) return 0;
        }
    }
    std::vector<S> values() const {
        if (!n_) return {};
        return std::vector<S>(data_.begin() + base_, data_.begin() + base_ + n_);
    }
    void assign(const std::vector<S>& values) { SegmentTree replacement(values); swap(replacement); }
    void reset(int n) { SegmentTree replacement(n); swap(replacement); }
    void reset() { std::fill(data_.begin(), data_.end(), identity_); }
    void clear() noexcept { data_.clear(); n_ = 0; base_ = 1; }
    void swap(SegmentTree& other) noexcept(std::is_nothrow_swappable_v<S>) {
        using std::swap;
        swap(identity_, other.identity_);
        swap(n_, other.n_); swap(base_, other.base_); data_.swap(other.data_);
    }
};
#endif

#ifndef SIRKIT_WEIGHTED_MONOTONE_MATCHING_DEFINED
#define SIRKIT_WEIGHTED_MONOTONE_MATCHING_DEFINED

struct WeightedMatchEdge
{
    std::size_t left, right;
    std::int64_t weight;
};

struct WeightedMonotoneMatching
{
    std::int64_t weight;
    std::vector<std::size_t> indices;
};

namespace detail
{
// 比較時に元の候補列を引き直さずに済むよう、位置と入力添字をまとめて並べる。
template <class Position>
inline void weighted_match_sort(std::span<std::size_t> order, std::size_t low, std::size_t high, Position position)
{
    struct Entry
    {
        std::size_t key, id;
    };
    const auto less = [](const Entry &a, const Entry &b)
    {
        return a.key < b.key;
    };
    const auto n = order.size();
    auto entries = std::make_unique_for_overwrite<Entry[]>(n);
    if (n < 16384)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            entries[i] = {position(i), i};
        }
        std::sort(entries.get(), entries.get() + n, less);
    }
    else
    {
        // 標本の範囲を上位ビットで分け、範囲外にも両端に一つずつ区間を置く。
        const auto bits = std::min(static_cast<int>(std::bit_width(n)) - 6, 10);
        const auto shift = std::max(0, static_cast<int>(std::bit_width(high - low)) - bits);
        const auto count = ((high - low) >> shift) + 3;
        const auto bucket = [&](std::size_t x)
        {
            return x < low ? 0 : (x > high ? count - 1 : ((x - low) >> shift) + 1);
        };
        std::vector<std::size_t> start(count);
        for (std::size_t i = 0; i < n; ++i)
        {
            ++start[bucket(position(i))];
        }
        std::partial_sum(start.begin(), start.end(), start.begin());
        for (auto i = n; i != 0;)
        {
            --i;
            const auto key = position(i);
            entries[--start[bucket(key)]] = {key, i};
        }

        // 区間番号は位置に対して単調非減少なので、区間内だけ整列すればよい。
        auto end = n;
        for (auto i = count; i != 0;)
        {
            const auto begin = start[--i];
            if (!std::is_sorted(entries.get() + begin, entries.get() + end, less))
            {
                std::sort(entries.get() + begin, entries.get() + end, less);
            }
            end = begin;
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        order[i] = entries[i].id;
    }
}

inline std::unique_ptr<std::size_t[]> weighted_match_order(std::span<const WeightedMatchEdge> edges, std::size_t minimum,
                                                         std::size_t maximum, std::size_t WeightedMatchEdge::*coordinate)
{
    const auto n = edges.size();
    const auto position = [&](std::size_t i)
    {
        return edges[i].*coordinate;
    };
    auto order = std::make_unique_for_overwrite<std::size_t[]>(n);
    if (maximum - minimum < n)
    {
        std::vector<std::size_t> start(maximum - minimum + 1);
        for (std::size_t i = 0; i < n; ++i)
        {
            ++start[position(i) - minimum];
        }
        std::partial_sum(start.begin(), start.end(), start.begin());
        for (auto i = n; i != 0;)
        {
            --i;
            order[--start[position(i) - minimum]] = i;
        }
        return order;
    }
    const auto less = [&](std::size_t i, std::size_t j)
    {
        return position(i) < position(j);
    };
    if (n <= 64)
    {
        std::iota(order.get(), order.get() + n, std::size_t{0});
        std::sort(order.get(), order.get() + n, less);
        return order;
    }

    // 同じ位置の添字を逆順につなぐ。位置を16種類まで覚え、登録の古い列から先頭を記録する。
    constexpr std::size_t kRecent = 16;
    std::array<std::size_t, kRecent> keys, last;
    std::size_t size = 0;
    std::vector<std::size_t> heads;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto key = position(i);
        auto slot = static_cast<std::size_t>(std::find(keys.begin(), keys.begin() + size, key) - keys.begin());
        if (slot == size)
        {
            if (size == kRecent)
            {
                // 列が増えすぎたら、全候補を比較で整列する。
                if (heads.size() >= n / 16 && heads.size() >= i / 8)
                {
                    const auto [low, high] = std::minmax_element(keys.begin(), keys.end());
                    weighted_match_sort({order.get(), n}, *low, *high, position);
                    return order;
                }
                slot = heads.size() % kRecent;
                heads.push_back(last[slot]);
            }
            else
            {
                ++size;
            }
            keys[slot] = key;
            order[i] = n;
        }
        else
        {
            order[i] = last[slot];
        }
        last[slot] = i;
    }
    heads.insert(heads.end(), last.begin(), last.begin() + size);
    std::sort(heads.begin(), heads.end(), less);
    auto sorted = std::make_unique_for_overwrite<std::size_t[]>(n);
    std::size_t i = 0;
    for (auto head : heads)
    {
        for (auto j = head; j < n; j = order[j])
        {
            sorted[i++] = j;
        }
    }
    return sorted;
}

struct WeightedMatchScan
{
    // Direct は左位置順に並び、右位置を最小値との差で表せるとき。
    std::span<const WeightedMatchEdge> edges;
    std::unique_ptr<std::size_t[]> order;
    std::unique_ptr<unsigned[]> ranks;
    std::size_t minimum;
    unsigned width;

    template <bool Direct = false>
    std::size_t id(std::size_t i) const
    {
        return !Direct && order ? order[i] : i;
    }

    template <bool Direct>
    unsigned rank(std::size_t index) const
    {
        return !Direct && ranks ? ranks[index] : static_cast<unsigned>(edges[index].right - minimum + 1);
    }

    // 残りの重み（全候補が同じ重みなら長さ）が一致し、左右とも小さい候補を逆順に選ぶ。
    template <class Score>
    WeightedMonotoneMatching restore(const Score *score, Score remaining, std::int64_t total) const
    {
        WeightedMonotoneMatching result{total, {}};
        if constexpr (std::is_unsigned_v<Score>)
        {
            result.indices.reserve(remaining);
        }
        for (auto i = edges.size(); remaining > 0;)
        {
            --i;
            if (score[i] != remaining)
            {
                continue;
            }
            const auto index = id(i);
            const auto &edge = edges[index];
            if (!result.indices.empty())
            {
                const auto &next = edges[result.indices.back()];
                if (edge.left >= next.left || edge.right >= next.right)
                {
                    continue;
                }
            }
            result.indices.push_back(index);
            if constexpr (std::is_unsigned_v<Score>)
            {
                --remaining;
            }
            else
            {
                remaining -= edge.weight;
            }
        }
        std::reverse(result.indices.begin(), result.indices.end());
        return result;
    }
};

inline constexpr auto kWeightedMatchOverflow = "weighted_monotone_matching: selected weight overflows";

inline std::int64_t add_weighted_match(std::int64_t best, std::int64_t weight)
{
    if (weight > std::numeric_limits<std::int64_t>::max() - best)
    {
        throw std::overflow_error(kWeightedMatchOverflow);
    }
    return best + weight;
}

template <bool Direct>
inline WeightedMonotoneMatching weighted_match_sums(const WeightedMatchScan &scan)
{
    const auto edges = scan.edges;
    auto score = std::make_unique_for_overwrite<std::int64_t[]>(edges.size());
    std::vector<std::int64_t> tree(scan.width + 1);
    const auto prefix = [&](unsigned r)
    {
        std::int64_t best = 0;
        for (; r != 0; r &= r - 1)
        {
            best = std::max(best, tree[r]);
        }
        return best;
    };
    for (std::size_t i = 0; i < edges.size();)
    {
        const auto first = i;
        const auto left = edges[scan.id<Direct>(i)].left;
        do
        {
            const auto index = scan.id<Direct>(i);
            const auto weight = edges[index].weight;
            score[i] = weight > 0 ? add_weighted_match(prefix(scan.rank<Direct>(index) - 1), weight) : 0;
            ++i;
        } while (i < edges.size() && edges[scan.id<Direct>(i)].left == left);
        // 同じ左位置の候補をすべて照会してから反映する。祖先の最大値は子の最大値以上。
        for (auto j = first; j < i; ++j)
        {
            for (auto r = scan.rank<Direct>(scan.id<Direct>(j)); r <= scan.width && score[j] > tree[r]; r += r & -r)
            {
                tree[r] = score[j];
            }
        }
    }
    const auto total = prefix(scan.width);
    return scan.restore(score.get(), total, total);
}

// 重みがすべて同じなら、長さごとに末尾の右位置の最小値だけを持つ。位置0は長さ0専用。
class WeightedMatchTails
{
    using Word = std::uint64_t;
    std::vector<Word> bits_;
    // 各語で最大の長さ。上の層では空でない語を1ビットずつ表す。
    std::vector<unsigned> last_;
    std::array<std::vector<Word>, std::numeric_limits<unsigned>::digits / 6> occupied_;

    static Word mask(unsigned x)
    {
        return Word{1} << (x & 63);
    }

    // 空かどうかが変わった語だけ上の層へ伝える。位置0を含む最上位の語は空にならない。
    void toggle(unsigned block)
    {
        for (std::size_t level = 0;; ++level)
        {
            auto &word = occupied_[level][block >> 6];
            const auto before = word;
            word ^= mask(block);
            if (before != 0 && word != 0)
            {
                return;
            }
            block >>= 6;
        }
    }

    unsigned previous_block(unsigned block) const
    {
        std::size_t level = 0;
        for (;;)
        {
            const auto word = occupied_[level][block >> 6] & (~Word{0} >> (63 - (block & 63)));
            if (word != 0)
            {
                block = (block & ~63U) + std::bit_width(word) - 1;
                while (level != 0)
                {
                    block = (block << 6) + std::bit_width(occupied_[--level][block]) - 1;
                }
                return block;
            }
            // 位置0のビットは常に立っているため、左に空でないブロックがある。
            block = (block >> 6) - 1;
            ++level;
        }
    }

public:
    explicit WeightedMatchTails(unsigned width)
        : bits_((width >> 6) + 1), last_(bits_.size())
    {
        bits_[0] = 1;
        auto n = width >> 6;
        for (std::size_t level = 0;; ++level)
        {
            n >>= 6;
            occupied_[level].resize(n + 1);
            occupied_[level][0] = 1;
            if (n == 0)
            {
                break;
            }
        }
    }

    unsigned count_before(unsigned x) const
    {
        const auto block = x >> 6;
        // xの語までの最大の長さから、同じ語にあるx以上の末尾の個数を引く。
        return last_[previous_block(block)] - std::popcount(bits_[block] >> (x & 63));
    }

    void replace(unsigned old, unsigned x, unsigned length)
    {
        const auto block = x >> 6;
        if (old != 0)
        {
            const auto from = old >> 6;
            bits_[from] ^= mask(old);
            if (from == block)
            {
                bits_[block] |= mask(x);
                return;
            }
            if (bits_[from] == 0)
            {
                toggle(from);
            }
        }
        // 長さ順は変わらない。別の語に移るなら、元の語の先頭が移動先の語の末尾になる。
        last_[block] = length;
        if (bits_[block] == 0)
        {
            toggle(block);
        }
        bits_[block] |= mask(x);
    }
};

template <bool Direct>
inline WeightedMonotoneMatching weighted_match_lengths(const WeightedMatchScan &scan)
{
    const auto edges = scan.edges;
    auto score = std::make_unique_for_overwrite<unsigned[]>(edges.size());
    WeightedMatchTails active(scan.width);
    const auto missing = scan.width + 1;
    std::vector<unsigned> tails{0, missing}, pending{0, missing}, changed;
    tails.reserve(scan.width + 2);
    pending.reserve(scan.width + 2);
    unsigned length = 0;
    for (std::size_t i = 0; i < edges.size();)
    {
        const auto left = edges[scan.id<Direct>(i)].left;
        do
        {
            const auto x = scan.rank<Direct>(scan.id<Direct>(i));
            const auto k = (tails[length] < x ? length : active.count_before(x)) + 1;
            score[i] = k;
            if (x < pending[k])
            {
                if (pending[k] == tails[k])
                {
                    changed.push_back(k);
                }
                pending[k] = x;
            }
            ++i;
        } while (i < edges.size() && edges[scan.id<Direct>(i)].left == left);
        // 左位置が同じ候補のうち、各長さの最小の右位置だけを反映する。
        for (const auto k : changed)
        {
            auto old = tails[k];
            if (old == missing)
            {
                old = 0;
                ++length;
                tails.push_back(missing);
                pending.push_back(missing);
            }
            tails[k] = pending[k];
            active.replace(old, tails[k], k);
        }
        changed.clear();
    }
    const auto unit = edges.front().weight;
    if (unit > std::numeric_limits<std::int64_t>::max() / static_cast<std::int64_t>(length))
    {
        throw std::overflow_error(kWeightedMatchOverflow);
    }
    return scan.restore(score.get(), length, unit * static_cast<std::int64_t>(length));
}
} // namespace detail

inline WeightedMonotoneMatching maximum_weight_monotone_matching(std::span<const WeightedMatchEdge> edges)
{
    if (edges.empty())
    {
        return {0, {}};
    }
    const auto n = edges.size();
    if (std::adjacent_find(edges.begin(), edges.end(), [](const auto &a, const auto &b)
    {
        return a.left >= b.left || a.right >= b.right;
    }) == edges.end())
    {
        detail::CheckedSegmentArrayCount(n, "weighted_monotone_matching: too many positions");
        WeightedMonotoneMatching result{0, {}};
        result.indices.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto w = edges[i].weight;
            if (w > 0)
            {
                result.weight = detail::add_weighted_match(result.weight, w);
                result.indices.push_back(i);
            }
        }
        return result;
    }
    auto low = edges.front().right, high = low;
    bool ordered = true, uniform = true;
    const auto unit = edges.front().weight;
    for (std::size_t i = 1; i < n; ++i)
    {
        low = std::min(low, edges[i].right);
        high = std::max(high, edges[i].right);
        ordered &= edges[i - 1].left <= edges[i].left;
        uniform &= edges[i].weight == unit;
    }
    detail::WeightedMatchScan scan{edges, {}, {}, low, 0};
    if (high - low < std::min(n, static_cast<std::size_t>(std::numeric_limits<int>::max())))
    {
        scan.width = static_cast<unsigned>(high - low + 1);
    }
    else
    {
        const auto by_right = detail::weighted_match_order(edges, low, high, &WeightedMatchEdge::right);
        scan.ranks = std::make_unique_for_overwrite<unsigned[]>(n);
        std::size_t count = 1;
        auto right = low;
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto index = by_right[i];
            count += right != edges[index].right;
            right = edges[index].right;
            scan.ranks[index] = static_cast<unsigned>(count);
        }
        scan.width = detail::CheckedSegmentArrayCount(count, "weighted_monotone_matching: too many positions");
    }
    if (uniform && unit <= 0)
    {
        return {0, {}};
    }
    if (low == high || (ordered && (edges.front().left == edges.back().left ||
                                    std::ranges::is_sorted(edges, std::greater{}, &WeightedMatchEdge::right))))
    {
        const auto best = std::ranges::max_element(edges, {}, &WeightedMatchEdge::weight);
        if (best->weight <= 0)
        {
            return {0, {}};
        }
        return {best->weight, {static_cast<std::size_t>(best - edges.begin())}};
    }
    if (!ordered)
    {
        const auto [first, last] = std::ranges::minmax_element(edges, {}, &WeightedMatchEdge::left);
        scan.order = detail::weighted_match_order(edges, first->left, last->left, &WeightedMatchEdge::left);
    }
    if (ordered && !scan.ranks)
    {
        return uniform ? detail::weighted_match_lengths<true>(scan) : detail::weighted_match_sums<true>(scan);
    }
    return uniform ? detail::weighted_match_lengths<false>(scan) : detail::weighted_match_sums<false>(scan);
}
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
#include <vector>

int main()
{
    std::size_t n = 0;
    verify_in >> n;
    std::vector<std::size_t> left(n), right_position(n + 1);
    for (auto &value : left)
    {
        verify_in >> value;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        std::size_t value = 0;
        verify_in >> value;
        right_position[value] = i;
    }
    std::vector<sirkit::WeightedMatchEdge> edges;
    for (std::size_t i = 0; i < n; ++i)
    {
        for (auto multiple = left[i]; multiple <= n; multiple += left[i])
        {
            edges.push_back({i, right_position[multiple], 1});
        }
    }
    verify_out << sirkit::maximum_weight_monotone_matching(edges).weight << '\n';
}
