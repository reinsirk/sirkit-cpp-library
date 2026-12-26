// SPDX-License-Identifier: CC0-1.0
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>
#endif

// ビルド時に次の行を展開した build/array_dp_submit.cpp を提出する。
#include "array_dp.hpp"

using namespace std;

// 複数列なら同じ位置の値を順に読む。列ごとに入力される問題では読み方を変える。
template<class Item>
void read_item(Item &item)
{
    if constexpr (std::is_integral_v<Item>)
        std::cin >> item;
    else
        for (auto &x : item)
            std::cin >> x;
}

int main()
{
    std::size_t n;
    if (!(std::cin >> n)) return 1;
    std::vector<sirkit_synthesized::ArrayItem> a(n);
    for (auto &item : a)
        read_item(item);
    std::cout << sirkit_synthesized::array_evaluate(a) << '\n';
}
