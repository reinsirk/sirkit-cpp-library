#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <cstddef>
#include <stdexcept>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && \
    (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define SIRKIT_HAFNIAN_AVX2 1
#else
#define SIRKIT_HAFNIAN_AVX2 0
#endif

#ifndef SIRKIT_HAFNIAN_DEFINED
#define SIRKIT_HAFNIAN_DEFINED

namespace detail
{
template <class T>
class HafnianComputation
{
public:
    static constexpr std::size_t kMaxOrder = 40;

private:
    using Poly = std::array<T, kMaxOrder / 2 + 1>;
    using Matrix = std::vector<Poly>;

    std::size_t order_;
    std::size_t pairs_;
    std::vector<Matrix> levels_;

    const Poly &edge(const Matrix &matrix, std::size_t i, std::size_t j) const
    {
        return matrix[i * order_ + j];
    }

    static T product_coefficient(const Poly &left, const Poly &right, std::size_t degree)
    {
        T value{};
        for (std::size_t l = 0; l <= degree; ++l)
        {
            value += left[l] * right[degree - l];
        }
        return value;
    }

    T four_vertices(const Matrix &matrix, std::size_t a, const Poly &weight) const
    {
        const auto b = a + 1;
        const auto c = a + 2;
        const auto d = a + 3;
        T result{};
        for (std::size_t i = 0; i <= pairs_ - 2; ++i)
        {
            const auto degree = pairs_ - 2 - i;
            const auto matchings = product_coefficient(edge(matrix, a, b), edge(matrix, c, d), degree) +
                                   product_coefficient(edge(matrix, a, c), edge(matrix, b, d), degree) +
                                   product_coefficient(edge(matrix, a, d), edge(matrix, b, c), degree);
            result += weight[i] * matchings;
        }
        return result;
    }

    T remove_pairs(const Matrix &matrix, std::size_t a, const Poly &weight)
    {
        const auto b = a + 1;
        if (a + 2 == order_)
        {
            return product_coefficient(weight, edge(matrix, a, b), pairs_ - 1);
        }
        if (a + 4 == order_)
        {
            return four_vertices(matrix, a, weight);
        }

        // z付きで頂点対を消去する。負側との差を取ると、その頂点対を使わない項が消える。
        // zの次数N/2では、各頂点対をちょうど1回使った完全マッチングだけが残る。
        const auto without = remove_pairs(matrix, a + 2, weight);
        Poly with_weight = weight;
        for (std::size_t d = 1; d <= pairs_; ++d)
        {
            with_weight[d] += product_coefficient(weight, edge(matrix, a, b), d - 1);
        }
        auto &contracted = levels_[a / 2 + 1];
        for (std::size_t i = a + 2; i < order_; ++i)
        {
            for (std::size_t j = i + 1; j < order_; ++j)
            {
                auto &next = contracted[i * order_ + j];
                const auto &original = edge(matrix, i, j);
                next[0] = original[0];
                for (std::size_t d = 1; d < pairs_; ++d)
                {
                    next[d] = original[d] + product_coefficient(edge(matrix, a, i), edge(matrix, b, j), d - 1) +
                              product_coefficient(edge(matrix, a, j), edge(matrix, b, i), d - 1);
                }
            }
        }
        return remove_pairs(contracted, a + 2, with_weight) - without;
    }

public:
    explicit HafnianComputation(const std::vector<std::vector<T>> &matrix)
        : order_(matrix.size()), pairs_(order_ / 2), levels_(pairs_, Matrix(order_ * order_))
    {
        for (std::size_t i = 0; i < order_; ++i)
        {
            for (std::size_t j = i + 1; j < order_; ++j)
            {
                levels_[0][i * order_ + j][0] = matrix[i][j];
            }
        }
    }

    T evaluate()
    {
        Poly weight{};
        weight[0] = T{1};
        return remove_pairs(levels_[0], 0, weight);
    }
};

using HafnianResidueMatrix = std::array<std::array<std::uint32_t, 40>, 40>;

struct HafnianDotPair
{
    std::uint32_t left, right;
};

inline std::uint32_t HafnianReduceFour(const std::uint64_t *parts) noexcept
{
    constexpr auto radix_mod = ((std::uint64_t{1} << 63) % kSetSeriesMod) * 2 % kSetSeriesMod;
    std::uint64_t sum = parts[0], carry = 0;
    for (int i = 1; i < 4; ++i)
    {
        const auto next = sum + parts[i];
        carry += next < sum;
        sum = next;
    }
    return static_cast<std::uint32_t>((sum % kSetSeriesMod + carry * radix_mod) % kSetSeriesMod);
}

struct HafnianScalarDot
{
    template <int Width>
    HafnianDotPair operator()(const std::uint32_t *row, const std::uint32_t *a,
                              const std::uint32_t *b) const noexcept
    {
        std::uint64_t left[4]{}, right[4]{};
        for (int i = 0; i < Width; i += 4)
        {
            for (int j = 0; j < 4; ++j)
            {
                const auto value = std::uint64_t{row[i + j]};
                left[j] += value * a[i + j];
                right[j] += value * b[i + j];
            }
        }
        return {HafnianReduceFour(left), HafnianReduceFour(right)};
    }
};

#if SIRKIT_HAFNIAN_AVX2
struct HafnianAvxDot
{
    template <int Width>
    [[gnu::target("avx2")]]
    HafnianDotPair operator()(const std::uint32_t *row, const std::uint32_t *a,
                              const std::uint32_t *b) const noexcept
    {
        auto left = _mm256_setzero_si256(), right = _mm256_setzero_si256();
        for (int i = 0; i < Width; i += 8)
        {
            const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(row + i));
            const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(a + i));
            const auto z = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(b + i));
            const auto odd = _mm256_srli_epi64(x, 32);
            left = _mm256_add_epi64(left, _mm256_add_epi64(
                _mm256_mul_epu32(x, y), _mm256_mul_epu32(odd, _mm256_srli_epi64(y, 32))));
            right = _mm256_add_epi64(right, _mm256_add_epi64(
                _mm256_mul_epu32(x, z), _mm256_mul_epu32(odd, _mm256_srli_epi64(z, 32))));
        }
        // Each lane has at most ten products of canonical residues.
        alignas(32) std::uint64_t low[4], high[4];
        _mm256_store_si256(reinterpret_cast<__m256i *>(low), left);
        _mm256_store_si256(reinterpret_cast<__m256i *>(high), right);
        return {HafnianReduceFour(low), HafnianReduceFour(high)};
    }
};
#endif

