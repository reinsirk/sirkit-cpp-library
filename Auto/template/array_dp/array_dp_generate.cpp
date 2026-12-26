// SPDX-License-Identifier: CC0-1.0
// 生成時だけ実行する。提出用コードにはこのファイルの全文がコメントで残る。
#include <sirkit/synthesis/array_dp.hpp>
#include <sirkit/synthesis/field.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstddef>
#include <iostream>
#include <span>
#endif

using namespace std;
namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;

// 配列の要素が取り得る値をすべて列挙する。次数の指定は不要。
const auto domain = synth::finite_values({0, 1, 2, 3, 4});

// 値の範囲が広く、更新式が要素の多項式になる場合は、上の1行を次のいずれかに置き換える。
// const auto domain = synth::polynomial_values();       // 次数を自動推定
// const auto domain = synth::polynomial_values(1);      // 1次以下と指定
// const auto domain = synth::polynomial_values<2>();    // 2列の次数を自動推定
// const auto domain = synth::polynomial_values<2>({1, 1}); // 各列で1次以下と指定
// 2列の場合は brute でも a[i][0], a[i][1] を使う。
using Item = decltype(domain)::value_type;
constexpr std::size_t max_length = 8; // 愚直解に渡す配列の最大要素数

// 空でない連続区間すべてについて、区間内の要素の積を足す。
// 多項式の検算では負数も渡される。空配列の答えも定義する。
Field brute(std::span<const Item> a)
{
    Field answer = 0;
    for (std::size_t l = 0; l < a.size(); ++l)
    {
        Field product = 1;
        for (const auto x : a.subspan(l))
        {
            product *= Field(x);
            answer += product;
        }
    }
    return answer;
}

int main(int argc, char **argv)
{
    const auto result = synth::recover_array_dp<Field>(
        domain, brute, {.max_query_length = max_length});
    std::cerr << result.automaton.state_count() << " states, " << result.oracle_calls
              << " queries, max length " << result.maximum_query_length << '\n';
    if (result.automaton.domain().polynomial())
    {
        std::cerr << "degrees:";
        for (const auto width : result.automaton.domain().widths())
            std::cerr << ' ' << width - 1;
        std::cerr << '\n';
    }
    synth::render_array_dp_header(argc, argv, result.automaton);
}
