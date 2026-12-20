// SPDX-License-Identifier: CC0-1.0
#include "../../../String/Palindromic_Tree.cpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

int main() {
    assert(sirkit::detail::StringTreeGrowth(7, 8, 12) == 12);
    sirkit::detail::CheckStringTreeSlots(1, 3, 2, 1, "test");
    try {
        sirkit::detail::CheckStringTreeSlots(2, 3, 2, 1, "test");
        assert(false);
    } catch (const std::length_error&) {
    }
    sirkit::PalindromicTree<> tree("ababa");
    assert(tree.length(-1) == -1 && tree.length(0) == 0);
    for (const std::int32_t root : {-1, 0}) {
        assert(tree.parent(root) == -1);
        assert(tree.suffix_link(root) == -1);
        assert(tree.first_position(root) == 0);
    }
    assert(!tree.find("{"));
    tree.reserve(0);
    tree.reserve(tree.size());

    // 頂点数が増えない追加でも、文字列の容量は別に確保する。
    sirkit::PalindromicTree<> repeated;
    repeated.reserve(3);
    for (int i = 0; i < 300; ++i) repeated.append(static_cast<std::uint8_t>('a' + i % 3));
    assert(repeated.distinct_palindrome_count() == 3 && repeated.occurrences("a") == 100);
    sirkit::PalindromicTree<256, 0> bytes("abcdefghijklmno");
    bytes.append(std::string_view(bytes.text().data() + bytes.size(), 1));
    assert(bytes.size() == 16 && bytes.text().back() == 0);

    sirkit::PalindromicTree<> batch("ab"), single("ab");
    assert(batch.append_with_suffixes("").empty());
    for (const auto more : {"abab", "acaba", "aaaa", "baaab"}) {
        const auto ids = batch.append_with_suffixes(more);
        assert(ids.size() == std::string_view(more).size());
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const auto expected = single.append(static_cast<std::uint8_t>(more[i]));
            assert(ids[i] == expected);
        }
        assert(batch.text() == single.text());
    }
    const auto self = batch.append_with_suffixes(batch.text());
    assert(self.size() == single.size() && self.back() == batch.last_node());

    const auto& same = tree;
    tree = same;
    assert(tree.text() == "ababa" && tree.occurrences("aba") == 2);
    sirkit::PalindromicTree<> other("bbb");
    other = std::move(tree);
    assert(tree.empty() && other.text() == "ababa" && other.occurrences("aba") == 2);

    try {
        other.reserve(std::numeric_limits<std::size_t>::max());
        assert(false);
    } catch (const std::length_error&) {
        assert(other.text() == "ababa");
    }

#ifndef SKIP_RUNTIME_CHECKS
    try {
        other.append(static_cast<std::uint8_t>('{'));
        assert(false);
    } catch (const std::invalid_argument&) {
        assert(other.text() == "ababa");
    }
    try {
        other.append("ba{ab");
        assert(false);
    } catch (const std::invalid_argument&) {
        assert(other.text() == "abababa" && other.occurrences("aba") == 3);
        assert(other.longest_suffix_length() == 7);
    }
    try {
        (void)other.length(-2);
        assert(false);
    } catch (const std::out_of_range&) {
    }
#endif
}
