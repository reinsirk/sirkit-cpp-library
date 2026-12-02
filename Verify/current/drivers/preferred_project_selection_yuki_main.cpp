// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main() {
    int height{}, width{};
    verify_in >> height >> width;
    TwoVariableSubmodularOpt<std::int64_t> model(height + width);
    std::vector<std::int64_t> column_costs(width);
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            std::int64_t cost{};
            verify_in >> cost;
            // 列を選ぶ場合の費用に加え、行だけ選ぶ場合にも同じ費用を課す。
            column_costs[column] += cost;
            model.add_psp_penalty(row, height + column, cost);
        }
    }
    // 報酬が非負なので、選ばれた行と列の和集合を植えればよい。
    for (int row = 0; row < height; ++row) {
        std::int64_t reward{};
        verify_in >> reward;
        model.add_single_cost(row, 0, -reward);
    }
    for (int column = 0; column < width; ++column) {
        std::int64_t reward{};
        verify_in >> reward;
        model.add_single_cost(height + column, 0, column_costs[column] - reward);
    }
    verify_out << -model.solve() << '\n';
}
