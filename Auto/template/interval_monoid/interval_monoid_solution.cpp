// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した列を lift と op で集計し、extract で答えを取り出す。
// 1ファイルで提出するときは、次の #include を生成した interval_monoid.hpp の中身に置き換える。
#include "interval_monoid.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>

int main()
{
    namespace interval = sirkit_synthesized_interval;
    std::size_t n;
    if (!(std::cin >> n))
        return 1;
    auto node = interval::e();
    for (std::size_t i = 0; i < n; ++i)
    {
        std::int64_t x;
        if (!(std::cin >> x))
            return 1;
        node = interval::op(node, interval::lift(x));
    }
    if (const auto answer = interval::extract(node))
        std::cout << *answer << '\n';
    else
        std::cout << "EMPTY\n";
}
