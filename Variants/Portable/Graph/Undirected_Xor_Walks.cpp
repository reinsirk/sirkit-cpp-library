// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Undirected_Xor_Walks.cpp
// 参考（数学的構成）: https://atcoder.jp/contests/abc451/editorial/18047/print
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/undirected_xor_walks.md
//
// API一覧
// XorWalkEdge{from,to,weight}: 0始まりの頂点とuint64_tの辺重み。自己ループと多重辺も可。
// UndirectedXorWalks(n,edges): n頂点m辺の無向グラフ。64ビット固定でO(n+m+1)時間、O(n+1)領域。
//   頂点と辺は何度でも通れる。同じ頂点での空の歩道のXORは0。
// size()/empty()/component_count(): 頂点数、空判定、連結成分数。各O(1)。
// connected(u,v)/component_size(v)/xor_rank(v): 連結判定、成分の頂点数、閉じた歩道のXORの次元。各O(1)。
// min_xor(u,v)/max_xor(u,v): 歩道のXORの最小値と最大値。各O(1)。
// kth_xor(u,v,k): 異なるXORを小さい順に並べた0始まりのk番目。O(64)。範囲外はnullopt。
//   最小、最大、k番目はいずれも到達不能ならnullopt。attainable(u,v,x)はXORがxの歩道の有無。O(64)。
// pair_count(): 連結な頂点組u<vの総数。O(1)。以下はそのうち最小XORが条件を満たす組数。
// count_pairs_below(x)/count_pairs_at_most(x)/count_pairs_equal(x): x未満、以下、等しい組数。
// count_pairs_in(lo,hi): 閉区間[lo,hi]に入る組数。lo>hiなら0。各計数はO(64(n+1))時間、追加O(64)領域。
// 同梱のXorBasisとPairXorOrderは各原本のAPI一覧を参照。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
#ifndef SIRKIT_XOR_BASIS_DEFINED
#define SIRKIT_XOR_BASIS_DEFINED
class XorBasis {
    std::array<std::uint64_t, 64> basis_{};
    unsigned rank_ = 0;
    bool dependent_ = false;
public:
    bool insert(std::uint64_t value) noexcept {
        for (unsigned bit = 64; bit != 0;) {
            --bit;
            if (((value >> bit) & 1) == 0) continue;
            if (basis_[bit] != 0) value ^= basis_[bit];
            else { basis_[bit] = value; ++rank_; return true; }
        }
        dependent_ = true;
        return false;
    }
    void merge(const XorBasis& other) noexcept {
        // 自己結合でも非零基底の値は変化せず、従属性だけが増える。
        for (auto value : other.basis_) if (value != 0) insert(value);
        dependent_ = dependent_ || other.dependent_;
    }
    bool contains(std::uint64_t value) const noexcept {
        for (unsigned bit = 64; bit != 0;) {
            --bit;
            if (((value >> bit) & 1) != 0) value ^= basis_[bit];
        }
        return value == 0;
    }
    bool contains_nonempty(std::uint64_t value) const noexcept { return value == 0 ? dependent_ : contains(value); }
    std::uint64_t max_xor(std::uint64_t seed = 0) const noexcept {
        for (unsigned bit = 64; bit != 0;) { --bit; seed = std::max(seed, seed ^ basis_[bit]); }
        return seed;
    }
    std::uint64_t min_xor(std::uint64_t seed = 0) const noexcept {
        for (unsigned bit = 64; bit != 0;) { --bit; seed = std::min(seed, seed ^ basis_[bit]); }
        return seed;
    }
    std::optional<std::uint64_t> kth(std::uint64_t k) const noexcept {
        if (rank_ < 64 && k >= (std::uint64_t{1} << rank_)) return std::nullopt;
        auto reduced = basis_;
        for (unsigned bit = 0; bit < 64; ++bit) {
            if (reduced[bit] == 0) continue;
            for (unsigned lower = 0; lower < bit; ++lower)
                if (((reduced[bit] >> lower) & 1) != 0) reduced[bit] ^= reduced[lower];
        }
        std::uint64_t result = 0;
        unsigned position = 0;
        for (auto value : reduced) {
            if (value == 0) continue;
            if (((k >> position) & 1) != 0) result ^= value;
            ++position;
        }
        return result;
    }
    unsigned rank() const noexcept { return rank_; }
    bool has_nonempty_zero() const noexcept { return dependent_; }
    void clear() noexcept { basis_.fill(0); rank_ = 0; dependent_ = false; }
    void swap(XorBasis& other) noexcept { basis_.swap(other.basis_); std::swap(rank_, other.rank_); std::swap(dependent_, other.dependent_); }
};
#endif

