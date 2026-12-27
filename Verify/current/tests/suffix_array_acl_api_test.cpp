// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
// 公開APIの型・呼出し形式と、追加の列型を独立な短列参照で確認する。
#ifndef SUFFIX_HEADER
#define SUFFIX_HEADER "../../../String/Suffix_Array.cpp"
#endif
#include SUFFIX_HEADER
#include SUFFIX_HEADER
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {
using Result = std::vector<int>;
using StringSA = Result (*)(const std::string&);
using VectorSA = Result (*)(const std::vector<int>&);
using BoundedSA = Result (*)(const std::vector<int>&, int);
using StringLCP = Result (*)(const std::string&, const Result&);
using VectorLCP = Result (*)(const std::vector<int>&, const Result&);
static_assert(std::is_same_v<decltype(static_cast<StringSA>(&build_suffix_array)), StringSA>);
static_assert(std::is_same_v<decltype(static_cast<VectorSA>(&build_suffix_array<int>)), VectorSA>);
static_assert(std::is_same_v<decltype(static_cast<BoundedSA>(&build_suffix_array)), BoundedSA>);
static_assert(std::is_same_v<decltype(static_cast<StringLCP>(&build_lcp_array)), StringLCP>);
static_assert(std::is_same_v<decltype(static_cast<VectorLCP>(&build_lcp_array<int>)), VectorLCP>);
template<class S> concept HasLegacySA = requires(const S& s) { SuffixArray(s); };
template<class S> concept HasLegacyLCP = requires(const S& s, const Result& sa) { LCPArray(s, sa); };
static_assert(!HasLegacySA<std::string>);
static_assert(!HasLegacyLCP<std::string>);
std::uint64_t checks = 0;
void check(bool yes) { ++checks; if (!yes) std::abort(); }
template<class Exception, class F> void rejects(F f) {
    bool yes = false;
    try { f(); } catch (const Exception&) { yes = true; }
    check(yes);
}
template<class S> decltype(auto) value(const S& s, int i) {
    if constexpr (std::is_same_v<std::remove_cvref_t<S>, std::string> ||
                  std::is_same_v<std::remove_cvref_t<S>, std::string_view>)
        return static_cast<unsigned char>(s[i]);
    else return (s[i]);
}
template<class S> Result naive_sa(const S& s) {
    const int n = static_cast<int>(s.size());
    Result order(n); std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        while (a < n && b < n) {
            const auto& x = value(s, a); const auto& y = value(s, b);
            if (x < y) return true;
            if (y < x) return false;
            ++a; ++b;
        }
        return a == n && b != n;
    });
    return order;
}
template<class S> Result naive_lcp(const S& s, const Result& sa) {
    const int n = static_cast<int>(s.size());
    Result answer(n ? n - 1 : 0);
    for (int i = 0; i + 1 < n; ++i)
        while (answer[i] < n - sa[i] && answer[i] < n - sa[i + 1] &&
               s[sa[i] + answer[i]] == s[sa[i + 1] + answer[i]]) ++answer[i];
    return answer;
}
template<class T> void vector_case(const std::vector<T>& s) {
    const auto expected = naive_sa(s);
    check(build_suffix_array(s) == expected);
    check(build_suffix_array<T>(s) == expected);
    check(build_lcp_array(s, expected) == naive_lcp(s, expected));
    check(build_lcp_array<T>(s, expected) == naive_lcp(s, expected));
}
struct OnlyLess {
    int x;
    explicit OnlyLess(int v) : x(v) {}
    OnlyLess(const OnlyLess&) = delete;
    OnlyLess& operator=(const OnlyLess&) = delete;
    OnlyLess(OnlyLess&&) = default;
    OnlyLess& operator=(OnlyLess&&) = default;
    bool operator<(const OnlyLess& other) const { return x < other.x; }
    bool operator==(const OnlyLess&) const = delete;
    bool operator!=(const OnlyLess&) const = delete;
};
struct BooleanProxy {
    bool x;
    explicit operator bool() const { return x; }
    bool operator!() const = delete;
};
struct OnlyEquality {
    int x;
    explicit OnlyEquality(int v) : x(v) {}
    OnlyEquality(const OnlyEquality&) = delete;
    OnlyEquality& operator=(const OnlyEquality&) = delete;
    OnlyEquality(OnlyEquality&&) = default;
    OnlyEquality& operator=(OnlyEquality&&) = default;
    BooleanProxy operator==(const OnlyEquality& other) const { return {x == other.x}; }
};
struct Huge {
    std::size_t n;
    std::size_t size() const { return n; }
    int operator[](int) const { std::abort(); }
};
void generic_lcp_cases() {
    const std::vector<int> codes{2, 1, 2, 1, 2, 3, 1};
    const auto sa = naive_sa(codes), expected = naive_lcp(codes, sa);
    std::vector<OnlyEquality> eq;
    eq.reserve(codes.size());
    for (int x : codes) eq.emplace_back(x);
    check(build_lcp_array(eq, sa) == expected);
    check(build_lcp_array<OnlyEquality>(eq, sa) == expected);
    const std::array<OnlyEquality, 7> a{OnlyEquality(2), OnlyEquality(1), OnlyEquality(2),
        OnlyEquality(1), OnlyEquality(2), OnlyEquality(3), OnlyEquality(1)};
    check(build_lcp_array(a, sa) == expected);
    check(build_lcp_array(std::span<const int>(codes), sa) == expected);
    const std::array<int, 7> numbers{2, 1, 2, 1, 2, 3, 1};
    check(build_lcp_array(numbers, sa) == expected);
}

