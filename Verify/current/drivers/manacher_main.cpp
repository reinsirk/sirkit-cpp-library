// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <array>
#include <charconv>
#include <cstring>
#include <string>
#include <string_view>

int main() {
    std::string s; verify_in >> s;
    const auto lengths = PalindromicLengths(s);
    if (lengths.empty()) {
        verify_out << '\n';
        return 0;
    }
    static constexpr auto quads = [] {
        std::array<std::array<char, 4>, 10000> result{};
        for (int i = 0; i < static_cast<int>(result.size()); ++i) {
            result[i] = {
                static_cast<char>('0' + i / 1000),
                static_cast<char>('0' + i / 100 % 10),
                static_cast<char>('0' + i / 10 % 10),
                static_cast<char>('0' + i % 10),
            };
        }
        return result;
    }();
    std::array<char, 65536> buffer;
    char* position = buffer.data();
    for (const int length : lengths) {
        if (position >= buffer.data() + buffer.size() - 12) {
            verify_out << std::string_view(buffer.data(), position - buffer.data());
            position = buffer.data();
        }
        if (length < 10) {
            *position++ = static_cast<char>('0' + length);
        } else if (length < 10000) {
            const auto digits = length >= 1000 ? 4 : length >= 100 ? 3 : 2;
            std::memcpy(position, quads[length].data() + 4 - digits, digits);
            position += digits;
        } else if (length < 1000000) {
            // Library Checkerの最大長では、先頭は1桁か2桁で残りは常に4桁。
            const auto high = length / 10000;
            const auto* high_text = quads[high].data() + 2;
            const bool two_digits = high >= 10;
            position[0] = high_text[!two_digits];
            position[1] = high_text[1];
            position += 1 + two_digits;
            std::memcpy(position, quads[length % 10000].data(), 4);
            position += 4;
        } else {
            position = std::to_chars(position, position + 10, length).ptr;
        }
        *position++ = ' ';
    }
    position[-1] = '\n';
    verify_out << std::string_view(buffer.data(), position - buffer.data());
}
