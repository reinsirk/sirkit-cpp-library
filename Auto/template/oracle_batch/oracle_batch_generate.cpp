// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。max_n と brute を設定し、各入力の答えを並列計算して表を生成する。
// 生成した oracle_batch.hpp は oracle_batch_solution.cpp で使う。このファイルは提出しない。
#include <sirkit/synthesis/oracle_batch.hpp>

#include <array>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <span>

// 0 から max_n までの答えを並列に求める。brute は各入力を独立に計算する。
constexpr unsigned max_n = 16;
constexpr unsigned threads = 2;

std::uint64_t brute(unsigned n)
{
    // 長さ n の二進文字列を全列挙し、隣り合う 1 がないものを数える。
    static_assert(max_n < 64);
    std::uint64_t count = 0;
    for (std::uint64_t bits = 0; bits < (std::uint64_t{1} << n); ++bits)
        if ((bits & (bits >> 1)) == 0)
            ++count;
    return count;
}

int main()
{
    std::array<unsigned, max_n + 1> inputs{};
    std::iota(inputs.begin(), inputs.end(), 0U);
    const auto answers = sirkit::synthesis::evaluate_oracle_batch(
        std::span<const unsigned>(inputs), brute, {.threads = threads});

    std::cout << R"cpp(// SPDX-License-Identifier: CC0-1.0
#pragma once
#include <array>
#include <cstdint>

namespace sirkit_synthesized
{
)cpp";
    std::cout << "inline constexpr std::array<std::uint64_t, " << answers.size() << "> answers = {\n";
    for (auto value : answers)
        std::cout << "    " << value << "ULL,\n";
    std::cout << "};\n} // namespace sirkit_synthesized\n";
}
