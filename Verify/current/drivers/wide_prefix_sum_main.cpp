// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_batch_io.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>

#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
// このドライバで標準入力を最初から専有する場合だけ通常ファイルを直接読む。
// それ以外では共通のストリーム入力を使う。十進変換はどちらも同じ関数。
class Reader
{
    std::span<const unsigned char> data_;
    std::size_t position_ = 0;
    std::size_t released_ = 0;
    void release()
    {
        constexpr std::size_t chunk = 256 * 1024;
        // 終わった部分だけを返す。境界の数値を読むのに必要な16バイトは残す。
        if (position_ > released_ + chunk + 16)
        {
            const auto bytes = ((position_ - released_ - 16) / chunk) * chunk;
            madvise(const_cast<unsigned char *>(data_.data() + released_), bytes, MADV_DONTNEED);
            released_ += bytes;
        }
    }

public:
    Reader()
    {
        struct stat info{};
        if (fstat(STDIN_FILENO, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 ||
            info.st_size > PTRDIFF_MAX || lseek(STDIN_FILENO, 0, SEEK_CUR) != 0 || std::ftell(stdin) != 0)
        {
            return;
        }
        const auto n = static_cast<std::size_t>(info.st_size);
        auto *ptr = mmap(nullptr, n, PROT_READ, MAP_PRIVATE, STDIN_FILENO, 0);
        if (ptr != MAP_FAILED)
        {
            data_ = {static_cast<const unsigned char *>(ptr), n};
        }
    }
    Reader(const Reader &) = delete;
    Reader &operator=(const Reader &) = delete;
    ~Reader()
    {
        if (!data_.empty())
        {
            munmap(const_cast<unsigned char *>(data_.data()), data_.size());
        }
    }
    // 操作の3項が全て読める組だけ取り出す。空白が続く場合や末尾は汎用の読み方に戻す。
    bool commands(std::span<std::uint32_t> fields)
    {
        if (fields.empty())
        {
            return true;
        }
        release();
        auto here = position_;
        const auto end = fields.data() + fields.size();
        auto dst = fields.data();
        while (here >= 16 && here <= data_.size() && data_.size() - here >= 64)
        {
            const auto *block = data_.data() + here;
            auto mask = verify_unsigned_batch::separators(block) |
                        (std::uint64_t{verify_unsigned_batch::separators(block + 32)} << 32);
            if ((mask & 1u) || (mask & (mask >> 1)))
            {
                break;
            }
            const auto count = std::min(static_cast<unsigned>((end - dst) / 3),
                                        static_cast<unsigned>(std::popcount(mask)) / 3);
            if (!count)
            {
                break;
            }
            unsigned base = 0;
            for (unsigned i = 0; i < count; ++i)
            {
                const unsigned kind = std::countr_zero(mask);
                mask &= mask - 1;
                const unsigned left = std::countr_zero(mask);
                mask &= mask - 1;
                const unsigned right = std::countr_zero(mask);
                mask &= mask - 1;
                if (kind - base > 10 || left - kind > 11 || right - left > 11)
                {
                    return false;
                }
                // 種類は0または1なので、先頭に0が補われていても一の位だけでよい。
                dst[0] = block[kind - 1] - '0';
                dst[1] = verify_unsigned_batch::decimal(block + left, left - kind - 1);
                dst[2] = verify_unsigned_batch::decimal(block + right, right - left - 1);
                dst += 3;
                base = right + 1;
            }
            here += base;
            if (dst == end)
            {
                position_ = here;
                return true;
            }
        }
        position_ = here;
        return read(std::span{dst, end});
    }
    bool read(std::span<std::uint32_t> fields)
    {
        if (fields.empty())
        {
            return true;
        }
        if (data_.empty())
        {
            static verify_unsigned_batch::Reader fallback;
            return fallback.read(fields);
        }
        release();
        auto out = fields.data();
        const auto last = out + fields.size();
        for (auto i = position_; i <= data_.size(); i += 64)
        {
            const auto *block = data_.data() + i;
            unsigned char edge[80];
            // 先頭 16 バイトと末尾だけをコピーし、十進変換と区切り検出を範囲内に保つ。
            // 長さが 64 の倍数で改行がなくても、最後の空ブロックで区切れる。
            if (i < 16 || data_.size() - i < 64)
            {
                const auto left = std::min(i, std::size_t{16});
                const auto count = std::min(data_.size() - i, std::size_t{64});
                std::memset(edge, 0, sizeof edge);
                std::memcpy(edge + 16 - left, block - left, left + count);
                block = edge + 16;
            }
            auto mask = verify_unsigned_batch::separators(block) |
                        (std::uint64_t{verify_unsigned_batch::separators(block + 32)} << 32);
            while (mask)
            {
                const auto bit = std::countr_zero(mask);
                mask &= mask - 1;
                const auto len = i + bit - position_;
                position_ = i + bit + 1;
                if (!len)
                {
                    continue;
                }
                if (len > 10)
                {
                    return false;
                }
                *out++ = verify_unsigned_batch::decimal(block + bit, static_cast<unsigned>(len));
                if (out == last)
                {
                    return true;
                }
            }
        }
        return false;
    }
};
#else
struct Reader : verify_unsigned_batch::Reader
{
    bool commands(std::span<std::uint32_t> fields)
    {
        return read(fields);
    }
};
#endif
}

