// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した列を lift と op で集計し、extract で答えを取り出す。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#endif

// 1ファイルで提出するときは、次の行を interval_monoid.hpp の中身に置き換え、#pragma once は省く。
#include "interval_monoid.hpp"

using namespace std;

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
