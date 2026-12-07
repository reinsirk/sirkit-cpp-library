#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#ifndef SIRKIT_WILDCARD_PATTERN_MATCHING_DEFINED
#define SIRKIT_WILDCARD_PATTERN_MATCHING_DEFINED

namespace reinsirk::detail
{
using WildcardHistogram = std::array<std::size_t, 26>;
using WildcardPositions = std::array<std::vector<int>, 26>;

inline WildcardHistogram WildcardCounts(std::string_view text)
{
    WildcardHistogram counts{};
    for (const char c : text)
    {
        if (c == '*')
        {
            continue;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < 'a' || c > 'z')
        {
            throw std::invalid_argument("wildcard_pattern_matching: expected lowercase letters or '*'");
        }
#endif
        ++counts[c - 'a'];
    }
    return counts;
}

inline WildcardPositions WildcardPositionLists(std::string_view text, const WildcardHistogram &counts)
{
    WildcardPositions positions;
    for (std::size_t i = 0; i < positions.size(); ++i)
    {
        positions[i].reserve(counts[i]);
    }
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] != '*')
        {
            positions[text[i] - 'a'].push_back(static_cast<int>(i));
        }
    }
    return positions;
}

template <bool TextOutside>
void WildcardErasePairs(const std::vector<int> &outer, const std::vector<int> &inner,
                        std::vector<unsigned char> &possible)
{
    auto start = inner.begin(), end = inner.begin();
    const auto span = static_cast<int>(possible.size()) - 1;
    for (const int i : outer)
    {
        const int low = TextOutside ? i - span : i;
        const int high = TextOutside ? i : i + span;
        while (start != inner.end() && *start < low)
        {
            ++start;
        }
        end = std::max(start, end);
        while (end != inner.end() && *end <= high)
        {
            ++end;
        }
        for (auto it = start; it != end; ++it)
        {
            const int offset = TextOutside ? i - *it : *it - i;
            possible[offset] = 0;
        }
    }
}

inline std::optional<std::vector<bool>> WildcardSparse(std::string_view text, std::string_view pattern,
                                                       const WildcardHistogram &text_counts,
                                                       const WildcardHistogram &pattern_counts)
{
    const auto alignments = text.size() - pattern.size() + 1;
    const auto nonwild = std::accumulate(text_counts.begin(), text_counts.end(), std::uint64_t{});
    std::uint64_t pairs = 0;
    for (std::size_t i = 0; i < text_counts.size(); ++i)
    {
        pairs += pattern_counts[i] * (nonwild - text_counts[i]);
    }
    if (pairs > 12 * (text.size() + pattern.size()))
    {
        return std::nullopt;
    }
    if (pairs == 0)
    {
        return std::vector<bool>(alignments, true);
    }

    const auto left = WildcardPositionLists(text, text_counts);
    const auto right = WildcardPositionLists(pattern, pattern_counts);
    std::vector<unsigned char> possible(alignments, 1);
    for (std::size_t a = 0; a < left.size(); ++a)
    {
        if (left[a].empty())
        {
            continue;
        }
        for (std::size_t b = 0; b < right.size(); ++b)
        {
            if (a == b || right[b].empty())
            {
                continue;
            }
            if (left[a].size() < right[b].size())
            {
                WildcardErasePairs<true>(left[a], right[b], possible);
            }
            else
            {
                WildcardErasePairs<false>(right[b], left[a], possible);
            }
        }
    }
    return std::vector<bool>(possible.begin(), possible.end());
}

inline bool WildcardCompatible(char a, char b) noexcept
{
    return a == b || a == '*' || b == '*';
}

inline std::vector<bool> WildcardConstantPattern(std::string_view text, std::size_t length, char letter)
{
    std::vector<bool> result(text.size() - length + 1);
    auto bad = static_cast<std::size_t>(std::ranges::count_if(text.substr(0, length), [letter](char c)
    {
        return !WildcardCompatible(c, letter);
    }));
    result[0] = bad == 0;
    for (std::size_t i = 1; i < result.size(); ++i)
    {
        bad -= !WildcardCompatible(text[i - 1], letter);
        bad += !WildcardCompatible(text[i + length - 1], letter);
        result[i] = bad == 0;
    }
    return result;
}

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
[[gnu::always_inline, gnu::target("avx2")]]
inline bool WildcardEqual32(const char *text, const char *pattern) noexcept
{
    const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(text));
    const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(pattern));
    const auto wildcard = _mm256_set1_epi8('*');
    const auto equal = _mm256_or_si256(_mm256_cmpeq_epi8(x, y),
                       _mm256_or_si256(_mm256_cmpeq_epi8(x, wildcard), _mm256_cmpeq_epi8(y, wildcard)));
    return static_cast<unsigned>(_mm256_movemask_epi8(equal)) == ~0u;
}

