// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

// 問題の入力は10桁未満の非負整数と空白からなる。
#ifdef SKIP_RUNTIME_CHECKS
namespace
{
class MatrixProductInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, stdin);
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

inline constexpr auto matrix_decimal_chunks = []
{
    std::array<std::array<char, 4>, 10000> table{};
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        table[i] = {static_cast<char>('0' + i / 1000), static_cast<char>('0' + i / 100 % 10),
                    static_cast<char>('0' + i / 10 % 10), static_cast<char>('0' + i % 10)};
    }
    return table;
}();

void write_matrix(const Matrix<std::uint32_t> &values)
{
    if (values.empty())
    {
        return;
    }
    std::vector<char> line(values.cols() * 11);
    for (std::size_t i = 0; i < values.rows(); ++i)
    {
        auto *out = line.data();
        const auto row = values.row(i);
        for (std::size_t j = 0; j < row.size(); ++j)
        {
            const auto value = row[j];
            // 法は998244353なので、9桁の値は先頭1桁と4桁ずつに分けられる。
            if (value >= 100000000)
            {
                const auto upper = value / 10000;
                *out = static_cast<char>('0' + upper / 10000);
                std::memcpy(out + 1, matrix_decimal_chunks[upper % 10000].data(), 4);
                std::memcpy(out + 5, matrix_decimal_chunks[value % 10000].data(), 4);
                out += 9;
            }
            else
            {
                out = std::to_chars(out, line.data() + line.size(), value).ptr;
            }
            *out++ = j + 1 == row.size() ? '\n' : ' ';
        }
        std::fwrite(line.data(), 1, static_cast<std::size_t>(out - line.data()), stdout);
    }
}
}
#endif

int main()
{
#ifdef SKIP_RUNTIME_CHECKS
    MatrixProductInput input;
    const auto read = [&](std::span<std::uint32_t> values) { return input.read(values); };
#else
    const auto read = [](std::span<std::uint32_t> values)
    {
        for (auto &value : values)
        {
            if (!(verify_in >> value))
            {
                return false;
            }
        }
        return true;
    };
#endif
    std::array<std::uint32_t, 3> shape;
    if (!read(shape))
    {
        return 0;
    }
    const auto [n, m, k] = shape;
    Matrix<std::uint32_t> a(n, m), b(m, k);
    if (!read(a.values()) || !read(b.values()))
    {
        return 0;
    }
    const auto result = MatrixProductMod<998244353>(a, b);
#ifdef SKIP_RUNTIME_CHECKS
    write_matrix(result);
#else
    for (std::size_t i = 0; i < result.rows(); ++i)
    {
        const auto row = result.row(i);
        for (std::size_t j = 0; j < row.size(); ++j)
        {
            verify_out << row[j] << (j + 1 == row.size() ? '\n' : ' ');
        }
    }
#endif
}