#ifndef SIRKIT_PAIR_ORDER_SORT_DEFINED
#define SIRKIT_PAIR_ORDER_SORT_DEFINED
namespace detail {
template <class T>
bool try_pair_frequency_sort(std::vector<T> &values)
{
    // Sparse keys across many bytes can make a full radix pass expensive.
    // Try a bounded frequency table first. Failure leaves the input intact.
    struct Entry
    {
        T key;
        std::uint32_t count;
    };
    std::array<Entry, 1024> table{};
    std::array<std::size_t, 256> slots;
    std::size_t used = 0;
    const auto slot = [](T x) {
        std::uint64_t v = x;
        v ^= v >> 29;
        v *= 0x9e3779b97f4a7c15ULL;
        return v >> 54;
    };
    for (T x : values)
    {
        auto j = slot(x);
        for (unsigned probe = 0; probe < 8 && table[j].count && table[j].key != x; ++probe)
            j = (j + 1) % table.size();
        auto &entry = table[j];
        if (!entry.count)
        {
            if (used == slots.size()) return false;
            slots[used++] = j;
            entry.key = x;
        }
        else if (entry.key != x) return false;
        ++entry.count;
    }
    std::sort(slots.begin(), slots.begin() + used,
              [&](auto x, auto y) { return table[x].key < table[y].key; });
    auto dest = values.begin();
    for (std::size_t i = 0; i < used; ++i)
    {
        const auto &entry = table[slots[i]];
        dest = std::fill_n(dest, entry.count, entry.key);
    }
    return true;
}

// All callers enforce n <= UINT32_MAX. Unsigned offsets from the smallest
// key stay ordered even when subtracting across both signed endpoints.
template <class T>
void sort_pair_values(std::vector<T> &values)
{
    using U = std::make_unsigned_t<T>;
    if (std::is_sorted(values.begin(), values.end())) return;
    if (std::is_sorted(values.rbegin(), values.rend()))
    {
        std::reverse(values.begin(), values.end());
        return;
    }
    const auto n = values.size();
    if (n < 1024)
    {
        std::sort(values.begin(), values.end());
        return;
    }
    if (try_pair_frequency_sort(values)) return;
    const U low = U(*std::min_element(values.begin(), values.end()));
    U changed = 0;
    for (T x : values) changed |= U(U(x) - low);
    auto buffer = std::make_unique_for_overwrite<T[]>(n);
    T *from = values.data(), *to = buffer.get();
    for (int shift = 0; shift < std::numeric_limits<U>::digits; shift += 8)
    {
        if (!((changed >> shift) & 255)) continue;
        const auto digit = [=](T x) { return (U(U(x) - low) >> shift) & 255; };
        std::array<std::uint32_t, 256> offsets{};
        for (std::size_t j = 0; j < n; ++j) ++offsets[digit(from[j])];
        std::uint32_t total = 0;
        for (auto &x : offsets)
        {
            total += x;
            x = total - x;
        }
        for (std::size_t j = 0; j < n; ++j) to[offsets[digit(from[j])]++] = from[j];
        std::swap(from, to);
    }
    if (from != values.data()) std::copy_n(from, n, values.begin());
}
} // namespace detail
#endif

#ifndef SIRKIT_PAIR_XOR_ORDER_DEFINED
#define SIRKIT_PAIR_XOR_ORDER_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{

inline void CheckPairXorSize(std::size_t size)
{
    if (size > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("PairXorOrder: too many values");
    }
}

}

template <std::unsigned_integral T = std::uint64_t>
    requires(!std::same_as<T, bool> && sizeof(T) <= sizeof(std::uint64_t))
class PairXorOrder
{
    struct Range
    {
        std::uint32_t begin, end;

        [[nodiscard]] std::uint64_t size() const
        {
            return end - begin;
        }
    };

    struct Pair
    {
        Range first, second;
    };

