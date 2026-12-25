#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ae7fb8da31d35867df9d089c0eaef51f215c270fcdf54a9d9c60b2276b2206d4
// Verify: https://atcoder.jp/contests/awc0198/tasks/awc0198_d
// Submission: https://atcoder.jp/contests/awc0198/submissions/81616546

// Library: Algorithm/Subarray_Sum_Counts.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（和・長さの条件）: https://atcoder.jp/contests/awc0198/tasks/awc0198_d
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subarray_sum_counts.md
//
// API一覧
// SubarraySumBounds: minimum_sum,maximum_sumは和の閉区間の端。nulloptで片側を無制限にする。
// minimum_length,maximum_lengthは長さの閉区間。既定では空でないすべての連続部分列を対象にする。
// count_subarrays_by_sum(values,bounds): 和・長さが両条件を満たす連続部分列を数える。
// 全要素が非負、和が指定値と等しい、和の制約なし、長さ固定のいずれかならO(n+1)時間。
// その他はO((n+1)log(n+2))時間。非負列・和の制約なし・長さ固定は追加O(1)領域、それ以外は追加O(n+1)領域。
// 0<minimum_length<=maximum_length。列長はINT_MAX未満、累積和はint64_tに収まること。
//
// [同梱のFenwick木]
// [FenwickTree<T>]
// FenwickTree()/FenwickTree(int n)/FenwickTree(vector<T>): 空列/n要素の0/列から構築。O(n+1)時間・領域。
// add(int p,T x): 点加算。sum(int l,int r): 半開区間[l,r)の和をT値で返す。O(log(n+1))、空区間はT{}。
// 点添字は0<=p<size()、区間は0<=l<=r<=size()。
// ACL形式の公開APIをsirkit内に定義する。bool以外の整数は内部を符号なしにして型幅のmod 2^bitで計算する。
// その他のTはT{}が単位元の可換加法群とし、加減算・コピーをO(1)とする。要素数はintの範囲内。
// size()/empty(): 要素数/空か、O(1)。get(int p)/set(int p,T value): 点取得/代入、O(log(n+1))。
// lower_bound(target)/upper_bound(target): sum(0,i+1)>=target/>targetとなる最小int添字、なければsize()。O(log(n+1))。
// 境界探索は全要素が非負で、途中の和がTに収まり、加算と順序が整合すること。全要素の検査はしない。
// values(): 列を復元して返す。O(n+1)時間・追加O(n)。reset(int n)/reset(): n要素/現在の長さを0にする。O(旧n+n+1)。
// clear()/swap(other): 空にして容量保持/交換。O(旧n+1)/O(1)。コピーは独立、移動元は空として使える。
// 添字・区間は既定で検査しSKIP_RUNTIME_CHECKSで除く。容量・添字のオーバーフロー対策は残す。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <array>
#include <cstdint>
#include <optional>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
#define SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ { template<class Range> struct HldFenwickAccess; }
#endif

#ifndef SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
#define SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template<class T, bool = std::is_integral_v<T> && !std::is_same_v<T, bool>>
struct FenwickStorage { using type = T; };
template<class T>
struct FenwickStorage<T, true> { using type = std::make_unsigned_t<T>; };
#if defined(__SIZEOF_INT128__)
template<> struct FenwickStorage<__int128> { using type = unsigned __int128; };
template<> struct FenwickStorage<unsigned __int128> { using type = unsigned __int128; };
#endif
}
#endif

#ifndef SIRKIT_FENWICK_TREE_DEFINED
#define SIRKIT_FENWICK_TREE_DEFINED
namespace detail {
inline std::size_t CheckedFenwickStorageSize(std::size_t n, std::size_t limit) {
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()) || n >= limit)
        throw std::length_error("FenwickTree: size");
    return n == 0 ? 0 : n + 1;
}
}