template <int Width, class Dot>
inline void HafnianCycleRows(const HafnianResidueMatrix &matrix, std::uint32_t *cycles,
                             std::uint32_t *paths, int pivot, int stride, Dot dot)
{
    const int first = 2 * pivot;
    const auto limit = std::uint32_t{1} << pivot;
    const auto &ending = matrix[first + 1];
    const auto row_at = [=](std::uint32_t mask) { return paths + static_cast<std::size_t>(mask) * stride; };

    for (int pair = 0; pair < pivot; ++pair)
    {
        const int next = 2 * pair;
        auto *row = row_at(std::uint32_t{1} << pair);
        row[next] = matrix[first][next + 1];
        row[next + 1] = matrix[first][next];
    }

    // A set bit records both vertices of that fixed pair. The two
    // columns store paths that exit the pair in opposite orientations.
    for (std::uint32_t mask = 1; mask < limit; ++mask)
    {
        const auto *row = row_at(mask);
        std::uint64_t totals[4]{};
        for (auto visited = mask; visited != 0; visited &= visited - 1)
        {
            const auto pair = std::countr_zero(visited);
            const int vertex = 2 * pair;
            const int lane = 2 * (pair & 1);
            totals[lane] += std::uint64_t{row[vertex]} * ending[vertex];
            totals[lane + 1] += std::uint64_t{row[vertex + 1]} * ending[vertex + 1];
        }
        cycles[limit | mask] = HafnianReduceFour(totals);
        for (auto unused = (limit - 1) ^ mask; unused != 0; unused &= unused - 1)
        {
            const auto pair = std::countr_zero(unused);
            const int next = 2 * pair;
            auto *after = row_at(mask | (std::uint32_t{1} << pair));
            const auto ways = dot.template operator()<Width>(row, matrix[next + 1].data(), matrix[next].data());
            after[next] = ways.left;
            after[next + 1] = ways.right;
        }
    }
}

#if SIRKIT_HAFNIAN_AVX2
template <int Width>
[[gnu::target("avx2")]]
inline void HafnianCycleRowsAvx(const HafnianResidueMatrix &matrix, std::uint32_t *cycles,
                                std::uint32_t *paths, int pivot, int stride)
{
    HafnianCycleRows<Width>(matrix, cycles, paths, pivot, stride, HafnianAvxDot{});
}
#endif

template <int Width>
void HafnianCycleRowsForWidth(const HafnianResidueMatrix &matrix, std::uint32_t *cycles,
                              std::uint32_t *paths, int pivot, int stride, [[maybe_unused]] bool avx)
{
#if SIRKIT_HAFNIAN_AVX2
    if (avx)
    {
        HafnianCycleRowsAvx<Width>(matrix, cycles, paths, pivot, stride);
        return;
    }
#endif
    HafnianCycleRows<Width>(matrix, cycles, paths, pivot, stride, HafnianScalarDot{});
}

inline std::vector<std::uint32_t> HafnianCycleWeights(const HafnianResidueMatrix &matrix, int pairs)
{
    const int stride = ((pairs - 1 + 3) / 4) * 8;
    std::vector<std::uint32_t> cycles(std::size_t{1} << pairs);
    std::vector<std::uint32_t> paths((std::size_t{1} << (pairs - 1)) * stride);
    bool avx = false;
#if SIRKIT_HAFNIAN_AVX2
    avx = __builtin_cpu_supports("avx2");
#endif
    cycles[1] = matrix[0][1];
    for (int pivot = 1; pivot < pairs; ++pivot)
    {
        const int first = pivot * 2;
        cycles[std::size_t{1} << pivot] = matrix[first][first + 1];
        // Only columns present in a mask are written. All other entries
        // stay zero, so the same allocation works for the next pivot.
        switch ((pivot + 3) / 4)
        {
        case 1:
            HafnianCycleRowsForWidth<8>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        case 2:
            HafnianCycleRowsForWidth<16>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        case 3:
            HafnianCycleRowsForWidth<24>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        case 4:
            HafnianCycleRowsForWidth<32>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        default:
            HafnianCycleRowsForWidth<40>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        }
    }
    return cycles;
}