    struct Bucket
    {
        std::vector<Pair> pairs;
        std::uint64_t count = 0;

        void add(Range first, Range second)
        {
            if (first.size() == 0 || second.size() == 0)
            {
                return;
            }
            const auto ways = first.begin == second.begin
                                  ? PairCount(first.size())
                                  : first.size() * second.size();
            if (ways != 0)
            {
                pairs.push_back({first, second});
                count += ways;
            }
        }

        void clear()
        {
            pairs.clear();
            count = 0;
        }
    };

public:
    explicit PairXorOrder(std::vector<T> values) : values_(std::move(values))
    {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckPairXorSize(values_.size());
        // A dominant key can hide a large number of rare keys. Sort only
        // the exceptions, then restore every occurrence at its exact rank.
        const auto n = values_.size();
        if (n >= 1024 && values_[1] == values_[n / 2 + 1] && values_[1] == values_[n - 2])
        {
            const T x = values_[1];
            values_.erase(std::remove(values_.begin(), values_.end(), x), values_.end());
            detail::sort_pair_values(values_);
            values_.insert(std::lower_bound(values_.begin(), values_.end(), x), n - values_.size(), x);
        }
        else detail::sort_pair_values(values_);
    }

    [[nodiscard]] std::uint64_t pair_count() const noexcept
    {
        return PairCount(values_.size());
    }

    [[nodiscard]] T kth(std::uint64_t k) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (k >= pair_count())
        {
            throw std::out_of_range("PairXorOrder: rank");
        }
#endif
        if (k == 0)
        {
            T best = static_cast<T>(values_[0] ^ values_[1]);
            if (best == 0) return 0;
            for (std::size_t i = 2; i < values_.size(); ++i)
                best = std::min(best, static_cast<T>(values_[i - 1] ^ values_[i]));
            return best;
        }
        return static_cast<T>(Search<true>(BitWidth(), k));
    }

    [[nodiscard]] std::uint64_t count_less(T bound) const
    {
        if (pair_count() == 0 || bound == 0)
        {
            return 0;
        }
        const int bits = BitWidth();
        if (std::bit_width(bound) > bits)
        {
            return pair_count();
        }
        return Search<false>(bits, bound);
    }

