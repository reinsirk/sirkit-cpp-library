// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した操作で Window を更新し、value で答えを取り出す。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstdint>
#include <deque>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#endif
#include <atcoder/modint.hpp>

// 1ファイルで提出するときは、次の行を incremental.hpp の中身に置き換え、#pragma once は省く。
#include "incremental.hpp"

using namespace std;

int main()
{
    sirkit_synthesized::Window window;
    std::string op;
    while (std::cin >> op)
    {
        if (op == "pop")
            window.pop_front();
        else
        {
            std::int64_t x;
            if (!(std::cin >> x))
                return 1;
            if (op == "push")
                window.push_back(x);
            else if (op == "slide")
                window.slide(x);
            else
                return 1;
        }
        if (const auto result = window.value())
            std::cout << result->val() << '\n';
        else
            std::cout << "EMPTY\n";
    }
}