template <class S>
void search_case(const S &s, const Result &sa, const S &pattern)
{
    int first = 0, last = 0;
    for (const int p : sa)
    {
        std::size_t i = 0;
        while (i < pattern.size() && p + i < s.size() && value(s, p + i) == value(pattern, i))
        {
            ++i;
        }
        const bool match = i == pattern.size();
        const bool smaller = !match && (p + i == s.size() || value(s, p + i) < value(pattern, i));
        first += smaller;
        last += smaller || match;
    }
    check(SuffixArrayEqualRange(s, sa, pattern) == std::pair(first, last));
}

void text_case(const std::string &s)
{
    const auto sa = naive_sa(s);
    const auto lcp = naive_lcp(s, sa);
    check(build_suffix_array(s) == sa);
    check(build_suffix_array(std::string_view(s)) == sa);
    check(build_lcp_array(s, sa) == lcp);
    check(build_lcp_array(std::string_view(s), sa) == lcp);
    std::vector<int> bytes;
    for (unsigned char c : s)
    {
        bytes.push_back(c);
    }
    check(build_suffix_array(bytes, 255) == sa);
    check(build_suffix_array(bytes) == sa);
    check(build_lcp_array(bytes, sa) == lcp);
    for (const auto &pattern : {std::string(), s.substr(0, 1), s.substr(s.size() / 2, 9), s + '\0',
                                std::string("\0\x80\xff", 3), std::string("\xff\xff", 2)})
    {
        search_case(s, sa, pattern);
        std::vector<int> key;
        for (unsigned char c : pattern)
        {
            key.push_back(c);
        }
        search_case(bytes, sa, key);
    }
}