private:
    [[nodiscard]] static std::uint64_t PairCount(std::uint64_t size) noexcept
    {
        return size * (size - 1) / 2;
    }

    [[nodiscard]] int BitWidth() const
    {
        return std::bit_width(static_cast<T>(values_.front() ^ values_.back()));
    }

    [[nodiscard]] std::pair<Range, Range> Split(Range range, T bit) const
    {
        if (values_[range.begin] & bit) return {{range.begin, range.begin}, range};
        if (!(values_[range.end - 1] & bit)) return {range, {range.end, range.end}};
        auto it = std::partition_point(values_.begin() + range.begin, values_.begin() + range.end,
                                       [&](T value)
                                       {
                                           return (value & bit) == 0;
                                       });
        const auto middle = static_cast<std::uint32_t>(it - values_.begin());
        return {{range.begin, middle}, {middle, range.end}};
    }

    template <bool Select>
    std::uint64_t Finish(const Bucket &current, std::uint64_t query, int level, T prefix) const
    {
        std::vector<T> candidates;
        const int shift = std::max(0, level - 7);
        std::array<std::size_t, 256> counts{};
        if constexpr (Select)
            if (shift) candidates.reserve(current.count);
        std::uint64_t less = 0;
        for (const auto &[a, b] : current.pairs)
        {
            for (auto i = a.begin; i < a.end; ++i)
            {
                const auto start = a.begin == b.begin ? i + 1 : b.begin;
                for (auto j = start; j < b.end; ++j)
                {
                    const T x = values_[i] ^ values_[j];
                    if constexpr (Select)
                    {
                        ++counts[(x >> shift) & 255];
                        if (shift) candidates.push_back(x);
                    }
                    else less += x < query;
                }
            }
        }
        if constexpr (!Select) return less;
        std::size_t bucket = 0;
        while (query >= counts[bucket]) query -= counts[bucket++];
        if (!shift) return prefix | bucket;
        auto l = candidates.begin();
        auto r = std::remove_if(l, candidates.end(), [&](T x) { return ((x >> shift) & 255) != bucket; });
        const auto nth = l + query;
        T bit = T{1} << (shift - 1);
        while (r - l > 1 && bit)
        {
            auto mid = std::partition(l, r, [bit](T x) { return !(x & bit); });
            if (nth < mid) r = mid;
            else l = mid;
            bit >>= 1;
        }
        return *nth;
    }

    template <bool Select>
    std::uint64_t Search(int bits, std::uint64_t query) const
    {
        std::uint64_t answer = 0;
        const Range all{0, static_cast<std::uint32_t>(values_.size())};
        Bucket current, same, different;
        current.add(all, all);
        for (int level = bits - 1; level >= 0 && !current.pairs.empty(); --level)
        {
            const auto bit = static_cast<T>(T{1} << level);
            // Switch only when the number of actual pairs is linear and
            // each range pair represents few combinations on average.
            if (current.count <= values_.size() && current.count <= 8 * std::uint64_t(current.pairs.size()))
            {
                const auto result = Finish<Select>(current, query, level, static_cast<T>(answer));
                return Select ? result : answer + result;
            }
            if constexpr (!Select)
            {
                if (!(query & (std::uint64_t(bit) * 2 - 1))) break;
            }
            same.clear();
            different.clear();
            for (const auto &[first, second] : current.pairs)
            {
                const auto [a0, a1] = Split(first, bit);
                if (first.begin == second.begin)
                {
                    same.add(a0, a0);
                    same.add(a1, a1);
                    if (Select || (query & bit)) different.add(a0, a1);
                }
                else
                {
                    const auto [b0, b1] = Split(second, bit);
                    same.add(a0, b0);
                    same.add(a1, b1);
                    if (Select || (query & bit))
                    {
                        different.add(a0, b1);
                        different.add(a1, b0);
                    }
                }
            }
            const bool take_one = Select ? query >= same.count : (query & bit) != 0;
            if (take_one)
            {
                if constexpr (Select)
                {
                    query -= same.count;
                    answer |= bit;
                }
                else answer += same.count;
            }
            Bucket &next = take_one ? different : same;
            current.count = next.count;
            current.pairs.swap(next.pairs);
        }
        return answer;
    }

    std::vector<T> values_;
};

#endif

#ifndef SIRKIT_XOR_WALK_EDGE_DEFINED
#define SIRKIT_XOR_WALK_EDGE_DEFINED

struct XorWalkEdge
{
    int from, to;
    std::uint64_t weight;
};

namespace detail
{
inline void check_xor_walk_vertex(int vertex, int n)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (vertex < 0 || vertex >= n)
    {
        throw std::out_of_range("XOR walk: vertex out of range");
    }
#else
    (void)vertex;
    (void)n;
#endif
}
} // namespace detail

#endif

#ifndef SIRKIT_UNDIRECTED_XOR_WALKS_DEFINED
#define SIRKIT_UNDIRECTED_XOR_WALKS_DEFINED

class UndirectedXorWalks
{
    using Word = std::uint64_t;
    using Range = std::span<const Word>;
    using Edges = std::span<const XorWalkEdge>;

    static constexpr int kDirect = 32;
    static constexpr int kBatchRank = 8;
    static constexpr std::size_t kBlock = 256;
    static constexpr std::size_t kTableThreshold = 8 * kBlock;

    struct Part
    {
        int size;
        // 次元が0か1の成分は、基底を別に確保せず maximum だけで表せる。
        int index = -1;
        Word maximum = 0;
    };
    struct Basis
    {
        // 各行の最上位ビットは他の行に含まれない。上位から順に並べる。
        std::vector<Word> rows;

        // 各行から最上位ビットを除いた値が、0か共通の tail になる場合。
        Word pivots = 0, parity = 0, tail = 0;
        struct Byte
        {
            unsigned shift = 0;
            std::array<Word, 256> correction{};
        };
        std::vector<Byte> bytes;
        std::size_t stable_blocks = 0;

        Word eliminate(Word x) const
        {
            for (Word y : rows)
            {
                x = std::min(x, x ^ y);
            }
            return x;
        }

