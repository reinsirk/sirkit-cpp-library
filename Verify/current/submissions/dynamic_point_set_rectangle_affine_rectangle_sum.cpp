#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 8cb6f589b1ea65ee94ecc438ab1255eeda3093bd89ac2b1707ca4ad2bbea19cf
// Verify: https://judge.yosupo.jp/problem/dynamic_point_set_rectangle_affine_rectangle_sum
// Submission: https://judge.yosupo.jp/submission/422756

// Library: DataStructure/Point_Rectangle_Affine_KD_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/point_rectangle_affine_kd_tree.md
//
// API一覧
// PointRectangleAffineKDTree<Mod>(points): 点の座標を登録する。各点は非活性で始まる。
// set(id,w): 点を有効化して値をwにする。再代入可。O(log(M+1))。
// range_affine(rect,a,b): 半開長方形内の有効な点だけw←a*w+b。O(√M+1)。
// range_sum(rect): 半開長方形内の有効な点の和。O(√M+1)。空長方形は0。
// size()/active_count()/is_active(id)/all_sum(): 登録数、有効数、点の状態、全体和。各O(1)。
// IDは登録時の0始まり添字。同一座標も点ごとに扱う。後から有効化した点は過去の更新を継がない。
// 座標・引数の重みと係数はint64_t。Modは正のuint32_tで既定998244353。
// M点の登録は平均O(1+M log(M+1))時間、O(M+1)領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <span>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_POINT_RECTANGLE_AFFINE_KD_TREE_DEFINED
#define SIRKIT_POINT_RECTANGLE_AFFINE_KD_TREE_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::size_t CheckedPointRectangleAffineNodeCount(std::size_t count, std::size_t capacity)
{
    if (count == 0)
    {
        return 0;
    }
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
        count > capacity / 2 + capacity % 2)
    {
        throw std::length_error("PointRectangleAffineKDTree: too many points");
    }
    return 2 * count - 1;
}
}

template <std::uint32_t Mod = 998244353>
class PointRectangleAffineKDTree
{
    static_assert(Mod > 0);

public:
    struct Point
    {
        std::int64_t x, y;
    };

    struct Rectangle
    {
        std::int64_t left, bottom, right, top;
    };

