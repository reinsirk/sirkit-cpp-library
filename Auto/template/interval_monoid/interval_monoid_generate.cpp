// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。brute と入力例を設定し、区間の集計処理を生成する。
// 生成した interval_monoid.hpp は interval_monoid_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/render_header.hpp>
#include <sirkit/synthesis/monoid.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <vector>
#endif

using namespace std;

using Int = std::int64_t;

// 空でない連続部分列の最大和。求めたい値に合わせてこの関数と入力例を書き換える。
std::optional<Int> brute(std::span<const Int> values)
{
    std::optional<Int> best;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        Int sum = 0;
        for (const auto x : values.subspan(i))
        {
            sum += x;
            if (!best || sum > *best)
                best = sum;
        }
    }
    return best;
}

int main(int argc, char **argv)
{
    namespace synth = sirkit::synthesis;
    // samples には候補を絞れる例を、validation には別の検算用の例を入れる。
    const std::vector<std::vector<Int>> samples{{}, {-8, -2, -5}, {4, -1, 3, -8}};
    const std::vector<std::vector<Int>> validation{{-7, 3, 4, -2}, {-5}, {2, 1}};
    const auto result = synth::synthesize_interval_monoid(brute, samples, validation);
    if (!result)
    {
        std::cerr << "No matching interval monoid.\n";
        return 1;
    }
    // 出力に補助関数を追加するときは interval_monoid.hpp.in の @BODY@ の後に書く。
    synth::render_header(argc, argv, {{"BODY", synth::emit_interval_monoid_cpp(result->kind)}});
}
