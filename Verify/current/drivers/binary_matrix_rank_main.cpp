// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <string>
#include <string_view>
int main() {
    std::size_t n{},m{};verify_in>>n>>m;
    std::string row;
    verify_out << BinaryMatrix::rank_from_rows(n, m, [&]() -> std::string_view {
        verify_in >> row;
        return row;
    }) << '\n';
}