inline std::uint32_t HafnianAssembleCycles(const std::vector<std::uint32_t> &cycles)
{
    const auto half = cycles.size() / 2;
    const auto without_last = set_series_exp(std::span(cycles).first(half));
    const auto full = cycles.size() - 1;
    std::uint64_t answer = 0;
    // Pick the component containing the last pair and partition the rest.
    // Sixteen products of canonical residues fit in a uint64_t sum.
    for (std::size_t begin = 0; begin < half; begin += 16)
    {
        std::uint64_t sum = 0;
        const auto end = std::min(half, begin + 16);
        for (auto i = begin; i < end; ++i)
        {
            sum += std::uint64_t{without_last[i]} * cycles[full ^ i];
        }
        answer = (answer + sum) % kSetSeriesMod;
    }
    return static_cast<std::uint32_t>(answer);
}

inline std::uint64_t HafnianComponent(const std::array<std::uint64_t, 40> &neighbors,
                                      std::uint64_t remaining) noexcept
{
    auto visit = remaining & (std::uint64_t{0} - remaining);
    std::uint64_t component = 0;
    while (visit != 0)
    {
        const auto vertex = std::countr_zero(visit);
        visit &= visit - 1;
        component |= std::uint64_t{1} << vertex;
        visit |= neighbors[vertex] & remaining & ~component;
    }
    return component;
}

inline std::uint32_t HafnianResidueComponents(const HafnianResidueMatrix &matrix,
                                              const std::array<std::uint64_t, 40> &neighbors, int order)
{
    auto remaining = (std::uint64_t{1} << order) - 1;
    auto component = HafnianComponent(neighbors, remaining);
    if (component == remaining)
    {
        return HafnianAssembleCycles(HafnianCycleWeights(matrix, order / 2));
    }

    std::uint32_t result = 1;
    do
    {
        const auto count = std::popcount(component);
        if (count % 2 != 0)
        {
            return 0;
        }
        std::array<int, 40> vertices{};
        int next = 0;
        for (auto mask = component; mask != 0; mask &= mask - 1)
        {
            vertices[next++] = std::countr_zero(mask);
        }
        HafnianResidueMatrix weights{};
        for (int i = 0; i < count; ++i)
        {
            for (int j = i + 1; j < count; ++j)
            {
                weights[i][j] = weights[j][i] = matrix[vertices[i]][vertices[j]];
            }
        }
        const auto value = HafnianAssembleCycles(HafnianCycleWeights(weights, count / 2));
        result = static_cast<std::uint32_t>(std::uint64_t{result} * value % kSetSeriesMod);
        remaining ^= component;
        component = HafnianComponent(neighbors, remaining);
    } while (remaining != 0);
    return result;
}

template <class T>
void CheckHafnianOrder(const std::vector<std::vector<T>> &matrix)
{
    const auto order = matrix.size();
    if (order > HafnianComputation<T>::kMaxOrder)
    {
        throw std::length_error("hafnian: order exceeds 40");
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &row : matrix)
    {
        if (row.size() != order)
        {
            throw std::invalid_argument("hafnian: expected a square matrix");
        }
    }
#endif
}
} // namespace detail

template <class T>
[[nodiscard]] T hafnian(const std::vector<std::vector<T>> &matrix)
{
    detail::CheckHafnianOrder(matrix);
    const auto order = matrix.size();
    if (order == 0)
    {
        return T{1};
    }
    if (order % 2 != 0)
    {
        return T{};
    }
    return detail::HafnianComputation<T>(matrix).evaluate();
}

[[nodiscard]] inline std::uint32_t hafnian_mod_998244353(const std::vector<std::vector<std::uint32_t>> &matrix)
{
    detail::CheckHafnianOrder(matrix);
    const auto order = matrix.size();
    if (order == 0)
    {
        return 1;
    }
    if (order % 2 != 0)
    {
        return 0;
    }
    detail::HafnianResidueMatrix weights{};
    std::array<std::uint64_t, 40> neighbors{};
    for (std::size_t i = 0; i < order; ++i)
    {
        for (std::size_t j = i + 1; j < order; ++j)
        {
            const auto value = matrix[i][j] % detail::kSetSeriesMod;
            weights[i][j] = weights[j][i] = value;
            const auto adjacent = static_cast<std::uint64_t>(value != 0);
            neighbors[i] |= adjacent << j;
            neighbors[j] |= adjacent << i;
        }
    }
    return detail::HafnianResidueComponents(weights, neighbors, static_cast<int>(order));
}
#endif

#undef SIRKIT_HAFNIAN_AVX2