template<class T>
class FenwickTree {
    // HLD所有時の読取り専用接続。通常のFenwick操作には使わない。
    using HldFenwickTag = void;
    template<class> friend struct /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::HldFenwickAccess;
    using Storage = typename /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FenwickStorage<T>::type;
    std::vector<Storage> tree_;
    static constexpr bool can_pad = sizeof(Storage) == 8 && std::is_integral_v<T>;
    struct SizeFromStorage {};
    using StoredSize = std::conditional_t<can_pad, int, SizeFromStorage>;
    [[no_unique_address]] StoredSize size_{};
    static constexpr StoredSize stored_size(int n) noexcept {
        if constexpr (can_pad) return n;
        else return {};
    }
    // 大きな64ビット整数木では、512要素ごとに1要素空ける。
    static constexpr bool uses_padding(std::size_t n) noexcept {
        return can_pad && n >= (std::size_t{1} << 20);
    }
    template<bool Padded>
    static constexpr std::size_t offset(std::size_t index) noexcept {
        if constexpr (Padded) return index + (index >> 9);
        else return index;
    }
    static decltype(auto) to_storage(const T& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<Storage>(value);
    }
    static decltype(auto) from_storage(Storage& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<T>(value);
    }
    static std::size_t checked_size(int n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("FenwickTree: negative size");
#endif
        return static_cast<std::size_t>(n);
    }
    static std::size_t storage_size(std::size_t n) {
        const auto limit = std::vector<Storage>{}.max_size();
        const auto ordinary = detail::CheckedFenwickStorageSize(n, limit);
        if (!uses_padding(n)) return ordinary;
        const auto extent = offset<true>(n);
        if (extent >= limit)
            throw std::length_error("FenwickTree: size");
        return extent + 1;
    }
    static std::size_t lowbit(std::size_t x) noexcept { return x & (~x + 1); }
    void check_index(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= size()) throw std::out_of_range("FenwickTree: index");
#else
        (void)i;
#endif
    }
    void check_range(int l, int r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || r > size()) throw std::out_of_range("FenwickTree: range");
#else
        (void)l; (void)r;
#endif
    }
    template<bool Padded>
    Storage prefix(std::size_t r) const {
        Storage result{};
        for (; r; r -= lowbit(r)) result += tree_[offset<Padded>(r)];
        return result;
    }
    Storage prefix_unchecked(std::size_t r) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return prefix<true>(r);
        return prefix<false>(r);
    }
    template<bool Padded>
    Storage get_node(std::size_t i) const {
        auto node = i + 1;
        Storage result = tree_[offset<Padded>(node)];
        const auto begin = node - lowbit(node);
        for (--node; node > begin; node -= lowbit(node)) result -= tree_[offset<Padded>(node)];
        return result;
    }
    Storage get_unchecked(std::size_t i) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return get_node<true>(i);
        return get_node<false>(i);
    }
    template<bool Padded>
    void add_node(std::size_t i, std::size_t n, const Storage& delta) {
        for (++i;;) {
            tree_[offset<Padded>(i)] += delta;
            const auto step = lowbit(i);
            if (step > n - i) break;
            i += step;
        }
    }
    void add_unchecked(std::size_t i, const Storage& delta) {
        const auto n = static_cast<std::size_t>(size());
        if (uses_padding(n)) add_node<true>(i, n, delta);
        else add_node<false>(i, n, delta);
    }
    template<bool Padded>
    void build(const std::vector<T>& values) {
        const auto n = values.size();
        for (std::size_t i = 1; i <= n; ++i) {
            tree_[offset<Padded>(i)] += to_storage(values[i - 1]);
            const auto step = lowbit(i);
            if (step <= n - i) tree_[offset<Padded>(i + step)] += tree_[offset<Padded>(i)];
        }
    }
    template<bool Padded, class Skip>
    int find_boundary(std::size_t n, Skip skip) const {
        std::size_t index = 0;
        Storage current{};
        for (auto jump = std::bit_floor(n); jump; jump >>= 1) {
            if (jump <= n - index) {
                const auto next = index + jump;
                Storage candidate = current + tree_[offset<Padded>(next)];
                if (skip(candidate)) { current = std::move(candidate); index = next; }
            }
        }
        return static_cast<int>(index);
    }
    std::vector<T> copy_nodes(std::size_t n) const {
        if constexpr (can_pad) {
            if (uses_padding(n)) {
                std::vector<T> result;
                result.reserve(n);
                for (std::size_t i = 1; i <= n; ++i)
                    result.push_back(static_cast<T>(tree_[offset<true>(i)]));
                return result;
            }
        }
        return std::vector<T>(tree_.begin() + 1, tree_.end());
    }
