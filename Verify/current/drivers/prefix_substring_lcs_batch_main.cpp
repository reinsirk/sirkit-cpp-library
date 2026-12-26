// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
#include <immintrin.h>
#endif

namespace
{
using Query = sirkit::PrefixSubstringLCSQuery;

#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
// 3個の整数の終端を x, y, z とする。各欄は1～4桁なので下位2ビットで x が分かる。
// x を引いて4で割ると、次の2ビットで y を連続する4候補から選べる。z も同様。
constexpr unsigned shuffle_index(unsigned x, unsigned y, unsigned z)
{
    return (x + 4 * y + 16 * z) % 64;
}

constexpr auto shuffles = []
{
    std::array<std::array<unsigned char, 16>, 64> table{};
    for (unsigned x = 1; x <= 4; ++x)
    {
        for (unsigned y = x + 2; y <= x + 5; ++y)
        {
            for (unsigned z = y + 2; z <= y + 5; ++z)
            {
                auto &row = table[shuffle_index(x, y, z)];
                row.fill(0x80);
                for (unsigned i = 0; i < x; ++i) row[4 + i - x] = static_cast<unsigned char>(i);
                for (unsigned i = x + 1; i < y; ++i) row[8 + i - y] = static_cast<unsigned char>(i);
                for (unsigned i = y + 1; i < z; ++i) row[12 + i - z] = static_cast<unsigned char>(i);
            }
        }
    }
    return table;
}();

unsigned spaces(const unsigned char *data)
{
    const auto bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data));
    return static_cast<unsigned>(_mm256_movemask_epi8(_mm256_cmpgt_epi8(_mm256_set1_epi8('!'), bytes)));
}
#endif

class QueryInput
{
    static constexpr std::size_t block = 1 << 16;
    alignas(64) unsigned char data_[block];
    std::size_t pos_ = 0, size_ = 0;

    bool number(std::uint32_t &value)
    {
        value = 0;
        bool found = false;
        for (;;)
        {
            if (pos_ == size_)
            {
                size_ = std::fread(data_, 1, block, stdin);
                pos_ = 0;
                if (!size_) return found;
            }
            const unsigned c = data_[pos_++];
            if (c <= ' ')
            {
                if (found) return true;
            }
            else
            {
                value = 10 * value + c - '0';
                found = true;
            }
        }
    }

public:
    bool read(std::span<Query> queries)
    {
        for (std::size_t j = 0; j < queries.size();)
        {
#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
            // 1行は区切りを含めて6～15バイト。先頭が0,6,...,48なら最大9行。
            if (size_ - pos_ >= 64 && queries.size() - j >= 9)
            {
                const auto *data = data_ + pos_;
                auto mask = std::uint64_t{spaces(data)} | (std::uint64_t{spaces(data + 32)} << 32);
                if (!(mask & 1) && !(mask & (mask >> 1)))
                {
                    unsigned start = 0;
                    do
                    {
                        const auto tail = mask & (mask - 1);
                        const auto last = tail & (tail - 1);
                        const unsigned x = std::countr_zero(mask);
                        const unsigned y = std::countr_zero(tail);
                        const unsigned z = std::countr_zero(last);
                        if (z - start > 14) return false;
                        // 4桁ずつ右詰めにし、2桁、4桁の順にまとめて3個を同時に変換する。
                        const auto &row = shuffles[shuffle_index(x - start, y - start, z - start)];
                        const auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i *>(data + start));
                        const auto perm = _mm_loadu_si128(reinterpret_cast<const __m128i *>(row.data()));
                        const auto digits = _mm_shuffle_epi8(_mm_and_si128(bytes, _mm_set1_epi8(15)), perm);
                        const auto pairs = _mm_maddubs_epi16(digits, _mm_set1_epi16(0x010a));
                        const auto values = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
                        static_assert(sizeof(Query) == 12);
                        std::memcpy(&queries[j++], &values, sizeof(Query));
                        start = z + 1;
                        mask = last & (last - 1);
                    } while (start <= 48);
                    pos_ += start;
                    continue;
                }
            }
#endif
            // バッファ境界と末尾、連続する空白は1個ずつ読む。
            auto &q = queries[j++];
            if (!number(q.a) || !number(q.b) || !number(q.c)) return false;
        }
        return true;
    }
};

bool write_answers(std::span<const std::uint32_t> lengths)
{
    // 文字列は最長1000バイト。回答と改行の組は1001通り。
    struct Line
    {
        char bytes[5]{};
        unsigned char size = 0;
    };
    static constexpr auto lines = []
    {
        std::array<Line, 1001> result{};
        for (unsigned i = 0; i <= 1000; ++i)
        {
            auto &line = result[i];
            unsigned n = i;
            do
            {
                line.bytes[line.size++] = static_cast<char>('0' + n % 10);
                n /= 10;
            } while (n);
            std::reverse(line.bytes, line.bytes + line.size);
            line.bytes[line.size++] = '\n';
        }
        return result;
    }();
    constexpr std::size_t block = 1 << 16;
    char output[block + 5];
    std::size_t used = 0;
    for (const auto length : lengths)
    {
        const auto &line = lines[length];
        std::memcpy(output + used, line.bytes, 5);
        used += line.size;
        if (used >= block)
        {
            if (std::fwrite(output, 1, used, stdout) != used) return false;
            used = 0;
        }
    }
    return std::fwrite(output, 1, used, stdout) == used;
}
}

int main()
{
    unsigned q;
    char s[1001], t[1001];
    if (std::scanf("%u%1000s%1000s", &q, s, t) != 3) return 1;
    auto queries = std::make_unique_for_overwrite<Query[]>(q);
    if (!QueryInput{}.read({queries.get(), q})) return 1;
    return write_answers(sirkit::prefix_substring_lcs_batch(s, t, {queries.get(), q})) ? 0 : 1;
}
