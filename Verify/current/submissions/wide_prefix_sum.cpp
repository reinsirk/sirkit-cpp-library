#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: f736cec6841a56d1707ba094af266cc729c5c6aa5605038afb39219c2954f737
// Verify: https://judge.yosupo.jp/problem/point_add_range_sum
// Submission: https://judge.yosupo.jp/submission/426915

// Library: DataStructure/Wide_Prefix_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（多分木の累積和）: https://en.algorithmica.org/hpc/data-structures/segment-trees/
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/wide_prefix_sum.md
//
// API一覧
// WidePrefixSum<T>(n または vector<T>): 32/64ビット整数。n個の0または初期列からO(n+1)で構築。
// 各初期値はT型。Tが64ビットなら、全値をTで表せる32ビット整数型でもよい。
// WidePrefixSum<T>(n,generate): generate(i)を i=0,...,n-1 の順に各1回呼び、各初期値を得る。
// prefetch(i): 後で参照する位置を先読みするヒント。0<=i<=size() の範囲外は無視。O(1)。
// size(): 要素数。add(i,x): 0始まりの点加算。prefix(r): [0,r) の和。sum(l,r): [l,r) の和。
// 更新と照会はO(log(n+1))。加算は型幅で周回。64バイト単位の多分木を使う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <cstddef>
#include <cstring>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WIDE_PREFIX_SUM_DEFINED
#define SIRKIT_WIDE_PREFIX_SUM_DEFINED

template <class T>
class WidePrefixSum
{
    static_assert(std::is_integral_v<T> && (sizeof(T) == 4 || sizeof(T) == 8));
    using U = std::make_unsigned_t<T>;
    static constexpr std::size_t width = 64 / sizeof(T);
    struct alignas(64) Block
    {
        U sums[width];
        // 各コンストラクタとマスクの作成時に全要素を書き込む。
        constexpr Block() noexcept
        {
        }
    };
    static_assert(sizeof(Block) == sizeof(U) * width);
    static constexpr auto masks = []
    {
        std::array<Block, width> table{};
        for (std::size_t i = 0; i < width; ++i)
        {
            for (std::size_t j = 0; j < width; ++j)
            {
                table[i].sums[j] = j > i ? ~U{} : U{};
            }
        }
        return table;
    }();

    std::size_t n_;
    std::vector<Block> blocks_;

    // 各ブロックの配列を越えて U* を進めず、バイト列として連続した記憶域を参照する。
    U read(std::size_t offset, std::size_t index) const
    {
        const auto all = std::as_bytes(std::span{blocks_});
        U result;
        std::memcpy(&result, all.data() + sizeof(U) * (offset * width + index), sizeof(U));
        return result;
    }

    U prefix_unchecked(std::size_t r) const
    {
        U result = 0;
        std::size_t offset = 0, last = n_;
        while (r)
        {
            result += read(offset, r);
            r /= width;
            last /= width;
            offset += last + 1;
        }
        return result;
    }

    static std::size_t block_count(std::size_t n)
    {
        std::size_t count = 0;
        while (n)
        {
            n /= width;
            count += n + 1;
        }
        return count;
    }

public:
    explicit WidePrefixSum(std::size_t n) : n_(n), blocks_(block_count(n))
    {
        for (auto &block : blocks_)
        {
            for (auto &value : block.sums)
            {
                value = 0;
            }
        }
    }

    // 先頭から順に初期値を作る。上の段は子の総和を同じ場所で累積和に直す。
    template <class Generate, class V = std::remove_cvref_t<std::invoke_result_t<Generate &, std::size_t>>>
        requires(std::is_same_v<T, V> || (std::is_integral_v<V> && sizeof(V) == 4 && sizeof(T) == 8 &&
                                          (std::is_signed_v<T> || std::is_unsigned_v<V>)))
    WidePrefixSum(std::size_t n, Generate &&generate) : n_(n), blocks_(block_count(n))
    {
        if (n == 0)
        {
            return;
        }
        std::size_t offset = 0, size = n;
        // 完全なブロックは全枠を書き込む。各段の端だけを先に0で埋める。
        const auto clear_tail = [&](std::size_t index)
        {
            std::memset(blocks_[index].sums, 0, sizeof(Block));
        };
        clear_tail(n / width);
        const auto level = [&](auto get)
        {
            const auto full = size / width;
            const auto next = offset + full + 1;
            if (full)
            {
                clear_tail(next + full / width);
            }
            const auto write = [&](std::size_t b, std::size_t count)
            {
                U sum = 0;
                auto &slots = blocks_[offset + b].sums;
                std::size_t j = 0;
                // 2個分を読み出してから上書きし、累積和への依存を短くする。
                for (; j + 1 < count; j += 2)
                {
                    const U first = static_cast<U>(get(b, j));
                    const U second = static_cast<U>(get(b, j + 1));
                    slots[j] = sum;
                    slots[j + 1] = sum + first;
                    sum += first + second;
                }
                if (count == width)
                {
                    blocks_[next + b / width].sums[b % width] = sum;
                }
                else
                {
                    if (j < count)
                    {
                        const U value = static_cast<U>(get(b, j));
                        slots[j] = sum;
                        sum += value;
                    }
                    slots[count] = sum;
                }
            };
            for (std::size_t b = 0; b < full; ++b)
            {
                write(b, width);
            }
            if (size % width)
            {
                write(full, size % width);
            }
            size = full;
            offset = next;
        };
        level([&](std::size_t b, std::size_t j)
              {
                  return generate(b * width + j);
              });
        while (size)
        {
            level([&](std::size_t b, std::size_t j)
                  {
                      return blocks_[offset + b].sums[j];
                  });
        }
    }

