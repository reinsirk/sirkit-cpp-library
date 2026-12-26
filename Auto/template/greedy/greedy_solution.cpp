// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した仕事を before で並べ替え、cost と同じ式で費用を求める。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>
#endif

// 1ファイルで提出するときは、次の行を greedy.hpp の中身に置き換え、#pragma once は省く。
#include "greedy.hpp"

using namespace std;

int main()
{
    std::size_t n;
    while (std::cin >> n)
    {
        std::vector<sirkit_synthesized::Job> jobs(n);
        for (auto &[duration, weight] : jobs)
            if (!(std::cin >> duration >> weight))
                return 1;
        std::sort(jobs.begin(), jobs.end(), sirkit_synthesized::before);

        // 生成用の cost と同じ目的関数。合計が 64 ビットに収まる入力を扱う。
        std::uint64_t time = 0, total = 0;
        for (auto [duration, weight] : jobs)
        {
            time += duration;
            total += time * weight;
        }
        std::cout << total << '\n';
    }
}