    explicit PointRectangleAffineKDTree(std::span<const Point> points = {})
    {
        const auto max_nodes = /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckedPointRectangleAffineNodeCount(points.size(), nodes_.max_size());
        if (points.empty())
        {
            return;
        }
        axes_[0] = MakeAxis(points, true);
        axes_[1] = MakeAxis(points, false);
        leaf_.resize(points.size());
        std::vector<Candidate> candidates;
        candidates.reserve(points.size());
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            candidates.push_back({{Coordinate(0, points[i].x), Coordinate(1, points[i].y)}, static_cast<Index>(i)});
        }
        const auto blocks = (points.size() + kBucket - 1) / kBucket;
        nodes_.reserve(std::min(max_nodes, 4 * blocks));
        buckets_.reserve(std::min(points.size(), 2 * blocks));
        const auto axis = SlabAxis(points);
        if (axis != -1)
        {
            BuildSlabs(candidates, axis == 0);
        }
        else
        {
            Build(candidates, true);
        }
    }

    PointRectangleAffineKDTree(const PointRectangleAffineKDTree &) = default;

    PointRectangleAffineKDTree &operator=(const PointRectangleAffineKDTree &other)
    {
        if (this != &other)
        {
            PointRectangleAffineKDTree next(other);
            axes_.swap(next.axes_);
            nodes_.swap(next.nodes_);
            buckets_.swap(next.buckets_);
            leaf_.swap(next.leaf_);
        }
        return *this;
    }

    PointRectangleAffineKDTree(PointRectangleAffineKDTree &&other) noexcept
        : axes_(std::move(other.axes_)), nodes_(std::move(other.nodes_)), buckets_(std::move(other.buckets_)), leaf_(std::move(other.leaf_))
    {
        other.nodes_.clear();
        other.buckets_.clear();
        other.leaf_.clear();
    }

    PointRectangleAffineKDTree &operator=(PointRectangleAffineKDTree &&other) noexcept
    {
        if (this != &other)
        {
            axes_ = std::move(other.axes_);
            nodes_ = std::move(other.nodes_);
            buckets_ = std::move(other.buckets_);
            leaf_ = std::move(other.leaf_);
            other.nodes_.clear();
        other.buckets_.clear();
            other.leaf_.clear();
        }
        return *this;
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(leaf_.size());
    }

    [[nodiscard]] int active_count() const noexcept
    {
        return nodes_.empty() ? 0 : static_cast<int>(nodes_[0].count);
    }

    [[nodiscard]] std::uint32_t all_sum() const noexcept
    {
        return nodes_.empty() ? 0 : nodes_[0].sum;
    }

    [[nodiscard]] bool is_active(int id) const
    {
        CheckPoint(id);
        const auto spot = leaf_[id];
        return (buckets_[nodes_[spot.node].bucket].active >> spot.lane & 1u) != 0;
    }

    void set(int id, std::int64_t value)
    {
        CheckPoint(id);
        Set(0, leaf_[id], Normalize(value));
    }

    void range_affine(Rectangle rectangle, std::int64_t a, std::int64_t b)
    {
        if (!Nonempty(rectangle) || nodes_.empty())
        {
            return;
        }
        const auto multiplier = Normalize(a);
        const auto addition = Normalize(b);
        if (multiplier == kOne && addition == 0)
        {
            return;
        }
        Update(0, Encode(rectangle), multiplier, addition);
    }

    [[nodiscard]] std::uint32_t range_sum(Rectangle rectangle)
    {
        if (!Nonempty(rectangle) || nodes_.empty())
        {
            return 0;
        }
        return Sum(0, Encode(rectangle));
    }

private:
    using Index = std::uint32_t;
    static constexpr std::uint32_t kOne = 1 % Mod;

    struct StoredPoint
    {
        std::int32_t x, y;
    };

    struct Box
    {
        std::int32_t left, bottom, right, top;
    };

    struct Node
    {
        std::int32_t low_x = 0, high_x = 0, low_y = 0, high_y = 0;
        Index right = 0;
        Index bucket = 0;
        std::uint32_t count = 0, sum = 0;
        std::uint32_t multiplier = kOne, addition = 0;
    };

    struct Candidate
    {
        StoredPoint point;
        Index id;
    };

    static constexpr unsigned kBucket = 32;
    static constexpr int kVectorLanesMinimum = 4;
    struct Leaf
    {
        std::array<std::int32_t, kBucket> x{}, y{};
        std::array<std::uint32_t, kBucket> weights{};
        std::uint32_t active = 0;
        unsigned size = 0;
    };
    struct Handle
    {
        Index node;
        unsigned lane;
    };

    std::array<std::vector<std::int64_t>, 2> axes_;
    std::vector<Node> nodes_;
    std::vector<Leaf> buckets_;
    std::vector<Handle> leaf_;

    static std::vector<std::int64_t> MakeAxis(std::span<const Point> points, bool x_axis)
    {
        const auto raw = [x_axis](const Point &point) { return x_axis ? point.x : point.y; };
        const auto fits = [raw](const Point &point)
        {
            const auto value = raw(point);
            // Retain INT32_MAX as an upper endpoint above every stored point.
            return std::numeric_limits<std::int32_t>::min() <= value &&
                   value < std::numeric_limits<std::int32_t>::max();
        };
        if (std::all_of(points.begin(), points.end(), fits))
        {
            return {};
        }
        std::vector<std::int64_t> values;
        values.reserve(points.size());
        for (const auto &point : points)
        {
            values.push_back(raw(point));
        }
        std::sort(values.begin(), values.end());
        values.erase(std::unique(values.begin(), values.end()), values.end());
        return values;
    }

    std::int32_t Coordinate(std::size_t axis, std::int64_t value) const noexcept
    {
        const auto &values = axes_[axis];
        if (values.empty())
        {
            return static_cast<std::int32_t>(std::clamp<std::int64_t>(
                value, std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()));
        }
        return static_cast<std::int32_t>(std::lower_bound(values.begin(),values.end(), value) - values.begin());
    }

    Box Encode(const Rectangle &r) const noexcept
    {
        return {Coordinate(0, r.left), Coordinate(1, r.bottom), Coordinate(0, r.right), Coordinate(1, r.top)};
    }

    void CheckPoint(int id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(id) >= leaf_.size())
        {
            throw std::out_of_range("PointRectangleAffineKDTree: invalid point ID");
        }
