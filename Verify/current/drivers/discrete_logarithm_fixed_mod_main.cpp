// SPDX-License-Identifier: CC0-1.0
// 参考（固定法での一括入出力）: https://judge.yosupo.jp/submission/421424
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define DISCRETE_LOG_VERIFY_IO_SIMD
#endif

#if defined(__linux__)
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
class DiscreteLogInput
{
    static constexpr std::size_t capacity = 1u << 17;
    std::array<char, capacity> bytes_;
    const char *next_ = bytes_.data();
    const char *end_ = next_;

#if defined(__linux__)
    const char *mapped_ = nullptr;
    std::size_t mapped_size_ = 0;
#endif
#ifdef DISCRETE_LOG_VERIFY_IO_SIMD
    bool use_avx2_ = __builtin_cpu_supports("avx2");

    static std::uint64_t right_aligned(const char *start, unsigned width)
    {
        std::uint64_t word;
        std::memcpy(&word, start + (width == 9), sizeof(word));
        if (width < 8)
        {
            word <<= (8 - width) * 8;
        }
        return word;
    }

    // 1行に1個の正整数が並ぶ区間を4件ずつ読む。区切りが異なる場合は1件ずつ読む。
    [[gnu::target("avx2")]] bool read_four(std::uint32_t *output)
    {
        const auto newline = _mm256_set1_epi8('\n');
        const auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(next_));
        const auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(next_ + 32));
        const auto a_end = _mm256_cmpeq_epi8(a, newline);
        const auto b_end = _mm256_cmpeq_epi8(b, newline);
        auto ends = static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(a_end)))
            | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(b_end))) << 32);
        const auto second = ends & (ends - 1);
        const auto third = second & (second - 1);
        const auto fourth = third & (third - 1);
        if (fourth == 0)
        {
            return false;
        }
        const auto e0 = static_cast<unsigned>(std::countr_zero(ends));
        const auto e1 = static_cast<unsigned>(std::countr_zero(second));
        const auto e2 = static_cast<unsigned>(std::countr_zero(third));
        const auto e3 = static_cast<unsigned>(std::countr_zero(fourth));
        const auto n0 = e0;
        const auto n1 = e1 - e0 - 1;
        const auto n2 = e2 - e1 - 1;
        const auto n3 = e3 - e2 - 1;
        if (n0 - 1 >= 9 || n1 - 1 >= 9 || n2 - 1 >= 9 || n3 - 1 >= 9)
        {
            return false;
        }

        const auto low = _mm256_set1_epi8('0' - 1);
        const auto high = _mm256_set1_epi8('9' + 1);
        const auto a_ok = _mm256_or_si256(a_end, _mm256_and_si256(_mm256_cmpgt_epi8(a, low), _mm256_cmpgt_epi8(high, a)));
        const auto b_ok = _mm256_or_si256(b_end, _mm256_and_si256(_mm256_cmpgt_epi8(b, low), _mm256_cmpgt_epi8(high, b)));
        const auto valid = static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(a_ok)))
            | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm256_movemask_epi8(b_ok))) << 32);
        const auto used = (std::uint64_t{2} << e3) - 1;
        if ((valid & used) != used)
        {
            return false;
        }

        const auto *s1 = next_ + e0 + 1;
        const auto *s2 = next_ + e1 + 1;
        const auto *s3 = next_ + e2 + 1;
        const auto digits = _mm256_setr_epi64x(right_aligned(next_, n0), right_aligned(s1, n1),
                                              right_aligned(s2, n2), right_aligned(s3, n3));
        const auto pairs = _mm256_maddubs_epi16(_mm256_and_si256(digits, _mm256_set1_epi8(15)), _mm256_set1_epi16(0x010a));
        const auto quads = _mm256_madd_epi16(pairs, _mm256_set1_epi32(0x00010064));
        const auto octets = _mm256_madd_epi16(_mm256_packus_epi32(quads, quads), _mm256_set1_epi32(0x00012710));
        const auto decoded = _mm256_castsi256_si128(_mm256_permute4x64_epi64(octets, 0xd8));
        const auto leading = _mm_setr_epi32(n0 == 9 ? next_[0] - '0' : 0, n1 == 9 ? *s1 - '0' : 0,
                                             n2 == 9 ? *s2 - '0' : 0, n3 == 9 ? *s3 - '0' : 0);
        const auto values = _mm_add_epi32(decoded, _mm_mullo_epi32(leading, _mm_set1_epi32(100000000)));
        _mm_storeu_si128(reinterpret_cast<__m128i *>(output), values);
        next_ += e3 + 1;
        return true;
    }
#endif

    void refill()
    {
#if defined(__linux__)
        if (mapped_)
        {
            return;
        }
#endif
        const auto left = static_cast<std::size_t>(end_ - next_);
        std::memmove(bytes_.data(), next_, left);
        next_ = bytes_.data();
        end_ = next_ + left + std::fread(bytes_.data() + left, 1, capacity - left, stdin);
    }

public:
    DiscreteLogInput(const DiscreteLogInput &) = delete;
    DiscreteLogInput &operator=(const DiscreteLogInput &) = delete;

    DiscreteLogInput()
    {
#if defined(__linux__)
        struct stat input{};
        if (fstat(STDIN_FILENO, &input) == 0 && S_ISREG(input.st_mode)
            && input.st_size > 0 && input.st_size <= 10000100 && lseek(STDIN_FILENO, 0, SEEK_CUR) == 0)
        {
            const auto size = static_cast<std::size_t>(input.st_size);
            void *const address = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, STDIN_FILENO, 0);
            if (address != MAP_FAILED)
            {
                mapped_ = static_cast<const char *>(address);
                mapped_size_ = size;
                next_ = mapped_;
                end_ = next_ + size;
            }
        }
