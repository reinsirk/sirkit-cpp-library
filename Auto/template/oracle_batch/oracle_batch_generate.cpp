// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。max_n と brute を設定し、各入力の答えを並列計算して表を生成する。
// 生成した oracle_batch.hpp は oracle_batch_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/oracle_batch.hpp>
#include <sirkit/synthesis/render_header.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <cstdint>
#include <numeric>
#include <span>
#include <sstream>
#include <string>
#endif

using namespace std;

// max_n に表に載せる最大の入力、threads に 1 以上のスレッド数を指定する。
// この例は n ごとに 2^n 通りを調べるため、ビルド中に計算できる範囲に収める。
constexpr unsigned max_n = 16;
constexpr unsigned threads = 2;

// 0 以上 max_n 以下の n に対する答えを返す。複数の呼び出しで変数を共有しない。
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

// 出力の書式は oracle_batch.hpp.in で変更する。以下で各欄に入れる値を作る。
int main(int argc, char **argv)
{
    std::array<unsigned, max_n + 1> inputs{};
    std::iota(inputs.begin(), inputs.end(), 0U);
    const auto answers = sirkit::synthesis::evaluate_oracle_batch(
        std::span<const unsigned>(inputs), brute, {.threads = threads});

    std::ostringstream values;
    for (auto value : answers)
        values << "\n    " << value << "ULL,";

    sirkit::synthesis::render_header(argc, argv, {{"SIZE", std::to_string(answers.size())},
                                                 {"ANSWERS", values.str()}});
}
