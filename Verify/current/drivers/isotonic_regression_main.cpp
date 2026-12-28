// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <string>
#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<int> a(n);
    for (int &x : a)
    {
        verify_in >> x;
    }
    sirkit::IntegerPAVA fit;
    fit.reserve(n);
    std::vector<std::int64_t> answer(n);
    for (int i = n; i-- > 0;)
    {
        fit.push(a[i]);
        const auto &block = fit.blocks().back();
        const auto [q, r] = block.quotient_remainder();
        // 平均は q + r / weight。分母は20万以下なので整数のまま小数第9位に丸められる。
        constexpr std::int64_t unit = 1'000'000'000;
        answer[i] = q * unit + (r * unit + block.weight / 2) / block.weight;
    }
    for (const auto value : answer)
    {
        // 平均は1以上10^6以下。10～16桁のうち下9桁が小数部。
        auto digits = std::to_string(value);
        digits.insert(digits.size() - 9, 1, '.');
        verify_out << digits << '\n';
    }
}