int main()
{
    static Reader input;
    std::uint32_t sizes[2];
    if (!input.read({sizes, 2}))
    {
        return 0;
    }
    const unsigned n = sizes[0];
    unsigned q = sizes[1];
    // 初期列を固定長の作業用バッファから直接木に移す。
    constexpr std::size_t kChunk = 16384;
    static std::uint32_t initial[kChunk];
    bool ok = true;
    sirkit::WidePrefixSum<std::int64_t> sums(n, [&](std::size_t i)
                                             {
                                                 if (i % kChunk == 0)
                                                 {
                                                     ok = ok && input.read({initial, std::min(kChunk, n - i)});
                                                 }
                                                 return initial[i % kChunk];
                                             });
    if (!ok)
    {
        return 0;
    }

    // (N+Q)×10^9 以下なので、和は16桁以内。
    static constexpr verify_unsigned_batch::DecimalChunks digits;
    constexpr std::size_t kBlock = 128 * 1024;
    static char buffer[kBlock + 32];
    char *out = buffer;
    const auto flush = [&]
    {
        const auto size = static_cast<std::size_t>(out - buffer);
        out = buffer;
        return std::fwrite(out, 1, size, stdout) == size;
    };

    // 操作は入力順に適用し、結果の数値から文字列への変換だけをまとめて行う。
    constexpr unsigned kBatch = 8192;
    // 末尾から先読みできるように、操作列の後ろに余分な領域を置く。
    constexpr unsigned kAhead = 24;
    static std::uint32_t triples[3 * (kBatch + kAhead)];
    static std::uint64_t answers[kBatch];
    while (q)
    {
        const unsigned size = std::min(kBatch, q);
        if (!input.commands({triples, 3 * size}))
        {
            return 0;
        }
        q -= size;
        unsigned count = 0;
        for (std::size_t j = 0; j < 3 * size; j += 3)
        {
            const auto *next = triples + j + 3 * kAhead;
            sums.prefetch(next[1]);
            // 更新量を添字に使わない。種類が 0 なら 0、1 なら右端を読む。
            sums.prefetch(next[2] & (0U - next[0]));
            const auto t = triples[j], i = triples[j + 1], x = triples[j + 2];
            if (t == 0)
            {
                sums.add(i, x);
            }
            else
            {
                answers[count++] = static_cast<std::uint64_t>(sums.sum(i, x));
            }
        }
        for (unsigned j = 0; j < count; j++)
        {
            if (out >= buffer + kBlock && !flush())
            {
                return 1;
            }
            out = digits.large(out, answers[j]);
            *out++ = '\n';
        }
    }
    return flush() ? 0 : 1;
}
