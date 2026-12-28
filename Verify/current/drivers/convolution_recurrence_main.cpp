// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    using Row = std::vector<std::uint32_t>;
    std::size_t n{}, m{}, t{};
    verify_in >> n >> m >> t;
    std::vector<Row> base(n, Row(t + 1)), kernels(m, Row(t));
    base[0][0] = 1;
    std::vector<sirkit::ConvolutionTransition> edges;
    for (std::size_t i = 0; i < m; ++i)
    {
        std::size_t u{}, v{};
        verify_in >> u >> v;
        edges.push_back({u - 1, v - 1, i});
        edges.push_back({v - 1, u - 1, i});
        for (auto &x : kernels[i])
        {
            verify_in >> x;
        }
    }
    verify_out << sirkit::convolution_recurrence(std::move(base), kernels, edges)[0][t] << '\n';
}
