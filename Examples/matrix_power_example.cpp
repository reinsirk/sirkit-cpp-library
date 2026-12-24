// SPDX-License-Identifier: CC0-1.0
#include "../Math/Matrix_Power.cpp"
#include <array>
#include <cstdint>
#include <iostream>

int main()
{
    // F(0) = 0, F(1) = 1。状態を (F(i + 1), F(i)) の順に並べる。
    const sirkit::Matrix<std::uint32_t> step{{1, 1}, {1, 0}};
    const std::array<std::uint32_t, 2> initial{1, 0};
    const auto state = sirkit::MatrixPowerApplyMod(step, 10, initial);
    std::cout << state[0] << ' ' << state[1] << '\n'; // 89 55

    // 同じ遷移を複数の初期状態に使うときは行列を保存する。法は合成数でもよい。
    const auto ten = sirkit::MatrixPowerMod<100>(step, 10);
    const sirkit::Matrix<std::uint32_t> columns{{1, 2}, {0, 1}};
    const auto answers = sirkit::MatrixProductMod<100>(ten, columns);
    for (std::size_t j = 0; j < answers.cols(); ++j)
    {
        std::cout << answers(0, j) << ' ' << answers(1, j) << '\n'; // 89 55 / 33 44
    }
}
