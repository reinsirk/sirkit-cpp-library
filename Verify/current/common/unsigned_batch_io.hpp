// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_BATCH_IO_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BATCH_IO_DEFINED
#include "Verify/current/common/unsigned_block_input.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <type_traits>

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
#include <immintrin.h>
#endif

namespace verify_unsigned_batch
{
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
inline std::uint32_t separators(const unsigned char *data)
{
    const auto bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data));
    const auto spaces = _mm256_cmpgt_epi8(_mm256_set1_epi8('!'), bytes);
    return static_cast<std::uint32_t>(_mm256_movemask_epi8(spaces));
}

// 区切りの直前の16バイトから末尾のlen桁だけを残す。1フィールドは最大10桁。
inline std::uint32_t decimal(const unsigned char *end, unsigned len)
{
    static constexpr auto masks = []
    {
        std::array<unsigned char, 32> arr{};
        for (unsigned j = 16; j < 32; ++j)
        {
            arr[j] = 15;
        }
        return arr;
    }();
    const auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i *>(end - 16));
    const auto mask = _mm_loadu_si128(reinterpret_cast<const __m128i *>(masks.data() + len));
    const auto digits = _mm_and_si128(bytes, mask);
    // 10a+b、100a+b の順にまとめ、最後は4桁ずつ重みを掛けて足す。
    const auto pairs = _mm_maddubs_epi16(digits, _mm_set1_epi16(0x010a));
    const auto quads = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
    const auto weighted = _mm_mullo_epi32(quads, _mm_set_epi32(1, 10000, 100000000, 0));
    const auto halves = _mm_add_epi32(weighted, _mm_srli_si128(weighted, 8));
    return static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_add_epi32(halves, _mm_srli_si128(halves, 4))));
}
#endif

// 空白区切りの非負32ビット整数、1フィールド1～10桁。指定個数の読み取りを繰り返せる。
class Reader
{
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
    static constexpr std::size_t kBlock = 128 * 1024;
    // 各区切りより前の16バイトを読めるようにし、末尾に64バイトの埋め草を置く。
    alignas(64) unsigned char storage_[kBlock + 128]{};
    std::size_t carry_ = 0;
    bool eof_{};
#else
    VerifyUnsignedBlockInput input_;
#endif
public:
    template <bool Last = false, class T = std::uint32_t>
    bool read(std::span<T> values)
    {
        static_assert(std::is_same_v<T, std::uint32_t> || std::is_same_v<T, std::int64_t>);
        if (values.empty())
        {
            return true;
        }

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
        auto *data = storage_ + 64;
        auto *out = values.data();
        auto *last = out + values.size();
        while (true)
        {
            const auto capacity = kBlock - carry_;
            const auto read = eof_ ? 0 : std::fread(data + carry_, 1, capacity, stdin);
            eof_ = read < capacity;
            const auto size = carry_ + read;
            const auto limit = (size + (eof_ ? 64 : 0)) & ~std::size_t{63};
            if (eof_)
            {
                std::fill_n(data + size, limit - size, 0);
            }
            unsigned start = 0;
            for (unsigned i = 0; i < limit; i += 64)
            {
                auto mask = separators(data + i) | (std::uint64_t{separators(data + i + 32)} << 32);
                while (mask)
                {
                    const unsigned end = i + std::countr_zero(mask);
                    mask &= mask - 1;
                    const unsigned len = end - start;
                    start = end + 1;
                    if (!len)
                    {
                        continue;
                    }
                    if (len > 10 || out == last)
                    {
                        return false;
                    }
                    *out++ = decimal(data + end, len);
                    // 分割して読む場合は、消費していない部分を次回に渡す。
                    // 最後の値がファイル末尾なら、埋め草で見つけた区切りは数えない。
                    if constexpr (!Last)
                    {
                        if (out == last)
                        {
                            carry_ = size - std::min(std::size_t{start}, size);
                            std::memmove(data, data + size - carry_, carry_);
                            return true;
                        }
                    }
                }
            }
            if (eof_)
            {
                carry_ = 0;
                return out == last;
            }
            // 次の64バイトにかかる数と、まだ走査していない末尾を次回に回す。
            carry_ = size - start;
            if (carry_ > 10 + 63)
            {
                return false;
            }
            std::memmove(data, data + start, carry_);
        }
#else
        if constexpr (std::is_same_v<T, std::uint32_t>)
        {
            return input_.read(values);
        }
        else
        {
            std::uint32_t temp[2048];
            while (!values.empty())
            {
                auto size = std::min(values.size(), std::size_t{2048});
                if (!input_.read({temp, size}))
                {
                    return false;
                }
                std::copy_n(temp, size, values.begin());
                values = values.subspan(size);
            }
            return true;
        }
#endif
    }
};

// 全データを一度に受け取る場合。AVX2版は次回への持ち越し処理を省く。
inline bool read_values(std::span<std::uint32_t> values)
{
    return Reader{}.read<true>(values);
}

// small は8桁、large は16桁以内の非負整数専用。各出力先に16バイト以上の余裕を取る。
struct DecimalChunks
{
    char table[40004]{};
    constexpr DecimalChunks()
    {
        for (unsigned i = 0; i < 10000; ++i)
        {
            unsigned x = i;
            for (int j = 3; j >= 0; --j)
            {
                table[4 * i + j] = static_cast<char>('0' + x % 10);
                x /= 10;
            }
        }
    }
    char *four(char *out, std::uint32_t x) const
    {
        std::memcpy(out, table + 4 * x, 4);
        return out + 4;
    }
    char *head(char *out, std::uint32_t x) const
    {
        const auto length = 1 + (x >= 10) + (x >= 100) + (x >= 1000);
        // 先頭の0を飛ばす。余分に書いた最大3文字は次の出力で上書きする。
        std::memcpy(out, table + 4 * x + 4 - length, 4);
        return out + length;
    }
    char *small(char *out, std::uint32_t x) const
    {
        if (x < 10000)
        {
            return head(out, x);
        }
        return four(head(out, x / 10000), x % 10000);
    }
    char *large(char *out, std::uint64_t x) const
    {
        if (x < 100'000'000)
        {
            return small(out, static_cast<std::uint32_t>(x));
        }
        const std::uint32_t low = x % 100'000'000;
        return four(four(small(out, static_cast<std::uint32_t>(x / 100'000'000)), low / 10000), low % 10000);
    }
};
}

#endif
