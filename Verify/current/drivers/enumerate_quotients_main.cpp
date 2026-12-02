// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cinttypes>
#include <cstdint>
#include <cstdio>

namespace {
struct DecimalBlocks
{
    char four[10000][4]{};
    constexpr DecimalBlocks()
    {
        for (unsigned i = 0; i < 10000; ++i)
        {
            four[i][0] = '0' + i / 1000;
            four[i][1] = '0' + i / 100 % 10;
            four[i][2] = '0' + i / 10 % 10;
            four[i][3] = '0' + i % 10;
        }
    }
};
constexpr DecimalBlocks kDecimal{};

struct DecimalSuffixes
{
    char text[1000][4]{};
    constexpr DecimalSuffixes()
    {
        for (unsigned i = 0; i < 1000; ++i)
        {
            text[i][0] = kDecimal.four[i][1];
            text[i][1] = kDecimal.four[i][2];
            text[i][2] = kDecimal.four[i][3];
            text[i][3] = ' ';
        }
    }
};
constexpr DecimalSuffixes kSuffix{};

class Output
{
    static constexpr unsigned kCapacity = 1 << 18;
    char buffer_[kCapacity];
    unsigned used_ = 0;
    bool good_ = true;
    void flush()
    {
        if (std::fwrite(buffer_, 1, used_, stdout) != used_) good_ = false;
        used_ = 0;
    }
public:
    // The largest reservation is 8192 nine-byte fields.
    char *reserve(unsigned bytes)
    {
        if (kCapacity - used_ < bytes) flush();
        char *start = buffer_ + used_;
        used_ += bytes;
        return start;
    }

    void value(std::uint64_t x, char separator = ' ')
    {
        if (kCapacity - used_ < 21) flush();
        char *start = buffer_ + used_;
        char *end = std::to_chars(start, start + 20, x).ptr;
        *end = separator;
        used_ += static_cast<unsigned>(end - start) + 1;
    }

    bool finish()
    {
        // The count is always written, even if the sequence is empty.
        buffer_[used_ - 1] = '\n';
        flush();
        return good_ && std::fflush(stdout) == 0;
    }
};

// The final three digits run from 000 to 999 in every full block.
// A tile leaves the leading digits zero for a bitwise OR with the common prefix.
template <int Digits>
constexpr auto make_suffix_tile()
{
    constexpr unsigned width = Digits + 1;
    std::array<char, 1000 * width> tile{};
    for (unsigned i = 0; i < 1000; ++i)
        std::copy_n(kSuffix.text[i], 4, tile.begin() + i * width + Digits - 3);
    return std::bit_cast<std::array<std::uint64_t, 125 * width>>(tile);
}
template <int Digits> constexpr auto kSuffixTile = make_suffix_tile<Digits>();

template <int Digits>
void write_thousand(char *dst, unsigned prefix)
{
    constexpr unsigned width = Digits + 1;
    std::array<char, 8 * width> leading{};
    for (unsigned i = 0; i < 8; ++i)
        std::copy_n(kDecimal.four[prefix] + (7 - Digits), Digits - 3, leading.begin() + i * width);
    const auto mask = std::bit_cast<std::array<std::uint64_t, width>>(leading);
    for (unsigned i = 0; i < 125; ++i)
    {
        for (unsigned j = 0; j < width; ++j)
        {
            const auto bytes = std::bit_cast<std::array<char, 8>>(kSuffixTile<Digits>[i * width + j] | mask[j]);
            std::copy(bytes.begin(), bytes.end(), dst + (i * width + j) * 8);
        }
    }
}

template <int Digits>
void write_fixed(char *dst, std::uint32_t x)
{
    if constexpr (Digits == 8)
    {
        std::copy_n(kDecimal.four[x / 10000], 4, dst);
        std::copy_n(kDecimal.four[x % 10000], 4, dst + 4);
        dst[8] = ' ';
    }
    else
    {
        std::copy_n(kDecimal.four[x / 1000] + (7 - Digits), Digits - 3, dst);
        std::copy_n(kSuffix.text[x % 1000], 4, dst + Digits - 3);
    }
}

std::uint64_t count_below(const sirkit::FloorQuotients &q, std::uint64_t n, std::uint64_t limit)
{
    // From the first nonconsecutive quotient onward, n/d >= limit iff d <= n/limit.
    return limit <= q.consecutive_count() ? limit - 1 : q.size() - n / limit;
}

template <int Digits>
void write_width(Output &out, const sirkit::FloorQuotients &q, std::uint64_t first, std::uint64_t last)
{
    // Each digit band starts at a power of ten, hence at a multiple of 1000.
    // With n <= 10^12 the consecutive prefix ends by 10^6.
    if constexpr (Digits <= 6)
    {
        const auto prefix_end = std::min(last, q.consecutive_count());
        while (first + 1000 <= prefix_end)
        {
            char *dst = out.reserve(1000 * (Digits + 1));
            write_thousand<Digits>(dst, static_cast<unsigned>((first + 1) / 1000));
            first += 1000;
        }
    }
    // Each callback writes precisely Digits+1 bytes, so reserve once per group.
    while (first < last)
    {
        const auto count = static_cast<unsigned>(std::min<std::uint64_t>(last - first, 8192));
        char *dst = out.reserve(count * (Digits + 1));
        q.for_each(first, first + count, [&](std::uint64_t x)
        {
            write_fixed<Digits>(dst, static_cast<std::uint32_t>(x));
            dst += Digits + 1;
        });
        first += count;
    }
}
} // namespace

int main()
{
    std::uint64_t n{};
    if (std::scanf("%" SCNu64, &n) != 1) return 1;
    const sirkit::FloorQuotients q(n);
    static Output out;
    out.value(q.size(), '\n');
    const auto d5 = count_below(q, n, 10000);
    const auto d6 = count_below(q, n, 100000);
    const auto d7 = count_below(q, n, 1000000);
    const auto d8 = count_below(q, n, 10000000);
    const auto d9 = count_below(q, n, 100000000);
    q.for_each(0, d5, [](auto x) { out.value(x); });
    write_width<5>(out, q, d5, d6);
    write_width<6>(out, q, d6, d7);
    write_width<7>(out, q, d7, d8);
    write_width<8>(out, q, d8, d9);
    q.for_each(d9, q.size(), [](auto x) { out.value(x); });
    return out.finish() ? 0 : 1;
}