#else
        (void)id;
#endif
    }

    static bool Nonempty(Rectangle rect)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (rect.left > rect.right || rect.bottom > rect.top)
        {
            throw std::invalid_argument("PointRectangleAffineKDTree: reversed rectangle");
        }
#endif
        return rect.left < rect.right && rect.bottom < rect.top;
    }

    static std::uint32_t Normalize(std::int64_t value) noexcept
    {
        const auto residue = value % static_cast<std::int64_t>(Mod);
        return static_cast<std::uint32_t>(residue < 0 ? residue + Mod : residue);
    }

    static std::uint32_t Add(std::uint32_t a, std::uint32_t b) noexcept
    {
        const auto sum = std::uint64_t{a} + b;
        return static_cast<std::uint32_t>(sum >= Mod ? sum - Mod : sum);
    }

    static std::uint32_t Transform(std::uint32_t a, std::uint32_t b,
                                   std::uint32_t sum, std::uint32_t count) noexcept
    {
        const auto product = std::uint64_t{a} * sum;
        const auto offset = std::uint64_t{b} * count;
        if constexpr (Mod <= (std::uint32_t{1} << 31))
        {
            return static_cast<std::uint32_t>((product + offset) % Mod);
        }
        else
        {
            return Add(static_cast<std::uint32_t>(product % Mod), static_cast<std::uint32_t>(offset % Mod));
        }
    }

    static bool Disjoint(const Node &node, const Box &rect) noexcept
    {
        return node.high_x < rect.left || node.low_x >= rect.right ||
               node.high_y < rect.bottom || node.low_y >= rect.top;
    }

    static bool Contained(const Node &node, const Box &rect) noexcept
    {
        return rect.left <= node.low_x && node.high_x < rect.right &&
               rect.bottom <= node.low_y && node.high_y < rect.top;
    }

    static int SlabAxis(std::span<const Point> points)
    {
        if (points.size() < 1024)
        {
            return -1;
        }
        // A rectangle visits at most O(log(n+1)) nodes in each selected
        // slab, so this cutoff preserves the O(sqrt(n)) operation bound.
        const auto limit = static_cast<std::size_t>(8 * std::sqrt(static_cast<double>(points.size()))) /
                           std::bit_width(points.size());
        const auto count = [points, limit](bool x_axis)
        {
            std::set<std::int64_t> distinct;
            for (const auto &point : points)
            {
                distinct.insert(x_axis ? point.x : point.y);
                if (distinct.size() > limit)
                {
                    break;
                }
            }
            return distinct.size();
        };
        const auto x_count = count(true);
        const auto y_count = count(false);
        if (std::min(x_count, y_count) > limit)
        {
            return -1;
        }
        return x_count <= y_count ? 0 : 1;
    }

    void BuildSlabs(std::span<Candidate> candidates, bool x_axis)
    {
        const auto less = [x_axis](const Candidate &a, const Candidate &b)
        {
            if (x_axis)
            {
                return std::tie(a.point.x, a.point.y, a.id) < std::tie(b.point.x, b.point.y, b.id);
            }
            return std::tie(a.point.y, a.point.x, a.id) < std::tie(b.point.y, b.point.x, b.id);
        };
        std::sort(candidates.begin(), candidates.end(), less);
        const auto axis = [x_axis](const Candidate &c) { return x_axis ? c.point.x : c.point.y; };
        std::vector<std::size_t> starts{0};
        for (std::size_t i = 1; i < candidates.size(); ++i)
        {
            if (axis(candidates[i]) != axis(candidates[i - 1]))
            {
                starts.push_back(i);
            }
        }
        starts.push_back(candidates.size());
        BuildSlabRange(candidates, starts);
    }

    Index BuildSlabRange(std::span<Candidate> candidates, std::span<const std::size_t> starts)
    {
        const auto groups = starts.size() - 1;
        if (groups == 1)
        {
            return Build(candidates.subspan(starts.front(), starts.back() - starts.front()), true, true);
        }
        const auto index = static_cast<Index>(nodes_.size());
        nodes_.emplace_back();
        const auto middle = groups / 2;
        const auto left = BuildSlabRange(candidates, starts.first(middle + 1));
        const auto right = BuildSlabRange(candidates, starts.subspan(middle));
        Join(index, left, right);
        return index;
    }

    Index Build(std::span<Candidate> candidates, bool x_axis, bool sorted = false)
    {
        const auto index = static_cast<Index>(nodes_.size());
        nodes_.emplace_back();
        if (candidates.size() <= kBucket)
        {
            auto &node = nodes_[index];
            node.bucket = static_cast<Index>(buckets_.size());
            auto &bucket = buckets_.emplace_back();
            bucket.size = static_cast<unsigned>(candidates.size());
            const auto &first = candidates.front().point;
            node.low_x = node.high_x = first.x;
            node.low_y = node.high_y = first.y;
            for (unsigned i = 0; i < bucket.size; ++i)
            {
                const auto &[point, id] = candidates[i];
                bucket.x[i] = point.x;
                bucket.y[i] = point.y;
                leaf_[id] = {index, i};
                node.low_x = std::min(node.low_x, point.x);
                node.high_x = std::max(node.high_x, point.x);
                node.low_y = std::min(node.low_y, point.y);
                node.high_y = std::max(node.high_y, point.y);
            }
            return index;
        }
        const auto half = candidates.size() / 2;
        if (!sorted)
        {
            std::nth_element(candidates.begin(), candidates.begin() + half, candidates.end(),
                             [x_axis](const Candidate &a, const Candidate &b)
                             {
                                 if (x_axis)
                                 {
                                     return std::tie(a.point.x, a.point.y, a.id) < std::tie(b.point.x, b.point.y, b.id);
                                 }
                                 return std::tie(a.point.y, a.point.x, a.id) < std::tie(b.point.y, b.point.x, b.id);
                             });
        }
        const auto left_index = Build(candidates.first(half), !x_axis, sorted);
        const auto right_index = Build(candidates.subspan(half), !x_axis, sorted);
        Join(index, left_index, right_index);
        return index;
    }

    void Join(Index index, Index left_index, Index right_index) noexcept
    {
        auto &node = nodes_[index];
        node.right = right_index;
        const auto &left = nodes_[left_index];
        const auto &right = nodes_[right_index];
        node.low_x = std::min(left.low_x, right.low_x);
        node.high_x = std::max(left.high_x, right.high_x);
        node.low_y = std::min(left.low_y, right.low_y);
        node.high_y = std::max(left.high_y, right.high_y);
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    [[gnu::target("avx2")]]
    static std::uint32_t VectorMask(const Leaf &bucket, const Box &rect)
    {
        const auto left = _mm256_set1_epi32(rect.left);
        const auto right = _mm256_set1_epi32(rect.right);
        const auto bottom = _mm256_set1_epi32(rect.bottom);
        const auto top = _mm256_set1_epi32(rect.top);
        std::uint32_t selected = 0;
        for (unsigned i = 0; i < kBucket; i += 8)
        {
            const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(bucket.x.data() + i));
            const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(bucket.y.data() + i));
            const auto below_upper = _mm256_and_si256(_mm256_cmpgt_epi32(right, x), _mm256_cmpgt_epi32(top, y));
            const auto below_lower = _mm256_or_si256(_mm256_cmpgt_epi32(left, x), _mm256_cmpgt_epi32(bottom, y));
            const auto inside = _mm256_andnot_si256(below_lower, below_upper);
            selected |= static_cast<std::uint32_t>(_mm256_movemask_ps(_mm256_castsi256_ps(inside))) << i;
        }
        return selected & bucket.active;
    }
