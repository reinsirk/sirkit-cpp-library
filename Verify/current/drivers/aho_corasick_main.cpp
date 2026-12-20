// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <string>
int main() {
    int n{}; verify_in >> n;
    // The sum of all lengths is at most 10^6, so appending never relocates the bytes.
    std::vector<char> storage;
    storage.reserve(1'000'000);
    std::string word;
    std::vector<std::string_view> words;
    words.reserve(n);
    for (int i = 0; i < n; ++i) {
        verify_in >> word;
        const auto offset = storage.size();
        storage.insert(storage.end(), word.begin(), word.end());
        words.emplace_back(storage.data() + offset, word.size());
    }
    auto links = aho_corasick_links(words);
    verify_out << links.parent.size() << '\n';
    for (std::size_t i = 1; i < links.parent.size(); ++i)
        verify_out << links.parent[i] << ' ' << links.failure[i] << '\n';
    for (int i = 0; i < n; ++i)
        verify_out << links.terminal[i] << (i + 1 == n ? '\n' : ' ');
}