public:
    FenwickTree() = default;
    explicit FenwickTree(int n) : tree_(storage_size(checked_size(n)), Storage{}), size_(stored_size(n)) {}
    template<class Values> requires std::is_same_v<Values, std::vector<T>>
    explicit FenwickTree(const Values& values) : tree_(storage_size(values.size()), Storage{}), size_(stored_size(static_cast<int>(values.size()))) {
        if (uses_padding(values.size())) build<true>(values);
        else build<false>(values);
    }
    FenwickTree(const FenwickTree&) = default;
    FenwickTree& operator=(const FenwickTree&) = default;
    FenwickTree(FenwickTree&& other) noexcept : tree_(std::move(other.tree_)), size_(std::exchange(other.size_, StoredSize{})) { other.tree_.clear(); }
    FenwickTree& operator=(FenwickTree&& other) noexcept {
        if (this != &other) { tree_ = std::move(other.tree_); size_ = std::exchange(other.size_, StoredSize{}); other.tree_.clear(); }
        return *this;
    }
    int size() const noexcept {
        if constexpr (can_pad) return size_;
        else return tree_.empty() ? 0 : static_cast<int>(tree_.size() - 1);
    }
    bool empty() const noexcept { return size() == 0; }
    void add(int i, T delta) {
        check_index(i);
        add_unchecked(static_cast<std::size_t>(i), to_storage(delta));
    }
    T get(int i) const { check_index(i); return static_cast<T>(get_unchecked(static_cast<std::size_t>(i))); }
    void set(int i, T value) {
        check_index(i);
        const Storage delta = to_storage(value) - get_unchecked(static_cast<std::size_t>(i));
        add_unchecked(static_cast<std::size_t>(i), delta);
    }
    T sum(int l, int r) {
        check_range(l, r);
        return static_cast<T>(prefix_unchecked(static_cast<std::size_t>(r)) - prefix_unchecked(static_cast<std::size_t>(l)));
    }
    int lower_bound(const T& target) const {
        if (!(T{} < target)) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return from_storage(candidate) < target; };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    int upper_bound(const T& target) const {
        if (target < T{}) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return !(target < from_storage(candidate)); };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    std::vector<T> values() const {
        if (tree_.empty()) return {};
        const auto n = static_cast<std::size_t>(size());
        auto result = copy_nodes(n);
        for (auto i = n; i; --i) {
            const auto step = lowbit(i);
            if (step <= n - i) {
                if constexpr (std::is_same_v<T, Storage>) result[i + step - 1] -= result[i - 1];
                else {
                    const Storage difference = static_cast<Storage>(result[i + step - 1]) - static_cast<Storage>(result[i - 1]);
                    result[i + step - 1] = static_cast<T>(difference);
                }
            }
        }
        return result;
    }
    void reset(int n) {
        std::vector<Storage> replacement(storage_size(checked_size(n)), Storage{});
        tree_.swap(replacement);
        size_ = stored_size(n);
    }
    void reset() { std::fill(tree_.begin(), tree_.end(), Storage{}); }
    void clear() noexcept { tree_.clear(); size_ = StoredSize{}; }
    void swap(FenwickTree& other) noexcept { tree_.swap(other.tree_); std::swap(size_, other.size_); }
};
#endif

#ifndef SIRKIT_SUBARRAY_SUM_COUNTS_DEFINED
#define SIRKIT_SUBARRAY_SUM_COUNTS_DEFINED