[[gnu::target("avx2")]]
inline std::optional<std::vector<bool>> WildcardProbeAvx2(std::string_view text, std::string_view pattern)
{
    const auto last = pattern.size() - 32;
    std::vector<bool> result(text.size() - pattern.size() + 1);
    auto budget = text.size() + pattern.size();
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        if (!WildcardEqual32(text.data() + i, pattern.data()))
        {
            continue;
        }
        if (last != 0 && !WildcardEqual32(text.data() + i + last, pattern.data() + last))
        {
            continue;
        }
        const auto middle = last / 2;
        if (middle >= 32 && !WildcardEqual32(text.data() + i + middle, pattern.data() + middle))
        {
            continue;
        }
        // Distant comparisons can reject a placement before scanning long
        // runs of wildcards. Only the unchecked middle remains.
        std::size_t j = 32;
        for (; j < last; j += 32)
        {
            if (!WildcardEqual32(text.data() + i + j, pattern.data() + j))
            {
                break;
            }
            if (budget-- == 0)
            {
                return std::nullopt;
            }
        }
        result[i] = j >= last;
    }
    return result;
}

[[gnu::target("avx2")]]
inline std::optional<std::vector<bool>> WildcardProbeBatches(std::string_view text, std::string_view pattern)
{
    constexpr std::size_t width = 32;
    constexpr std::size_t samples = 32;
    const auto alignments = text.size() - pattern.size() + 1;
    if (alignments < width || pattern.size() < 8 * samples)
    {
        return std::nullopt;
    }
    std::array<std::pair<std::size_t, char>, samples> anchors;
    std::size_t used = 0;
    for (std::size_t i = 0; i < samples; ++i)
    {
        const auto from = pattern.size() * i / samples;
        const auto end = pattern.size() * (i + 1) / samples;
        const auto section = pattern.substr(from, end - from);
        const auto offset = section.find_first_not_of('*');
        if (offset != std::string_view::npos)
        {
            anchors[used++] = {from + offset, section[offset]};
        }
    }

    std::vector<bool> result(alignments);
    const auto star = _mm256_set1_epi8('*');
    const auto final = pattern.size() - width;
    auto budget = text.size() + pattern.size();
    for (std::size_t start = 0; start < alignments; start += width)
    {
        const auto base = std::min(start, alignments - width);
        // Each bit represents a different alignment. The last batch may use
        // the same input bytes as its predecessor, so remove processed bits.
        unsigned possible = ~0u << (start - base);
        for (std::size_t j = 0; j < used && possible != 0; ++j)
        {
            const auto [offset, letter] = anchors[j];
            const auto word = _mm256_loadu_si256(
                reinterpret_cast<const __m256i *>(text.data() + base + offset));
            const auto matches = _mm256_or_si256(_mm256_cmpeq_epi8(word, _mm256_set1_epi8(letter)),
                                                 _mm256_cmpeq_epi8(word, star));
            possible &= static_cast<unsigned>(_mm256_movemask_epi8(matches));
        }
        while (possible != 0)
        {
            const auto alignment = base + std::countr_zero(possible);
            possible &= possible - 1;
            std::size_t j = 0;
            while (j < final && WildcardEqual32(text.data() + alignment + j, pattern.data() + j))
            {
                if (budget-- == 0)
                {
                    return std::nullopt;
                }
                j += width;
            }
            result[alignment] = j >= final &&
                WildcardEqual32(text.data() + alignment + final, pattern.data() + final);
        }
    }
    return result;
}
#endif

inline std::optional<std::vector<bool>> WildcardProbe(std::string_view text, std::string_view pattern)
{
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    if (pattern.size() >= 32 && ntt_avx2_available())
    {
        return WildcardProbeAvx2(text, pattern);
    }
#endif
    std::vector<bool> result(text.size() - pattern.size() + 1, true);
    auto budget = pattern.size() <= 32 ? pattern.size() * result.size() : 4 * (text.size() + pattern.size());
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        for (std::size_t j = 0; j < pattern.size(); ++j)
        {
            if (!WildcardCompatible(text[i + j], pattern[j]))
            {
                result[i] = false;
                break;
            }
            if (budget-- == 0)
            {
                return std::nullopt;
            }
        }
    }
    return result;
}