#endif

    static std::uint32_t Mask(const Leaf &bucket, const Box &rect)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        if (__builtin_cpu_supports("avx2"))
        {
            return VectorMask(bucket, rect);
        }
#endif
        std::uint32_t selected = 0;
        for (auto active = bucket.active; active; active &= active - 1)
        {
            const auto i = std::countr_zero(active);
            selected |= static_cast<std::uint32_t>(rect.left <= bucket.x[i] && bucket.x[i] < rect.right &&
                                                   rect.bottom <= bucket.y[i] && bucket.y[i] < rect.top) << i;
        }
        return selected;
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline __m256i ActiveLanes(std::uint32_t selected)
    {
        const auto bits = _mm256_setr_epi32(1, 2, 4, 8, 16, 32, 64, 128);
        return _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_set1_epi32(static_cast<int>(selected)),bits),bits);
    }

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline __m256i WidenSum(__m256i wide, __m256i values)
    {
        const auto even = _mm256_and_si256(values,_mm256_set1_epi64x(0xffffffff));
        const auto odd = _mm256_srli_epi64(values, 32);
        return _mm256_add_epi64(wide, _mm256_add_epi64(even, odd));
    }

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline std::uint64_t ReduceLanes(__m256i v)
    {
        const auto halves = _mm_add_epi64(_mm256_castsi256_si128(v),_mm256_extracti128_si256(v,1));
        return static_cast<std::uint64_t>(_mm_cvtsi128_si64(halves)) +
               static_cast<std::uint64_t>(_mm_extract_epi64(halves,1));
    }

    [[gnu::target("avx2")]]
    static std::uint32_t VectorSum(const Leaf &bucket, std::uint32_t selected)
    {
        auto sum = _mm256_setzero_si256();
        for (unsigned i = 0; selected != 0; i += 8, selected >>= 8)
        {
            const auto values = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(bucket.weights.data() + i));
            sum = WidenSum(sum,_mm256_and_si256(values,ActiveLanes(selected)));
        }
        return static_cast<std::uint32_t>(ReduceLanes(sum) % Mod);
    }

    template <bool CountDelta>
    [[gnu::target("avx2")]]
    static auto VectorTransform(Leaf &bucket, std::uint32_t selected, std::uint32_t a, std::uint32_t b)
    {
        const auto weight = _mm256_set1_epi32(static_cast<int>(a));
        const auto quotient = _mm256_set1_epi32(static_cast<int>((std::uint64_t{a} << 32)/Mod));
        const auto offset = _mm256_set1_epi32(static_cast<int>(b));
        const auto modulus = _mm256_set1_epi32(static_cast<int>(Mod));
        auto before = _mm256_setzero_si256(), after = _mm256_setzero_si256();
        for (unsigned i = 0; selected != 0; i += 8, selected >>= 8)
        {
            auto *location = reinterpret_cast<__m256i *>(bucket.weights.data() + i);
            const auto values = _mm256_loadu_si256(location);
            const auto even = _mm256_srli_epi64(_mm256_mul_epu32(values,quotient),32);
            const auto odd = _mm256_mul_epu32(_mm256_srli_epi64(values, 32),quotient);
            const auto quots = _mm256_blend_epi32(even,odd,0xaa);
            // Shoup reduction leaves a*x in [0,2*Mod). Adding b keeps
            // the lane under 3*Mod, which fits in 32 bits on this path.
            auto result = _mm256_sub_epi32(_mm256_mullo_epi32(values,weight),_mm256_mullo_epi32(quots,modulus));
            result = _mm256_add_epi32(result,offset);
            result = _mm256_min_epu32(result,_mm256_sub_epi32(result,modulus));
            result = _mm256_min_epu32(result,_mm256_sub_epi32(result,modulus));
            const auto mask = ActiveLanes(selected);
            if constexpr (CountDelta)
            {
                before = WidenSum(before,_mm256_and_si256(values,mask));
                after = WidenSum(after,_mm256_and_si256(result,mask));
            }
            _mm256_storeu_si256(location,_mm256_blendv_epi8(values,result,mask));
        }
        if constexpr (CountDelta)
        {
            return static_cast<std::uint32_t>((kBucket * std::uint64_t{Mod}+ReduceLanes(after)-ReduceLanes(before)) % Mod);
        }
    }
