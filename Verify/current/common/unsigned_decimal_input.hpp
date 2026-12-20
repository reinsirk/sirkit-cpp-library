// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

// 空白区切りの10桁以内の非負整数。入力の末尾には空白がなくてもよい。
class VerifyUnsignedDecimalInput
{
    static constexpr std::size_t capacity = 1 << 17;
    unsigned char buffer_[capacity + 11];
    std::size_t pos_ = 0, end_ = 0;

    void refill()
    {
        if (pos_ > end_) throw std::runtime_error("missing integer");
        end_ -= pos_;
        std::memmove(buffer_, buffer_ + pos_, end_);
        pos_ = 0;
        end_ += std::fread(buffer_ + end_, 1, capacity - end_, stdin);
        std::memset(buffer_ + end_, 0, 11);
    }

public:
    // AtMostEightDigits は8桁以下と保証できる欄だけで指定する。
    template <bool AtMostEightDigits = false>
    std::uint32_t next()
    {
        for (;;)
        {
            if (pos_ + 11 > end_) refill();
            if (pos_ == end_) throw std::runtime_error("missing integer");
            if (buffer_[pos_] > ' ') break;
            ++pos_;
        }
        const auto *p = buffer_ + pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, p, 8);
            // 数字はビット4が立ち、空白・改行・タブ・番兵では立たない。
            const unsigned len = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            word <<= ((8 - len) * 8) & 63;
            word &= 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
            p += len;
        }
        if constexpr (!AtMostEightDigits || std::endian::native != std::endian::little)
        {
            while (*p > ' ') value = value * 10 + (*p++ - '0');
        }
        pos_ = static_cast<std::size_t>(p - buffer_);
        ++pos_;
        return value;
    }
};
#endif