void induced_cases()
{
    std::uint32_t state = 140713;
    const auto next = [&]()
    {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    for (int n : {0, 1, 14, 15, 16, 17, 30, 31, 32, 63, 64, 65, 127, 128, 129, 255, 256, 257})
    {
        for (int alphabet : {2, 3, 5, 256})
        {
            std::string text;
            for (int i = 0; i < n; ++i)
            {
                text += static_cast<char>(next() % alphabet);
            }
            text_case(text);
        }
    }
    std::string permutation;
    for (int i = 0; i < 256; ++i)
    {
        permutation += static_cast<char>(73 * i);
    }
    text_case(permutation);
    text_case(std::string(48, 'm') + 'z' + std::string(30, 'm'));
    text_case(std::string(48, 'z') + 'm' + std::string(30, 'z'));
    for (const auto &block : {std::string("z"), std::string("ba"), std::string("aab"), std::string("\xff\0b\x80", 4),
                              std::string("cabacab"), std::string("abaabaabac")})
    {
        std::string text;
        for (int n = 0; n < 255; ++n)
        {
            text += block[n % block.size()];
        }
        text_case(text);
        text.back() = 'q';
        text_case(text);
    }

    // LMS 間隔のそろう列と、片方だけ次の LMS に到達する部分列 bcb と bcba を含む列。
    std::string fixed = "c", variable = "c";
    for (int i = 0; i < 120; ++i)
    {
        fixed += (next() & 1) ? "ac" : "bc";
        variable += (next() & 1) ? "bcbcbac" : "bcacbc";
    }
    text_case(fixed);
    text_case(variable);

    // 異なる長さ、同じ長さで末尾だけ異なる、完全に一致する LMS 部分列を混ぜる。
    std::string sparse;
    for (int i = 0; i < 32; ++i)
    {
        sparse.append(19 + (i % 5 == 0), i % 7 ? 'a' : 'b');
        sparse += 'z';
    }
    text_case(sparse);

    // 同じ長い接頭辞を持つ接尾辞が多い列。区切りまでの a が多いものほど先に来る。
    // 同数なら最後の区切りが大きいときだけ、左のブロックから順に並ぶ。
    constexpr int width = 128;
    for (int blocks : {7, 8, 9, 15, 16, 17})
    {
        for (char last : {'b', 'm', 'z'})
        {
            std::string text(blocks * width, 'a');
            for (int i = 1; i <= blocks; ++i)
            {
                text[i * width - 1] = 'm';
            }
            text.back() = last;
            Result expected;
            for (int offset = 0; offset < width; ++offset)
            {
                for (int i = 0; i < blocks; ++i)
                {
                    const int block = last > 'm' ? i : blocks - 1 - i;
                    expected.push_back(block * width + offset);
                }
            }
            check(build_suffix_array(text) == expected);
            check(build_suffix_array(std::vector<int>(text.begin(), text.end()), 255) == expected);
            check(build_lcp_array(text, expected) == naive_lcp(text, expected));
        }
    }
}

void integer_cases()
{
    char mutable_text[] = "abac";
    check(build_suffix_array(mutable_text) == naive_sa(std::string(mutable_text)));
    const std::vector<bool> bits{false, true, false, true, true};
    for (const auto &key : {std::vector<bool>{false, true}, std::vector<bool>{true, false, true, false}, bits})
    {
        search_case(bits, naive_sa(bits), key);
    }
    const std::vector<int> signed_symbols{-1, -3, 7, -3, 7, 0, 1};
    search_case(signed_symbols, naive_sa(signed_symbols), std::vector<int>{-3, 7});
    search_case(signed_symbols, naive_sa(signed_symbols), std::vector<int>{-3, 7, -1});
    vector_case(std::vector<std::int8_t>{INT8_MIN, INT8_MAX, 0, -1, INT8_MIN});
    vector_case(std::vector<std::int64_t>{INT64_MIN + 2, INT64_MIN, INT64_MIN + 1});
    vector_case(std::vector<std::uint64_t>{UINT64_MAX, UINT64_MAX - 1, UINT64_MAX - 2, UINT64_MAX});
    vector_case(std::vector<int>{0, 0, 3, 2}); // 値域の幅が n - 1 でも重複あり。
    const int upper = std::numeric_limits<int>::max() - 2;
    for (int n : {2047, 2048, 2049, 4096})
    {
        std::vector<int> dense, sparse;
        std::vector<std::int64_t> wide;
        for (int i = 0; i < n; ++i)
        {
            dense.push_back((i * 31) % n);
            sparse.push_back((i * 47) % 509 * 1000003);
            wide.push_back(static_cast<std::int64_t>(i % 397) * std::int64_t{100000000003});
        }
        wide[0] = INT64_MIN;
        wide[1] = INT64_MAX;
        sparse.back() = upper;
        vector_case(wide);
        vector_case(sparse);
        check(build_suffix_array(sparse, upper) == naive_sa(sparse));
        check(build_suffix_array(dense, upper) == naive_sa(dense));
        dense.back() = dense[0];
        check(build_suffix_array(dense, upper) == naive_sa(dense));
    }
}

}
int main() {
    induced_cases();
    integer_cases();
    check(build_suffix_array({}).empty());
#ifndef SKIP_RUNTIME_CHECKS
    bool null_rejected=false;try{(void)build_suffix_array(static_cast<const char*>(nullptr));}catch(const std::invalid_argument&){null_rejected=true;}check(null_rejected);
#endif
    const StringSA string_sa = &build_suffix_array;
    const VectorSA vector_sa = &build_suffix_array<int>;
    const BoundedSA bounded_sa = &build_suffix_array;
    const StringLCP string_lcp = &build_lcp_array;
    const VectorLCP vector_lcp = &build_lcp_array<int>;
    const Result banana{5, 3, 1, 0, 4, 2};
    check(string_sa("banana") == banana);
    check(build_suffix_array("banana") == banana);
    check(string_lcp("banana", banana) == Result({1, 3, 0, 0, 2}));
    check(build_lcp_array("banana", banana) == Result({1, 3, 0, 0, 2}));
    const std::vector<int> sample{2, 1, 2, 1};
    const auto sample_sa = naive_sa(sample);
    check(vector_sa(sample) == sample_sa);
    check(bounded_sa(sample, 2) == sample_sa);
    check(build_suffix_array<int>({2, 1, 2, 1}) == sample_sa);
    check(vector_lcp(sample, sample_sa) == naive_lcp(sample, sample_sa));
    check(build_lcp_array<int>({2, 1, 2, 1}, sample_sa) == naive_lcp(sample, sample_sa));
    for (const std::string &s : {std::string{}, std::string("a"), std::string("aa"),
            std::string("abba"), std::string({'\0', '\xff', '\x80', '\0', '\xff'}),
            std::string("mississippi")}) {
        const auto saved = s; const auto sa = naive_sa(s), lcp = naive_lcp(s, sa);
        const std::string_view view(s);
        check(build_suffix_array(s) == sa);
        check(build_suffix_array(view) == sa);
        check(build_lcp_array(s, sa) == lcp);
        check(build_lcp_array(view, sa) == lcp);
        check(s == saved);
    }
    vector_case(std::vector<int>{});
    vector_case(std::vector<char>{'\xff', '\0', '\x80', '\xff'});
    vector_case(std::vector<unsigned char>{255, 0, 128, 255});
    vector_case(std::vector<bool>{});
    vector_case(std::vector<bool>{false});
    vector_case(std::vector<bool>{true});
    vector_case(std::vector<bool>{false, true});
    vector_case(std::vector<bool>{true, false});
    vector_case(std::vector<bool>{false, false});
    vector_case(std::vector<bool>{true, true});
    vector_case(std::vector<bool>{true, false, true, false, true});
    vector_case(std::vector<std::int64_t>{INT64_MIN, INT64_MAX, -1, INT64_MIN, 0});
    vector_case(std::vector<std::int64_t>{INT64_MIN, INT64_MAX, -1, 0});
    vector_case(std::vector<std::uint64_t>{UINT64_MAX, 0, UINT64_MAX - 1, 0});
    vector_case(std::vector<std::uint64_t>{UINT64_MAX, 0, UINT64_MAX - 1});
    vector_case(std::vector<std::string>{"b", "a", "aa", "a", ""});
    vector_case(std::vector<std::string>{"b", "a", "aa", ""});
    vector_case(std::vector<double>{2.5, -3.0, 2.5, 0.0, -0.0});
    vector_case(std::vector<double>{2.5, -3.0, 0.0});
    std::vector<OnlyLess> ordered;
    for (int x : {2, 1, 2, 0, 1, 0}) ordered.emplace_back(x);
    check(build_suffix_array(ordered) == naive_sa(ordered));
    check(build_suffix_array<OnlyLess>(ordered) == naive_sa(ordered));
    std::vector<OnlyLess> distinct_ordered;
    for (int x : {2, -1, 3, 0}) distinct_ordered.emplace_back(x);
    check(build_suffix_array(distinct_ordered) == naive_sa(distinct_ordered));
    check(build_suffix_array<OnlyLess>(distinct_ordered) == naive_sa(distinct_ordered));
    generic_lcp_cases();
    check(build_lcp_array(std::string{}, {}) == Result{});
    check(build_lcp_array(std::vector<int>{}, {}) == Result{});
    check(SuffixArrayEqualRange(std::string_view("banana"), banana, std::string_view("ana")) == std::pair(1, 3));
    check(SuffixArrayEqualRange(std::string_view("banana"), banana, std::string_view{}) == std::pair(0, 6));
    for (std::size_t n : {static_cast<std::size_t>(std::numeric_limits<int>::max() - 1),
            static_cast<std::size_t>(std::numeric_limits<int>::max()),
            std::numeric_limits<std::size_t>::max()})
        rejects<std::length_error>([&] { (void)build_lcp_array(Huge{n}, {}); });
    rejects<std::length_error>([] { (void)build_suffix_array(std::vector<int>{}, -1); });
    rejects<std::length_error>([] { (void)build_suffix_array(std::vector<int>{}, std::numeric_limits<int>::max() - 1); });
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::out_of_range>([] { (void)build_suffix_array(std::vector<int>{-1}, 3); });
    rejects<std::out_of_range>([] { (void)build_suffix_array(std::vector<int>{4}, 3); });
    rejects<std::invalid_argument>([] { (void)build_lcp_array(std::string("a"), {}); });
    rejects<std::invalid_argument>([] { (void)build_lcp_array(std::string("aa"), {0, 0}); });
    rejects<std::invalid_argument>([] { (void)build_lcp_array(std::string("a"), {1}); });
#endif
    std::printf("suffix ACL API checks=%ju\n", static_cast<std::uintmax_t>(checks));
}