    explicit WidePrefixSum(const std::vector<T> &a)
        : WidePrefixSum(a.size(), [&](std::size_t i)
                        {
                            return a[i];
                        })
    {
    }

    template <class V>
        requires(std::is_integral_v<V> && sizeof(V) == 4 && sizeof(T) == 8 && (std::is_signed_v<T> || std::is_unsigned_v<V>))
    explicit WidePrefixSum(const std::vector<V> &a)
        : WidePrefixSum(a.size(), [&](std::size_t i)
                        {
                            return a[i];
                        })
    {
    }

    std::size_t size() const
    {
        return blocks_.empty() ? 0 : n_;
    }

    void prefetch(std::size_t i) const noexcept
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__))
        if (i <= n_ && !blocks_.empty())
        {
            const auto all = std::as_bytes(std::span{blocks_});
            __builtin_prefetch(all.data() + i * sizeof(U));
            if (n_ >= width)
            {
                __builtin_prefetch(all.data() + ((n_ / width + 1) * width + i / width) * sizeof(U));
            }
        }
#else
        static_cast<void>(i);
#endif
    }

    void add(std::size_t i, T x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("WidePrefixSum::add");
        }
#endif
        std::size_t offset = 0, last = n_;
        do
        {
            auto &block = blocks_[offset + i / width];
            const auto &mask = masks[i % width];
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__SSE2__) || defined(__ARM_NEON))
            // 命令幅ごとに処理し、同じ加算値を各段で使い回す。
#if defined(__AVX512F__)
            constexpr std::size_t bytes = 64;
#elif defined(__AVX2__)
            constexpr std::size_t bytes = 32;
#else
            constexpr std::size_t bytes = 16;
#endif
            typedef U Pack __attribute__((vector_size(bytes)));
            for (std::size_t j = 0; j < width; j += bytes / sizeof(U))
            {
                Pack values, enabled;
                std::memcpy(&values, block.sums + j, bytes);
                std::memcpy(&enabled, mask.sums + j, bytes);
                values += enabled & static_cast<U>(x);
                std::memcpy(block.sums + j, &values, bytes);
            }
#else
            for (std::size_t j = 0; j < width; ++j)
            {
                block.sums[j] += static_cast<U>(x) & mask.sums[j];
            }
#endif
            i /= width;
            last /= width;
            offset += last + 1;
        } while (last);
    }

    T prefix(std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (r > size())
        {
            throw std::out_of_range("WidePrefixSum::prefix");
        }
#endif
        return static_cast<T>(prefix_unchecked(r));
    }

    T sum(std::size_t l, std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > size())
        {
            throw std::out_of_range("WidePrefixSum::sum");
        }
#endif
        // 最下段だけで答えが出る範囲。ムーブ元の空の木ではデータを読まない。
        if (r < width)
        {
            if (r == 0)
            {
                return 0;
            }
            return static_cast<T>(blocks_[0].sums[r] - blocks_[0].sums[l]);
        }
        if (l == 0)
        {
            return static_cast<T>(prefix_unchecked(r));
        }

        // 両端が同じ上位ブロック内なら、そこから上の寄与は差を取ると消える。
        // 近い両端は上位の桁が一致するまで、遠い両端は原則同じ段数だけたどる。
        const auto diff = l ^ r;
        // n が段の変わり目に近いときは、最上段が必要な右端だけをそこまでたどる。
        const auto top = n_ - n_ / width;
        std::size_t last = diff < width * width * width ? diff : (r > top ? r : top);
        std::size_t offset = 0, size = n_;
        U result = 0;
        do
        {
            result += read(offset, r) - read(offset, l);
            l /= width;
            r /= width;
            last /= width;
            size /= width;
            offset += size + 1;
        } while (last);
        return static_cast<T>(result);
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_batch_io.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_BATCH_IO_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BATCH_IO_DEFINED
// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif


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