        void insert(Word x)
        {
            const Word y = eliminate(x);
            if (!y)
            {
                return;
            }
            for (Word &u : rows)
            {
                u = std::min(u, u ^ y);
            }
            rows.insert(std::lower_bound(rows.begin(), rows.end(), y, std::greater<>{}), y);
            // 行が変われば、変換用のマスクと表も作り直す。
            pivots = 0;
            bytes.clear();
            stable_blocks = 0;
        }

        void prepare_masks()
        {
            if (rows.size() < kBatchRank)
            {
                return;
            }
            Word mask = 0;
            parity = tail = 0;
            for (Word x : rows)
            {
                Word bit = std::bit_floor(x);
                mask |= bit;
                if (x != bit)
                {
                    if (tail && tail != (x ^ bit))
                    {
                        return;
                    }
                    tail = x ^ bit;
                    parity |= bit;
                }
            }
            pivots = mask;
        }

        // 消去する行は入力のピボット位置のビットだけで決まる。
        // 同じ基底を何度も使う場合に限り、8ビットごとの補正値を作る。
        void prepare_tables()
        {
            if (pivots || !bytes.empty() || rows.size() < kBatchRank)
            {
                return;
            }
            std::array<Word, 65> by_width{};
            Word mask = 0;
            for (Word y : rows)
            {
                by_width[std::bit_width(y)] = y;
                mask |= std::bit_floor(y);
            }
            for (unsigned shift = 0; shift < 64; shift += 8)
            {
                if (!((mask >> shift) & 255))
                {
                    continue;
                }
                auto &entry = bytes.emplace_back();
                entry.shift = shift;
                for (unsigned i = 0; i < 8; ++i)
                {
                    auto size = 1u << i;
                    for (unsigned j = 0; j < size; ++j)
                    {
                        entry.correction[size + j] = entry.correction[j] ^ by_width[shift + i + 1];
                    }
                }
            }
        }

        Word canonical(Word x) const
        {
            if (pivots)
            {
                return (x & ~pivots) ^ ((std::popcount(x & parity) & 1) * tail);
            }
            if (bytes.empty())
            {
                return eliminate(x);
            }
            Word y = x;
            for (const auto &e : bytes)
            {
                y ^= e.correction[(x >> e.shift) & 255];
            }
            return y;
        }

        void project(std::span<Word> values) const
        {
            if (pivots)
            {
                if (!tail)
                {
                    for (auto &x : values)
                    {
                        x &= ~pivots;
                    }
                }
                else
                {
                    for (auto &x : values)
                    {
                        x = (x & ~pivots) ^ ((std::popcount(x & parity) & 1) * tail);
                    }
                }
                return;
            }
            if (!bytes.empty())
            {
                for (auto &x : values)
                {
                    x = canonical(x);
                }
                return;
            }
            while (!values.empty())
            {
                auto block = values.first(std::min(kBlock, values.size()));
                for (Word y : rows)
                {
                    for (auto &x : block)
                    {
                        x = std::min(x, x ^ y);
                    }
                }
                values = values.subspan(block.size());
            }
        }

        void batch(std::span<Word> values)
        {
            if (!stable_blocks)
            {
                prepare_masks();
            }
            if (stable_blocks == kTableThreshold / kBlock)
            {
                prepare_tables();
            }
            ++stable_blocks;
            project(values);
            // 残った行は同じブロックの中で従属することもある。
            for (Word x : values)
            {
                if (x)
                {
                    insert(x);
                }
            }
        }