struct SubarraySumBounds
{
    std::optional<std::int64_t> minimum_sum = std::nullopt;
    std::optional<std::int64_t> maximum_sum = std::nullopt;
    std::size_t minimum_length = 1;
    std::size_t maximum_length = std::numeric_limits<std::size_t>::max();
};

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckSubarraySumCountSize(std::size_t size)
{
    // 累積和には空接頭辞も入るため、座標数に1個分を追加する。
    if (size >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("count_subarrays_by_sum: too many values");
    }
}

inline std::int64_t AddSubarraySumPrefix(std::int64_t prefix, std::int64_t delta)
{
#ifndef SKIP_RUNTIME_CHECKS
    if ((delta > 0 && prefix > std::numeric_limits<std::int64_t>::max() - delta) ||
        (delta < 0 && prefix < std::numeric_limits<std::int64_t>::min() - delta))
    {
        throw std::overflow_error("count_subarrays_by_sum: prefix sum overflow");
    }
#endif
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(prefix) + static_cast<std::uint64_t>(delta));
}

inline std::uint64_t CountFixedLengthSubarraySums(std::span<const std::int64_t> values, SubarraySumBounds bounds)
{
    using Limits = std::numeric_limits<std::int64_t>;
    const auto length = bounds.minimum_length;
    std::uint64_t answer = 0;
    std::int64_t x = 0, y = 0;
    for (std::size_t r = 0; r < length - 1; ++r) x = AddSubarraySumPrefix(x, values[r]);
    for (std::size_t r = length; r <= values.size(); ++r)
    {
        x = AddSubarraySumPrefix(x, values[r - 1]);
        // Both prefix sums fit, but their difference need not.
        if (y > 0 && x < Limits::min() + y) answer += !bounds.minimum_sum;
        else if (y < 0 && x > Limits::max() + y) answer += !bounds.maximum_sum;
        else answer += x - y >= bounds.minimum_sum.value_or(Limits::min())
                    && x - y <= bounds.maximum_sum.value_or(Limits::max());
        y += values[r - length];
    }
    return answer;
}

inline std::uint64_t CountNonnegativeSubarraySums(std::span<const std::int64_t> values, SubarraySumBounds bounds)
{
    std::uint64_t answer = 0;
    std::size_t first = 0, stop = 0;
    std::int64_t sum = 0, first_sum = 0, stop_sum = 0;
    for (std::size_t right = 1; right <= values.size(); ++right)
    {
        sum = AddSubarraySumPrefix(sum, values[right - 1]);
        if (right < bounds.minimum_length) continue;
        // 左端を右に動かすほど区間和が減るため、上下限で許される左端は連続する。
        if (bounds.maximum_sum)
        {
            while (first < right && sum - first_sum > *bounds.maximum_sum)
            {
                first_sum += values[first++];
            }
        }
        if (bounds.minimum_sum)
        {
            while (stop < right && sum - stop_sum >= *bounds.minimum_sum)
            {
                stop_sum += values[stop++];
            }
        }
        else
        {
            stop = right;
        }
        const std::size_t first_by_length = right > bounds.maximum_length ? right - bounds.maximum_length : 0;
        const std::size_t begin = std::max(first, first_by_length);
        const std::size_t end = std::min(stop, right - bounds.minimum_length + 1);
        if (begin < end)
        {
            answer += end - begin;
        }
    }
    return answer;
}

// Stable byte passes give the order of the prefix indices without comparison sorting.
inline std::vector<int> OrderedSubarrayPrefixes(const std::vector<std::int64_t> &prefix,
                                                std::int64_t minimum, std::uint64_t width)
{
    // Only sort the first index of each run. Ignore constant zero bytes
    // (including common trailing factors of two in the input).
    std::vector<int> order;
    order.reserve(prefix.size());
    order.push_back(0);
    std::uint64_t mask = std::uint64_t(prefix[0]) - std::uint64_t(minimum);
    for (int i = 1; i < int(prefix.size()); ++i)
    {
        if (prefix[i] == prefix[i - 1]) continue;
        order.push_back(i);
        mask |= std::uint64_t(prefix[i]) - std::uint64_t(minimum);
    }
    std::vector<int> tmp(order.size());
    for (int shift = std::countr_zero(mask); shift < std::bit_width(width); shift += 8)
    {
        if (((mask >> shift) & 255) == 0) continue;
        const auto digit = [&](int i) {
            return ((std::uint64_t(prefix[i]) - std::uint64_t(minimum)) >> shift) & 255;
        };
        std::array<int, 256> pos{};
        for (int i : order) ++pos[digit(i)];
        int total = 0;
        for (auto &x : pos)
        {
            total += x;
            x = total - x;
        }
        for (int i : order) tmp[pos[digit(i)]++] = i;
        order.swap(tmp);
    }
    return order;
}

