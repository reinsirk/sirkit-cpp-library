// SPDX-License-Identifier: CC0-1.0
#pragma once

#include <fstream>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace sirkit::synthesis
{
// CMake が渡す .hpp.in を読み、@NAME@ を生成した値で置き換える。
// 挿入したコードは再解釈しない。メールアドレスなどの単独の @ はそのまま残す。
inline void render_header(int argc, char **argv,
                          std::initializer_list<std::pair<std::string_view, std::string_view>> fields)
{
    if (argc != 2)
        throw std::invalid_argument("Expected a .hpp.in file path");
    std::ifstream input(argv[1]);
    if (!input)
        throw std::runtime_error(std::string("Cannot open template: ") + argv[1]);

    std::string line;
    while (std::getline(input, line))
    {
        std::string_view rest(line);
        while (!rest.empty())
        {
            const auto start = rest.find('@');
            std::cout << rest.substr(0, start);
            if (start == rest.npos)
                break;
            rest.remove_prefix(start + 1);
            const auto end = rest.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
            if (end == 0 || end == rest.npos || rest[end] != '@')
            {
                std::cout << '@';
                continue;
            }
            const auto key = rest.substr(0, end);
            auto field = fields.begin();
            while (field != fields.end() && field->first != key)
                ++field;
            if (field == fields.end())
                throw std::runtime_error(std::string(argv[1]) + ": unknown placeholder @" + std::string(key) + "@");
            std::cout << field->second;
            rest.remove_prefix(end + 1);
        }
        std::cout << '\n';
    }
    if (input.bad() || !std::cout.flush())
        throw std::runtime_error(std::string("Failed to process template: ") + argv[1]);
}
} // namespace sirkit::synthesis