#endif
    }

    ~DiscreteLogInput()
    {
#if defined(__linux__)
        if (mapped_)
        {
            munmap(const_cast<char *>(mapped_), mapped_size_);
        }
#endif
    }

    bool read_batch(std::span<std::uint32_t> output)
    {
        std::size_t i = 0;
        while (i < output.size())
        {
#ifdef DISCRETE_LOG_VERIFY_IO_SIMD
            if (use_avx2_ && output.size() - i >= 4)
            {
                if (end_ - next_ < 64)
                {
                    refill();
                }
                if (end_ - next_ >= 64 && read_four(output.data() + i))
                {
                    i += 4;
                    continue;
                }
            }
#endif
            if (!read(output[i++]))
            {
                return false;
            }
        }
        return true;
    }

    bool read(std::uint32_t &value)
    {
        do
        {
            if (end_ - next_ < 12)
            {
                refill();
                if (next_ == end_)
                {
                    return false;
                }
            }
            while (next_ != end_ && static_cast<unsigned char>(*next_) <= ' ')
            {
                ++next_;
            }
        } while (next_ == end_);

        if (end_ - next_ < 12)
        {
            refill();
        }
        if constexpr (std::endian::native == std::endian::little)
        {
            if (end_ - next_ >= 10)
            {
                const auto ninth = static_cast<unsigned>(next_[8] - '0');
                const bool nine_digits = ninth < 10 && next_[9] == '\n';
                if (nine_digits || next_[8] == '\n')
                {
                    std::uint64_t bytes;
                    std::memcpy(&bytes, next_, sizeof(bytes));
                    auto digits = bytes & 0x0f0f0f0f0f0f0f0full;
                    if ((bytes & 0xf0f0f0f0f0f0f0f0ull) == 0x3030303030303030ull
                        && ((digits + 0x7676767676767676ull) & 0x8080808080808080ull) == 0)
                    {
                        digits = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffull;
                        digits = (digits * 100 + (digits >> 16)) & 0x0000ffff0000ffffull;
                        value = static_cast<std::uint32_t>(digits * 10000 + (digits >> 32));
                        if (nine_digits)
                        {
                            value = value * 10 + ninth;
                        }
                        next_ += nine_digits ? 10 : 9;
                        return true;
                    }
                }
            }
        }
        const auto parsed = std::from_chars(next_, end_, value);
        next_ = parsed.ptr;
        return parsed.ec == std::errc{};
    }
};

class DiscreteLogOutput
{
    static constexpr std::size_t capacity = 1u << 17;
    std::array<char, capacity + 4> bytes_;
    char *next_ = bytes_.data();

    struct Digits
    {
        std::array<std::uint32_t, 1000> groups{};
        std::array<std::uint32_t, 1000> heads{};

        constexpr Digits()
        {
            for (unsigned i = 0; i < 1000; ++i)
            {
                groups[i] = ('0' + i / 100) | (('0' + i / 10 % 10) << 8) | (('0' + i % 10) << 16);
                const auto skip = i >= 100 ? 0 : i >= 10 ? 1 : 2;
                heads[i] = (groups[i] >> (8 * skip)) | ((3u - skip) << 24);
            }
        }
    };

    static const Digits &digits()
    {
        static constexpr Digits table;
        return table;
    }

public:
    ~DiscreteLogOutput() { flush(); }

    void flush()
    {
        std::fwrite(bytes_.data(), 1, static_cast<std::size_t>(next_ - bytes_.data()), stdout);
        next_ = bytes_.data();
    }

    void write_batch(std::span<const std::uint32_t> values)
    {
        if (static_cast<std::size_t>(bytes_.data() + capacity - next_) < 11 * values.size())
        {
            flush();
        }
        auto *out = next_;
        const auto &table = digits();
        for (const auto value : values)
        {
            if constexpr (std::endian::native == std::endian::little)
            {
                if (1000000 <= value && value < 1000000000)
                {
                    const auto q = value / 1000;
                    const auto most = value / 1000000;
                    const auto leading = table.heads[most];
                    const auto length = leading >> 24;
                    const auto tail = std::uint64_t{table.groups[q - 1000 * most]}
                        | (std::uint64_t{table.groups[value - 1000 * q]} << 24)
                        | (std::uint64_t{'\n'} << 48);
                    // 先頭の桁に続けて残り6桁と改行を置く。余分な1バイトは次の出力で上書きする。
                    std::memcpy(out, &leading, sizeof(leading));
                    std::memcpy(out + length, &tail, sizeof(tail));
                    out += length + 7;
                    continue;
                }
            }
            out = std::to_chars(out, out + 10, value).ptr;
            *out++ = '\n';
        }
        next_ = out;
    }
};
}

int main()
{
    DiscreteLogInput input;
    std::uint32_t prime, generator, count;
    if (!input.read(prime) || !input.read(generator) || !input.read(count))
    {
        return 1;
    }
    const sirkit::PrimeDiscreteLogarithm table(prime, generator, count);
    DiscreteLogOutput output;
    std::array<std::uint32_t, 1024> values;
    while (count != 0)
    {
        const auto size = std::min(count, 1024u);
        if (!input.read_batch(std::span{values}.first(size)))
        {
            return 1;
        }
        const auto block = std::span{values}.first(size);
        table.log_batch(block);
        output.write_batch(block);
        count -= size;
    }
}

#ifdef DISCRETE_LOG_VERIFY_IO_SIMD
#undef DISCRETE_LOG_VERIFY_IO_SIMD
#endif