// All thresholds move in sorted order. Clip before subtraction, including INT64_MIN.
inline std::vector<int> SubarrayPrefixLimits(const std::vector<std::int64_t> &keys,
                                             std::int64_t offset, bool upper)
{
    int j = 0;
    const auto size = static_cast<int>(keys.size());
    std::vector<int> result;
    result.reserve(size);
    for (auto value : keys)
    {
        if (offset > 0 && value < std::numeric_limits<std::int64_t>::min() + offset)
        {
            result.push_back(0);
            continue;
        }
        if (offset < 0 && value > std::numeric_limits<std::int64_t>::max() + offset)
        {
            result.push_back(size);
            continue;
        }
        const auto limit = value - offset;
        while (j < size && keys[j] < limit) ++j;
        result.push_back(j + (upper && j < size && keys[j] == limit));
    }
    return result;
}

// Wide gaps can separate just a handful of distinct sums, e.g. alternating
// large positive and negative terms. Bound the trial cost by a constant per key.
inline bool TrySmallSubarrayRanks(const std::vector<std::int64_t> &prefix,
                                  std::vector<std::int64_t> &keys, std::vector<int> &ranks)
{
    constexpr int capacity = 64;
    std::array<int, 256> slot{};
    std::array<int, capacity> remap{};
    for (std::size_t i = 0; i < prefix.size(); ++i)
    {
        const auto x = prefix[i];
        auto h = (std::uint64_t(x) * 0x9e3779b97f4a7c15ULL) >> 56;
        const auto home = h;
        while (slot[h] && keys[slot[h] - 1] != x)
        {
            h = (h + 1) & 255;
            if (((h - home) & 255) == 4) return false;
        }
        if (slot[h] == 0)
        {
            if (keys.size() == capacity) return false;
            keys.push_back(x);
            slot[h] = int(keys.size());
        }
        ranks[i] = slot[h] - 1;
    }
    const auto original = keys;
    std::sort(keys.begin(), keys.end());
    for (std::size_t i = 0; i < keys.size(); ++i)
        remap[i] = int(std::lower_bound(keys.begin(), keys.end(), original[i]) - keys.begin());
    for (int &rank : ranks) rank = remap[rank];
    return true;
}

