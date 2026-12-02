// SPDX-License-Identifier: CC0-1.0
#include <charconv>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
struct DecimalBlocks
{
    // Three extra bytes allow a four-byte read starting at any digit in the last block.
    char digits[40000 + 3]{};

    constexpr DecimalBlocks()
    {
        for (unsigned i = 0; i < 10000; ++i)
        {
            digits[4 * i] = static_cast<char>('0' + i / 1000);
            digits[4 * i + 1] = static_cast<char>('0' + i / 100 % 10);
            digits[4 * i + 2] = static_cast<char>('0' + i / 10 % 10);
            digits[4 * i + 3] = static_cast<char>('0' + i % 10);
        }
    }
};

constexpr DecimalBlocks kDecimal{};

class QuotientOutput
{
    static constexpr std::size_t kChunk = 1 << 17;
    char buffer_[kChunk + 21];
    char *position_ = buffer_;
    bool good_ = true;

    void flush()
    {
        const auto size = static_cast<std::size_t>(position_ - buffer_);
        if (std::fwrite(buffer_, 1, size, stdout) != size) good_ = false;
        position_ = buffer_;
    }

    void write_leading(unsigned value)
    {
        const unsigned skip = (value < 10) + (value < 100) + (value < 1000);
        std::memcpy(position_, kDecimal.digits + 4 * value + skip, 4);
        position_ += 4 - skip;
    }

public:
    void write(std::uint64_t value, char separator)
    {
        if (position_ >= buffer_ + kChunk) flush();
        if (value < 10000)
        {
            write_leading(static_cast<unsigned>(value));
        }
        else if (value < 100000000)
        {
            const auto small = static_cast<unsigned>(value);
            write_leading(small / 10000);
            std::memcpy(position_, kDecimal.digits + 4 * (small % 10000), 4);
            position_ += 4;
        }
        else
        {
            position_ = std::to_chars(position_, position_ + 20, value).ptr;
        }
        *position_++ = separator;
    }

    bool finish()
    {
        position_[-1] = '\n';
        flush();
        return good_ && std::fflush(stdout) == 0;
    }
};
} // namespace

int main()
{
    std::uint64_t n{};
    if (std::scanf("%" SCNu64, &n) != 1) return 1;
    const sirkit::FloorQuotients quotients(n);
    static QuotientOutput output;
    output.write(quotients.size(), '\n');
    quotients.for_each([](std::uint64_t quotient) { output.write(quotient, ' '); });
    return output.finish() ? 0 : 1;
}