        Word finish(int size)
        {
            prepare_masks();
            if (size >= static_cast<int>(kTableThreshold))
            {
                prepare_tables();
            }
            Word result = 0;
            for (Word x : rows)
            {
                result ^= x;
            }
            return result;
        }
    };

public:
    UndirectedXorWalks(int n, std::span<const XorWalkEdge> edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0)
        {
            throw std::invalid_argument("undirected XOR walks: negative vertex count");
        }
#endif
        component_.assign(n, -1);
        reduced_.resize(n);
        Word used = build_forest(edges);
        if (edges.size() > static_cast<std::size_t>(n - component_count()))
        {
            unsigned limit = std::popcount(used);
            // 孤立点を除く全辺が同じ成分なら、成分別に振り分けずに処理できる。
            // 頂点が2個以上の成分が一つでも、外の自己ループは別に処理する。
            const int active = component_[edges.front().from];
            const auto same_part = [&](const XorWalkEdge &e) { return component_[e.from] == active; };
            const bool together = component_count() == 1 ||
                                  (parts_[active].size == n - component_count() + 1 &&
                                   std::all_of(edges.begin(), edges.end(), same_part));
            if (together)
            {
                build_connected(edges, limit, parts_[active]);
            }
            else
            {
                build_components(edges, limit);
            }
        }
        index_pairs();
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(component_.size());
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return component_.empty();
    }

    [[nodiscard]] int component_count() const noexcept
    {
        return static_cast<int>(parts_.size());
    }

    [[nodiscard]] int component_size(int v) const
    {
        detail::check_xor_walk_vertex(v, size());
        return parts_[component_[v]].size;
    }

    [[nodiscard]] bool connected(int u, int v) const
    {
        detail::check_xor_walk_vertex(u, size());
        detail::check_xor_walk_vertex(v, size());
        return component_[u] == component_[v];
    }

    [[nodiscard]] unsigned xor_rank(int v) const
    {
        detail::check_xor_walk_vertex(v, size());
        const auto id = parts_[component_[v]].index;
        return id < 0 ? static_cast<unsigned>(parts_[component_[v]].maximum != 0)
                      : static_cast<unsigned>(bases_[id].rows.size());
    }

    [[nodiscard]] std::optional<Word> min_xor(int u, int v) const
    {
        if (!connected(u, v))
        {
            return std::nullopt;
        }
        return reduced_[u] ^ reduced_[v];
    }

    [[nodiscard]] std::optional<Word> max_xor(int u, int v) const
    {
        auto x = min_xor(u, v);
        if (!x)
        {
            return std::nullopt;
        }
        return *x ^ parts_[component_[u]].maximum;
    }

    [[nodiscard]] bool attainable(int u, int v, Word x) const
    {
        auto lo = min_xor(u, v);
        if (!lo)
        {
            return false;
        }
        const int id = parts_[component_[u]].index;
        return *lo == x ||
               (id < 0 ? (*lo ^ x) == parts_[component_[u]].maximum : !bases_[id].canonical(*lo ^ x));
    }

    // 上位のピボットで先に大小が決まる。kの下位ビットは末尾の行に対応する。
    [[nodiscard]] std::optional<Word> kth_xor(int u, int v, Word k) const
    {
        auto lo = min_xor(u, v);
        if (!lo || k == 0)
        {
            return lo;
        }
        const int id = parts_[component_[u]].index;
        if (id < 0)
        {
            Word y = parts_[component_[u]].maximum;
            if (k == 1 && y)
            {
                return *lo ^ y;
            }
            return std::nullopt;
        }
        if (static_cast<unsigned>(std::bit_width(k)) > bases_[id].rows.size())
        {
            return std::nullopt;
        }
        const auto &rows = bases_[id].rows;
        Word x = *lo;
        for (; k; k &= k - 1)
        {
            x ^= rows[rows.size() - 1 - std::countr_zero(k)];
        }
        return x;
    }

    [[nodiscard]] Word pair_count() const noexcept
    {
        return empty() ? 0 : pairs_;
    }

    [[nodiscard]] Word count_pairs_at_most(Word bound) const
    {
        if (bound >= mask_)
        {
            return pair_count();
        }
        const auto &values = grouped_.empty() ? reduced_ : grouped_;
        Word count = 0;
        std::span<const Word> rest(values);
        for (const auto &part : parts_)
        {
            auto a = rest.first(part.size);
            count += part.size <= kDirect ? direct(a, bound) : within(a, bound);
            rest = rest.subspan(part.size);
        }
        return count;
    }

    [[nodiscard]] Word count_pairs_below(Word x) const
    {
        return x ? count_pairs_at_most(x - 1) : 0;
    }

    [[nodiscard]] Word count_pairs_in(Word low, Word high) const
    {
        if (low > high || low > mask_)
        {
            return 0;
        }
        return count_pairs_at_most(high) - count_pairs_below(low);
    }

    [[nodiscard]] Word count_pairs_equal(Word x) const
    {
        return count_pairs_in(x, x);
    }