inline std::uint64_t CountSignedSubarraySums(const std::vector<std::int64_t> &prefix, SubarraySumBounds bounds)
{
    using U = std::uint64_t;
    const auto first = bounds.minimum_length, last = bounds.maximum_length;
    U answer = 0;
    const auto minimum = *std::min_element(prefix.begin(), prefix.end());
    const auto maximum = *std::max_element(prefix.begin(), prefix.end());
    const U width = U(maximum) - U(minimum);
    std::vector<int> ranks(prefix.size());
    std::vector<std::int64_t> keys;
    if (width < prefix.size())
    {
        keys.resize(width + 1);
        for (U i = 0; i <= width; ++i) keys[i] = minimum + std::int64_t(i);
        for (std::size_t i = 0; i < prefix.size(); ++i) ranks[i] = int(prefix[i] - minimum);
    }
    else if (!TrySmallSubarrayRanks(prefix, keys, ranks))
    {
        keys.clear();
        keys.reserve(prefix.size());
        const auto order = OrderedSubarrayPrefixes(prefix, minimum, width);
        for (int i : order)
        {
            if (keys.empty() || keys.back() != prefix[i]) keys.push_back(prefix[i]);
            ranks[i] = static_cast<int>(keys.size()) - 1;
        }
        if (order.size() < prefix.size())
            for (std::size_t i = 1; i < prefix.size(); ++i)
                if (prefix[i] == prefix[i - 1]) ranks[i] = ranks[i - 1];
    }
    const auto size = static_cast<int>(keys.size());
    if (bounds.minimum_sum && bounds.minimum_sum == bounds.maximum_sum)
    {
        // Map each left prefix to the required right prefix. A missing key
        // maps to a sentinel just past the last queried rank.
        const auto target = *bounds.minimum_sum;
        std::vector<int> match;
        if (target != 0)
        {
            match.assign(size, size);
            const auto lower = SubarrayPrefixLimits(keys, target, false);
            for (int i = 0; i < size; ++i)
            {
                const int j = lower[i];
                if (j < size && U(keys[i]) - U(keys[j]) == U(target)) match[j] = i;
            }
        }
        std::vector<int> freq(keys.size() + 1);
        const auto index = [&](std::size_t i) { return target ? match[ranks[i]] : ranks[i]; };
        for (std::size_t r = first; r < prefix.size(); ++r)
        {
            ++freq[index(r - first)];
            if (r > last) --freq[index(r - last - 1)];
            answer += freq[ranks[r]];
        }
        return answer;
    }
    const auto lower = bounds.maximum_sum ? SubarrayPrefixLimits(keys, *bounds.maximum_sum, false)
                                          : std::vector<int>();
    const auto upper = bounds.minimum_sum ? SubarrayPrefixLimits(keys, *bounds.minimum_sum, true)
                                          : std::vector<int>();
    FenwickTree<int> active(size);
    for (std::size_t r = first; r < prefix.size(); ++r)
    {
        active.add(ranks[r - first], 1);
        if (r > last) active.add(ranks[r - last - 1], -1);
        const int begin = lower.empty() ? 0 : lower[ranks[r]];
        const int end = upper.empty() ? size : upper[ranks[r]];
        answer += static_cast<std::uint64_t>(active.sum(begin, end));
    }
    return answer;
}
} // namespace reinsirk::detail

[[nodiscard]] inline std::uint64_t count_subarrays_by_sum(std::span<const std::int64_t> values, SubarraySumBounds bounds = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (bounds.minimum_length == 0 || bounds.minimum_length > bounds.maximum_length)
    {
        throw std::invalid_argument("count_subarrays_by_sum: invalid lengths");
    }
    if (bounds.minimum_sum && bounds.maximum_sum && *bounds.minimum_sum > *bounds.maximum_sum)
    {
        throw std::invalid_argument("count_subarrays_by_sum: invalid sums");
    }
#endif
    if (values.size() < bounds.minimum_length)
    {
        return 0;
    }
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckSubarraySumCountSize(values.size());
    if (!bounds.minimum_sum && !bounds.maximum_sum)
    {
#ifndef SKIP_RUNTIME_CHECKS
        std::int64_t prefix = 0;
        for (auto x : values) prefix = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::AddSubarraySumPrefix(prefix, x);
#endif
        const std::uint64_t longest = values.size() - bounds.minimum_length + 1;
        const auto lengths = std::min(values.size(), bounds.maximum_length) - bounds.minimum_length + 1;
        return lengths * (2 * longest - lengths + 1) / 2;
    }
    if (bounds.minimum_length == bounds.maximum_length)
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CountFixedLengthSubarraySums(values, bounds);
    if (std::ranges::all_of(values, [](auto x) { return x >= 0; }))
    {
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CountNonnegativeSubarraySums(values, bounds);
    }
    std::vector<std::int64_t> prefix(values.size() + 1);
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        prefix[i + 1] = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::AddSubarraySumPrefix(prefix[i], values[i]);
    }

    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CountSignedSubarraySums(prefix, bounds);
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
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n{}, maximum_length{};
    std::int64_t minimum_sum{};
    verify_in >> n >> maximum_length >> minimum_sum;
    std::vector<std::int64_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    verify_out << sirkit::count_subarrays_by_sum(values, {.minimum_sum = minimum_sum, .maximum_length = maximum_length}) << '\n';
}
