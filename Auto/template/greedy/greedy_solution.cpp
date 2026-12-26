// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した仕事を before で並べ替え、cost と同じ式で費用を求める。
// 1ファイルで提出するときは、次の #include を生成した greedy.hpp の中身に置き換える。
#include "greedy.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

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