private:
    // 負の親は根。値の絶対値は、併合中は頂点数、併合後は成分番号+1。
    Word build_forest(Edges edges)
    {
        int n = size(), count = n;
        Word used = 0;
        for (const auto &[u, v, w] : edges)
        {
            detail::check_xor_walk_vertex(u, n);
            detail::check_xor_walk_vertex(v, n);
            used |= w;
            if (count == 1)
            {
                continue;
            }
            int a = find_root(u), b = find_root(v);
            if (a == b)
            {
                continue;
            }
            if (component_[a] > component_[b])
            {
                std::swap(a, b);
            }
            component_[a] += component_[b];
            component_[b] = a;
            reduced_[b] = reduced_[u] ^ reduced_[v] ^ w;
            --count;
        }
        parts_.reserve(count);
        for (int u = 0; u < n; ++u)
        {
            if (component_[u] < 0)
            {
                int length = -component_[u];
                pairs_ += pairs(length);
                component_[u] = ~static_cast<int>(parts_.size());
                parts_.push_back({length});
            }
            else
            {
                find_root(u);
            }
        }
        for (auto &p : component_)
        {
            if (p >= 0)
            {
                p = component_[p];
            }
        }
        for (auto &p : component_)
        {
            p = ~p;
        }
        return used;
    }

    // 基底が全重みの使用ビットを張れば、残りの閉路はすべて従属。
    void build_connected(Edges edges, unsigned limit, Part &part)
    {
        Basis b;
        std::array<Word, kBlock> values;
        while (!edges.empty() && b.rows.size() < limit)
        {
            auto block = edges.first(std::min(edges.size(), kBlock));
            for (std::size_t j = 0; j < block.size(); ++j)
            {
                const auto &[u, v, w] = block[j];
                values[j] = reduced_[u] ^ reduced_[v] ^ w;
            }
            b.batch(std::span(values).first(block.size()));
            edges = edges.subspan(block.size());
        }
        if (b.rows.empty())
        {
            return;
        }
        part.maximum = b.finish(part.size);
        if (b.rows.size() == limit)
        {
            std::fill(reduced_.begin(), reduced_.end(), Word{});
        }
        else
        {
            b.project(reduced_);
        }
        if (b.rows.size() > 1)
        {
            part.index = 0;
            bases_.push_back(std::move(b));
        }
    }

    // 異なる成分の辺が交互に現れても、消去には同じ成分の行だけを使う。
    void build_components(Edges edges, unsigned limit)
    {
        std::vector<std::vector<Word>> work;
        for (const auto &[u, v, w] : edges)
        {
            const Word x = reduced_[u] ^ w ^ reduced_[v];
            if (!x)
            {
                continue;
            }
            Part &part = parts_[component_[u]];
            int &id = part.index;
            if (id < 0)
            {
                if (!part.maximum || part.maximum == x)
                {
                    part.maximum = x;
                    continue;
                }
                id = static_cast<int>(bases_.size());
                bases_.emplace_back();
                bases_.back().insert(part.maximum);
                work.emplace_back();
            }
            Basis &b = bases_[id];
            if (b.rows.size() == limit)
            {
                continue;
            }
            if (b.rows.size() < kBatchRank)
            {
                b.insert(x);
            }
            else
            {
                auto &block = work[id];
                block.push_back(x);
                if (block.size() == kBlock)
                {
                    b.batch(block);
                    block.clear();
                }
            }
        }
        for (auto &part : parts_)
        {
            if (part.index >= 0)
            {
                auto &b = bases_[part.index];
                auto &last = work[part.index];
                if (!last.empty())
                {
                    b.batch(last);
                }
                part.maximum = b.finish(part.size);
            }
        }
        for (int u = 0; u < size(); ++u)
        {
            const auto &p = parts_[component_[u]];
            Word x = reduced_[u];
            reduced_[u] = p.index < 0 ? std::min(x, x ^ p.maximum) : bases_[p.index].canonical(x);
        }
    }

    void index_pairs()
    {
        for (auto x : reduced_)
        {
            mask_ |= x;
        }
        if (!mask_)
        {
            return;
        }
        if (component_count() == 1)
        {
            if (size() > kDirect)
            {
                grouped_ = reduced_;
                sort_labels(grouped_);
            }
            return;
        }
        std::vector<int> next(component_count());
        int start = 0;
        for (int c = 0; c < component_count(); ++c)
        {
            next[c] = start;
            start += parts_[c].size;
        }
        grouped_.resize(size());
        for (int u = 0; u < size(); ++u)
        {
            grouped_[next[component_[u]]++] = reduced_[u];
        }
        std::vector<Word> tmp;
        for (int c = 0; c < component_count(); ++c)
        {
            if (parts_[c].size > kDirect)
            {
                auto end = grouped_.begin() + next[c], first = end - parts_[c].size;
                tmp.assign(first, end);
                sort_labels(tmp);
                std::copy(tmp.begin(), tmp.end(), first);
            }
        }
    }

    static Word direct(Range a, Word bound)
    {
        Word r = 0;
        for (std::size_t i = 1; i < a.size(); ++i)
        {
            for (std::size_t j = 0; j < i; ++j)
            {
                r += ((a[i] ^ a[j]) <= bound);
            }
        }
        return r;
    }

    static void sort_labels(std::vector<Word> &a)
    {
        const auto n = a.size();
        // 同じ値が多いと見込める場合だけ、その値を取り分けて残りを整列する。
        if (a[1] == a[n / 2 + 1] && a[1] == a[n - 2])
        {
            auto x = a[1];
            a.erase(std::remove(a.begin(), a.end(), x), a.end());
            detail::sort_pair_values(a);
            a.insert(std::lower_bound(a.begin(), a.end(), x), n - a.size(), x);
        }
        else
        {
            detail::sort_pair_values(a);
        }
    }

    static Word pairs(Word n)
    {
        return n * (n - 1) / 2;
    }

    static auto split(Range v, Word bit)
    {
        auto p = std::partition_point(v.begin(), v.end(),
                                      [bit](Word x)
                                      {
                                          return !(x & bit);
                                      });
        auto half = static_cast<std::size_t>(p - v.begin());
        return std::pair(v.first(half), v.subspan(half));
    }

    // 各区間内で変化する最上位ビットより上は、どの組を選んでも XOR が同じ。
    static Word crossing(Range a, Range b, Word bound)
    {
        if (a.empty() || b.empty())
        {
            return 0;
        }
        auto bit = std::bit_floor((a.front() ^ a.back()) | (b.front() ^ b.back()));
        const Word high = ~(bit | (bit - 1)), x = a.front() ^ b.front();
        if (!bit || ((x ^ bound) & high))
        {
            return x <= bound ? Word(a.size()) * b.size() : 0;
        }
        if (Word(a.size()) * b.size() <= kDirect * kDirect)
        {
            Word r = 0;
            for (auto u : a)
            {
                for (auto v : b)
                {
                    r += ((u ^ v) <= bound);
                }
            }
            return r;
        }
        auto [a0, a1] = split(a, bit);
        auto [b0, b1] = split(b, bit);
        if (bound & bit)
        {
            return Word(a0.size()) * b0.size() + Word(a1.size()) * b1.size() + crossing(a0, b1, bound) +
                   crossing(a1, b0, bound);
        }
        return crossing(a0, b0, bound) + crossing(a1, b1, bound);
    }

    // 同じ区間の組。しきい値の該当ビットが1なら同じ側の組はすべて数える。
    static Word within(Range a, Word bound)
    {
        const auto bit = std::bit_floor(a.front() ^ a.back());
        if (!bit || (bit | (bit - 1)) <= bound)
        {
            return pairs(a.size());
        }
        if (a.size() <= kDirect)
        {
            return direct(a, bound);
        }
        auto [a0, a1] = split(a, bit);
        if (bound & bit)
        {
            return pairs(a0.size()) + pairs(a1.size()) + crossing(a0, a1, bound);
        }
        return within(a0, bound) + within(a1, bound);
    }

    int find_root(int u)
    {
        int p = component_[u];
        if (p < 0)
        {
            return u;
        }
        if (component_[p] < 0)
        {
            return p;
        }
        // 大きい木へ小さい木をつなぐので、深さは頂点数の二進桁数以下。
        int r = find_root(p);
        reduced_[u] ^= reduced_[p];
        return component_[u] = r;
    }

    std::vector<int> component_;
    std::vector<Word> reduced_, grouped_;
    std::vector<Part> parts_;
    std::vector<Basis> bases_;
    Word mask_ = 0, pairs_ = 0;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