inline std::optional<std::vector<bool>> WildcardPeriodicText(std::string_view text, std::string_view pattern)
{
    // Probe has already exhausted its comparison budget. Short exact periods
    // let multiple alignments share a single comparison against the pattern.
    for (std::size_t period = 1; period <= 16 && period < text.size(); ++period)
    {
        if (text.substr(period) != text.substr(0, text.size() - period))
        {
            continue;
        }
        std::array<bool, 16> phases{};
        const auto alignments = text.size() - pattern.size() + 1;
        for (std::size_t i = 0; i < std::min(period, alignments); ++i)
        {
            phases[i] = std::ranges::equal(text.substr(i, pattern.size()), pattern, WildcardCompatible);
        }
        std::vector<bool> result(alignments);
        for (std::size_t i = 0, phase = 0; i < result.size(); ++i)
        {
            result[i] = phases[phase];
            if (++phase == period)
            {
                phase = 0;
            }
        }
        return result;
    }
    return std::nullopt;
}

inline std::vector<bool> WildcardCyclic(std::string_view text, std::string_view pattern)
{
    constexpr auto mod = NTT<>::modulus();
    constexpr auto code = [](char c) -> std::uint32_t
    {
        return c == '*' ? 0 : c - 'a' + 1;
    };
    constexpr auto square = [](std::uint32_t x) { return x * x; };
    constexpr auto present = [](std::uint32_t x) { return std::uint32_t{x != 0}; };
    constexpr auto identity = [](std::uint32_t x) { return x; };

    const auto length = std::bit_ceil(text.size());
    std::vector<std::uint32_t> total(length), left(length), right(length);
    NTT<> transform;
    const auto add_product = [&](const auto &first, const auto &second, bool subtract)
    {
        std::ranges::transform(text, left.begin(), [&](char c) { return first(code(c)); });
        std::transform(pattern.rbegin(), pattern.rend(), right.begin(), [&](char c) { return second(code(c)); });
        std::fill(left.begin() + text.size(), left.end(), 0);
        std::fill(right.begin() + pattern.size(), right.end(), 0);
        transform.transform(left);
        transform.transform(right);
        for (std::size_t i = 0; i < length; ++i)
        {
            const auto product = std::uint64_t{left[i]} * right[i];
            const auto amount = subtract ? 2 * (std::uint64_t{mod} * mod - product) : product;
            total[i] = static_cast<std::uint32_t>((total[i] + amount) % mod);
        }
    };
    add_product(square, present, false);
    add_product(present, square, false);
    add_product(identity, identity, true);
    transform.transform(total, true);

    // The linear product only wraps into degrees below pattern.size() - 1.
    std::vector<bool> result(text.size() - pattern.size() + 1);
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        result[i] = total[i + pattern.size() - 1] == 0;
    }
    return result;
}
} // namespace reinsirk::detail

inline std::vector<bool> wildcard_pattern_matching(std::string_view text, std::string_view pattern)
{
    constexpr std::size_t kMaxLength = std::size_t{1} << 19;
    static_assert(25 * 25 * kMaxLength < NTT<>::modulus());
    if (std::max(text.size(), pattern.size()) > kMaxLength)
    {
        throw std::length_error("wildcard_pattern_matching: string too long");
    }
    const auto text_counts = reinsirk::detail::WildcardCounts(text);
    const auto pattern_counts = reinsirk::detail::WildcardCounts(pattern);
    if (text.size() < pattern.size())
    {
        return {};
    }
    if (!pattern.empty() && pattern.front() != '*' && pattern_counts[pattern.front() - 'a'] == pattern.size())
    {
        return reinsirk::detail::WildcardConstantPattern(text, pattern.size(), pattern.front());
    }
    if (auto result = reinsirk::detail::WildcardSparse(text, pattern, text_counts, pattern_counts))
    {
        return std::move(*result);
    }
    if (auto result = reinsirk::detail::WildcardProbe(text, pattern))
    {
        return std::move(*result);
    }
    if (auto result = reinsirk::detail::WildcardPeriodicText(text, pattern))
    {
        return std::move(*result);
    }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    if (reinsirk::detail::ntt_avx2_available())
    {
        if (auto result = reinsirk::detail::WildcardProbeBatches(text, pattern))
        {
            return std::move(*result);
        }
    }
#endif
    return reinsirk::detail::WildcardCyclic(text, pattern);
}

#endif
