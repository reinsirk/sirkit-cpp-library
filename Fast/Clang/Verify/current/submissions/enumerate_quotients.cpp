#define SKIP_RUNTIME_CHECKS
// Profile: Fast/Clang; online judgement is recorded separately.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/enumerate_quotients

// Library: Math/Floor_Quotients.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang・速度優先（入力検査を除外）。 所有・解放の省略は各APIの前提を参照。
// 生成元: Math/Floor_Quotients.cpp
// 参考（商の区間列挙）: https://nyaannyaan.github.io/library/math/enumerate-quotient.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_quotients.md
//
// API一覧
// for_each_floor_quotient(n,visit): 1<=i<=nでfloor(n/i)が一定の各閉区間をi昇順に列挙する。
// visit(first,last,quotient)を区間ごとに呼ぶ。nはuint64_t。O(sqrt(n+1))時間・O(1)追加領域。
// FloorQuotients(n): 相異なる商を昇順に列挙する準備。O(log(n+2))時間・O(1)領域。
// size(): 商の個数をuint64_tで返す。O(1)。for_each(visit): 各商を昇順にvisitへ渡す。
// for_eachはコールバックを除いてO(size()+1)時間・O(1)追加領域。何度でも呼べる。
// enumerate_quotients(n): 相異なる商を昇順で返す。O(sqrt(n+1))時間・領域。
// n=0ではvisitを呼ばず、商の列は空。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstdint>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FLOOR_QUOTIENTS_DEFINED
#define SIRKIT_FLOOR_QUOTIENTS_DEFINED

template <class Visit>
void for_each_floor_quotient(std::uint64_t n, Visit &&visit)
{
    for (std::uint64_t first = 1; first <= n;)
    {
        const auto quotient = n / first;
        const auto last = first <= quotient ? first : n / quotient;
        visit(first, last, quotient);
        if (last == n)
        {
            return;
        }
        first = last + 1;
    }
}

class FloorQuotients
{
  public:
    explicit FloorQuotients(std::uint64_t n) : n_(n)
    {
        // high は平方根より大きく、middle は常に 2^32 未満。
        std::uint64_t high = std::uint64_t{1} << ((std::bit_width(n) + 1) / 2);
        while (high - root_ > 1)
        {
            const auto middle = (root_ + high) / 2;
            if (middle * middle <= n)
            {
                root_ = middle;
            }
            else
            {
                high = middle;
            }
        }
        large_count_ = n / (root_ + 1);
    }

    std::uint64_t size() const { return root_ + large_count_; }

    template <class Visit>
    void for_each(Visit &&visit) const
    {
        for (std::uint64_t quotient = 1; quotient <= root_; ++quotient)
        {
            visit(std::uint64_t{quotient});
        }
        for (auto divisor = large_count_; divisor > 0; --divisor)
        {
            visit(n_ / divisor);
        }
    }

  private:
    std::uint64_t n_;
    std::uint64_t root_ = 0;
    std::uint64_t large_count_;
};

inline std::vector<std::uint64_t> enumerate_quotients(std::uint64_t n)
{
    const FloorQuotients quotients(n);
    std::vector<std::uint64_t> result;
    result.reserve(quotients.size());
    quotients.for_each([&](auto q) { result.push_back(q); });
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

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
