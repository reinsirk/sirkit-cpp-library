// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した操作で Window を更新し、value で答えを取り出す。
// 1ファイルで提出するときは、次の #include を生成した incremental.hpp の中身に置き換える。
#include "incremental.hpp"

#include <cstdint>
#include <iostream>
#include <string>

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