#endif

    static std::uint32_t BucketSum(const Leaf &bucket, std::uint32_t selected)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        if (std::popcount(selected) >= kVectorLanesMinimum && __builtin_cpu_supports("avx2"))
        {
            return VectorSum(bucket, selected);
        }
#endif
        std::uint64_t sum = 0;
        for (; selected != 0; selected &= selected - 1)
        {
            sum += bucket.weights[std::countr_zero(selected)];
        }
        return static_cast<std::uint32_t>(sum % Mod);
    }

    void Materialize(Node &node, Leaf &bucket)
    {
        if (node.multiplier == kOne && node.addition == 0)
        {
            return;
        }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        if constexpr (Mod <= (1u << 30))
        {
            if (std::popcount(bucket.active) >= kVectorLanesMinimum && __builtin_cpu_supports("avx2"))
            {
                VectorTransform<false>(bucket, bucket.active, node.multiplier, node.addition);
                node.multiplier = kOne;
                node.addition = 0;
                return;
            }
        }
#endif
        for (auto active = bucket.active; active != 0; active &= active - 1)
        {
            auto &value = bucket.weights[std::countr_zero(active)];
            value = Transform(node.multiplier, node.addition, value, 1);
        }
        node.multiplier = kOne;
        node.addition = 0;
    }

    void Apply(Node &node, std::uint32_t a, std::uint32_t b) noexcept
    {
        if (node.count == 0)
        {
            return;
        }
        node.sum = Transform(a, b, node.sum, node.count);
        node.multiplier = static_cast<std::uint32_t>(std::uint64_t{a} * node.multiplier % Mod);
        node.addition = Transform(a, b, node.addition, 1);
    }

    void Push(Index index) noexcept
    {
        auto &node = nodes_[index];
        if (node.multiplier == kOne && node.addition == 0)
        {
            return;
        }
        Apply(nodes_[index + 1], node.multiplier, node.addition);
        Apply(nodes_[node.right], node.multiplier, node.addition);
        node.multiplier = kOne;
        node.addition = 0;
    }

    void Pull(Index index) noexcept
    {
        auto &node = nodes_[index];
        const auto &left = nodes_[index + 1];
        const auto &right = nodes_[node.right];
        node.count = left.count + right.count;
        node.sum = Add(left.sum, right.sum);
    }

    void Set(Index index, Handle leaf, std::uint32_t value) noexcept
    {
        auto &node = nodes_[index];
        if (index == leaf.node)
        {
            auto &bucket = buckets_[node.bucket];
            Materialize(node, bucket);
            const auto bit = std::uint32_t{1} << leaf.lane;
            if (bucket.active & bit)
            {
                const auto previous = bucket.weights[leaf.lane];
                node.sum = Add(node.sum, previous == 0 ? 0 : Mod - previous);
            }
            else
            {
                bucket.active |= bit;
                ++node.count;
            }
            bucket.weights[leaf.lane] = value;
            node.sum = Add(node.sum, value);
            return;
        }

        // 先に伝播してから有効点を増やす。その時点までの更新は新しい点に届かない。
        Push(index);
        Set(leaf.node < node.right ? index + 1 : node.right, leaf, value);
        Pull(index);
    }

    void Update(Index index, const Box &rect, std::uint32_t a, std::uint32_t b) noexcept
    {
        auto &node = nodes_[index];
        if (node.count == 0 || Disjoint(node, rect))
        {
            return;
        }
        if (Contained(node, rect))
        {
            Apply(node, a, b);
            return;
        }
        if (node.right == 0)
        {
            auto &bucket = buckets_[node.bucket];
            auto selected = Mask(bucket, rect);
            if (selected == 0)
            {
                return;
            }
            Materialize(node, bucket);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
            if constexpr (Mod <= (1u << 30))
            {
                if (std::popcount(selected) >= kVectorLanesMinimum && __builtin_cpu_supports("avx2"))
                {
                    node.sum = Add(node.sum, VectorTransform<true>(bucket, selected, a, b));
                    return;
                }
            }
#endif
            std::uint64_t previous = 0, changed = 0;
            for (; selected != 0; selected &= selected - 1)
            {
                auto &value = bucket.weights[std::countr_zero(selected)];
                previous += value;
                value = Transform(a, b, value, 1);
                changed += value;
            }
            node.sum = static_cast<std::uint32_t>(
                (node.sum + changed + kBucket * std::uint64_t{Mod} - previous) % Mod);
            return;
        }
        Push(index);
        Update(index + 1, rect, a, b);
        Update(node.right, rect, a, b);
        Pull(index);
    }

    std::uint32_t Sum(Index index, const Box &rect) noexcept
    {
        const auto &node = nodes_[index];
        if (node.count == 0 || Disjoint(node, rect))
        {
            return 0;
        }
        if (Contained(node, rect))
        {
            return node.sum;
        }
        if (node.right == 0)
        {
            const auto &bucket = buckets_[node.bucket];
            const auto selected = Mask(bucket, rect);
            const auto sum = BucketSum(bucket, selected);
            return Transform(node.multiplier,node.addition, sum, std::popcount(selected));
        }
        Push(index);
        const auto left = Sum(index + 1, rect);
        return Add(left, Sum(node.right, rect));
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
#include <vector>

int main()
{
    using Tree = PointRectangleAffineKDTree<>;
    struct Operation
    {
        Tree::Rectangle rectangle{};
        int type = 0, id = 0;
        std::uint32_t a = 0, b = 0;
    };

    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<Tree::Point> points;
    points.reserve(n + q);
    std::vector<std::uint32_t> weights(n);
    for (auto &weight : weights)
    {
        Tree::Point point{};
        verify_in >> point.x >> point.y >> weight;
        points.push_back(point);
    }
    std::vector<Operation> operations(q);
    for (auto &op : operations)
    {
        verify_in >> op.type;
        if (op.type == 0)
        {
            Tree::Point point{};
            verify_in >> point.x >> point.y >> op.a;
            op.id = static_cast<int>(points.size());
            points.push_back(point);
        }
        else if (op.type == 1)
        {
            verify_in >> op.id >> op.a;
        }
        else
        {
            auto &rect = op.rectangle;
            verify_in >> rect.left >> rect.bottom >> rect.right >> rect.top;
            if (op.type == 3)
            {
                verify_in >> op.a >> op.b;
            }
        }
    }

    Tree tree(points);
    for (int id = 0; id < n; ++id)
    {
        tree.set(id, weights[id]);
    }
    for (const auto &op : operations)
    {
        if (op.type <= 1)
        {
            tree.set(op.id, op.a);
        }
        else if (op.type == 2)
        {
            verify_out << tree.range_sum(op.rectangle) << '\n';
        }
        else
        {
            tree.range_affine(op.rectangle, op.a, op.b);
        }
    }
}
