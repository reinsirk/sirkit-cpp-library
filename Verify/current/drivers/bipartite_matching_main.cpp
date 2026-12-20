// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_decimal_input.hpp"
#include "Verify/current/common/unsigned_decimal_output.hpp"
#include <cstdio>
#include <vector>

int main() {
    VerifyUnsignedDecimalInput input;
    const int left = static_cast<int>(input.next<true>());
    const int right = static_cast<int>(input.next<true>());
    const auto m = input.next<true>();
    std::vector<std::pair<int, int>> edges;
    edges.reserve(m);
    for (std::size_t i = 0; i < m; ++i) {
        const int u = static_cast<int>(input.next<true>());
        const int v = static_cast<int>(input.next<true>());
        edges.emplace_back(u, v);
    }
    const auto pairs = BipartiteMatching::maximum_pairs(left, right, edges);
    // 左右とも10万頂点以下なので、各番号は最大5桁。
    std::vector<char> buffer(32 + 12 * pairs.size());
    char* out = verify_write_unsigned(buffer.data(), pairs.size());
    *out++ = '\n';
    for (auto [u, v] : pairs) {
        out = verify_write_unsigned(out, u);
        *out++ = ' ';
        out = verify_write_unsigned(out, v);
        *out++ = '\n';
    }
    const auto size = static_cast<std::size_t>(out - buffer.data());
    return std::fwrite(buffer.data(), 1, size, stdout) != size;
}
