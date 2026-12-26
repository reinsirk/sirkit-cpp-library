// SPDX-License-Identifier: CC0-1.0
// https://atcoder.jp/contests/abc104/tasks/abc104_d
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <iostream>
#include <string>
#include <string_view>

namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt1000000007;

Field brute(std::string_view input)
{
    std::string s(input);
    const auto pos = s.find('?');
    Field answer = 0;
    if (pos != std::string::npos) {
        for (char c : std::string_view("ABC")) {
            s[pos] = c;
            answer += brute(s);
        }
        return answer;
    }
    for (std::size_t i = 0; i < s.size(); ++i)
        for (std::size_t j = i + 1; j < s.size(); ++j)
            for (std::size_t k = j + 1; k < s.size(); ++k)
                if (s[i] == 'A' && s[j] == 'B' && s[k] == 'C') answer += 1;
    return answer;
}

int main()
{
    const auto result = synth::recover_weighted_automaton<Field>("ABC?", brute);
    const auto &model = result.automaton;
    std::cerr << model.state_count() << " states, " << result.oracle_calls
              << " queries, max length " << result.maximum_query_length << '\n';
    std::cout << synth::emit_weighted_automaton_cpp(model);
}
