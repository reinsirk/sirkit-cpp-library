// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。cost と仕事の例を設定し、並べ替えに使う比較関数を生成する。
// 生成した greedy.hpp は greedy_solution.cpp で使う。このファイルは提出しない。
#include <sirkit/synthesis/greedy.hpp>

#include <array>
#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

namespace synth = sirkit::synthesis;
using Job = synth::GreedyItem<2>; // 所要時間、重み

// 重み付き完了時刻の総和を最小化する。問題に合わせて目的関数と入力例を変更する。
std::uint64_t cost(std::span<const Job> jobs)
{
    std::uint64_t time = 0, total = 0;
    for (auto [duration, weight] : jobs)
    {
        time += duration;
        total += time * weight;
    }
    return total;
}

int main()
{
    const std::array pairs{std::array{Job{1, 1}, Job{2, 10}}, std::array{Job{2, 3}, Job{3, 4}},
                           std::array{Job{2, 2}, Job{3, 4}}};
    const std::vector<std::vector<Job>> validation{{{9, 2}, {2, 3}, {5, 7}}, {{1, 0}, {4, 2}, {2, 1}}};
    const auto result = synth::synthesize_greedy_order<2>(pairs, validation, cost);
    if (!result)
    {
        std::cerr << "No matching greedy order.\n";
        return 1;
    }

    const auto order = result->order;
    std::cout << R"cpp(// SPDX-License-Identifier: CC0-1.0
#pragma once
#include <array>
#include <cstdint>
#include <utility>

namespace sirkit_synthesized
{
using Job = std::array<std::uint64_t, 2>;

inline bool before(const Job &lhs, const Job &rhs)
{
)cpp";
    const auto numerator = order.numerator();
    const char *comparison = order.descending() ? " > " : " < ";
    if (const auto denominator = order.denominator())
    {
        std::cout << "    auto a = lhs[" << numerator << "], b = lhs[" << *denominator << "];\n"
                  << "    auto c = rhs[" << numerator << "], d = rhs[" << *denominator << "];\n"
                  << "    bool reversed = " << (order.descending() ? "true" : "false") << ";\n";
        // 交差積のオーバーフローを避けるため、整数部を比べてから余りの逆数に進む。
        std::cout << R"cpp(    if (!a && !b) b = 1;
    if (!c && !d) d = 1;
    if (!b || !d) return reversed ? b < d : b > d;
    if (((a | b | c | d) >> 32) == 0)
        return reversed ? a * d > c * b : a * d < c * b;
    for (;;)
    {
        if (a / b != c / d) return reversed ? a / b > c / d : a / b < c / d;
        a %= b;
        c %= d;
        if (!a || !c) return reversed ? a > c : a < c;
        std::swap(a, b);
        std::swap(c, d);
        reversed = !reversed;
    }
)cpp";
    }
    else
        std::cout << "    return lhs[" << numerator << "]" << comparison << "rhs[" << numerator << "];\n";
    std::cout << "}\n} // namespace sirkit_synthesized\n";
}
