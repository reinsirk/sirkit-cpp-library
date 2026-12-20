#include "../../../String/Pattern_Stamping.cpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <random>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
std::string binary_word(std::size_t n, unsigned bits)
{
    std::string result(n, 'A');
    for (std::size_t i = 0; i < n; ++i)
    {
        if (bits & (1U << i))
        {
            result[i] = 'B';
        }
    }
    return result;
}

std::unordered_set<std::string> forward_states(std::size_t n, std::string_view stamp)
{
    const std::string root(n, '#');
    std::unordered_set<std::string> seen{root};
    std::vector<std::string> states{root};
    for (std::size_t head = 0; head < states.size(); ++head)
    {
        const std::string state = states[head];
        for (std::size_t left = 0; left + stamp.size() <= n; ++left)
        {
            std::string next = state;
            next.replace(left, stamp.size(), stamp);
            if (seen.insert(next).second)
            {
                states.push_back(std::move(next));
            }
        }
    }
    return seen;
}

void verify(std::string_view target, std::string_view stamp, bool possible)
{
    const auto order = sirkit::pattern_stamping_order(target, stamp);
    assert(order.has_value() == possible);
    if (!order)
    {
        return;
    }
    assert(order->size() <= target.size());
    std::string built(target.size(), '\0');
    std::vector<bool> written(target.size());
    for (const auto left : *order)
    {
        assert(left <= target.size() && stamp.size() <= target.size() - left);
        built.replace(left, stamp.size(), stamp);
        for (std::size_t i = 0; i < stamp.size(); ++i)
        {
            written[left + i] = true;
        }
    }
    assert(built == target);
    assert(std::ranges::all_of(written, [](bool value) { return value; }));
}

// 消せる窓がなくなるまで全窓を調べる小入力用の参照実装。
bool can_erase(std::string_view target, std::string_view stamp)
{
    std::vector<bool> erased(target.size());
    bool changed;
    do
    {
        changed = false;
        for (std::size_t start = 0; start + stamp.size() <= target.size(); ++start)
        {
            std::size_t k = 0;
            while (k < stamp.size() && (erased[start + k] || target[start + k] == stamp[k]))
            {
                ++k;
            }
            if (k == stamp.size())
            {
                for (std::size_t i = start; i < start + k; ++i)
                {
                    changed |= !erased[i];
                    erased[i] = true;
                }
            }
        }
    } while (changed);
    return std::ranges::all_of(erased, [](bool value) { return value; });
}

void test_wide_stamps()
{
    const std::string stamp = "A" + std::string(30, 'B') + "C";
    verify(stamp + "BBBBBBBBB" + stamp, stamp, true);
    verify(stamp + "BBBBBBBBZ" + stamp, stamp, false);
    verify(stamp + std::string(stamp.size(), 'B') + stamp, stamp, false);
    verify(stamp + std::string(500, 'C'), stamp, true);
    verify(std::string(500, 'A') + stamp, stamp, true);

    // 多数の窓で末尾の1語が一致する。中の1文字で失敗を繰り返した後に完全一致。
    const std::string run(512, 'A');
    const std::string center = std::string(63, 'A') + "B" + std::string(64, 'A');
    verify(run + center, center, true);
    verify(run, center, false);
    verify("ABCD", "ABC", false);
    verify("ACBC", "ABC", false);

    std::mt19937 random(883271);
    for (int trial = 0; trial < 2000; ++trial)
    {
        const auto n = 10 + random() % 100;
        const auto m = 1 + random() % n;
        std::string text(n, '\0'), pattern(m, '\0');
        const unsigned alphabet = trial % 4 == 0 ? 256 : 2;
        for (char &c : pattern)
        {
            c = static_cast<char>(random() % alphabet);
        }
        for (std::size_t i = 0; i < n; i += m)
        {
            text.replace(std::min<std::size_t>(i, n - m), m, pattern);
        }
        for (int step = 0; step < 10; ++step)
        {
            text.replace(random() % (n - m + 1), m, pattern);
        }
        if (trial % 3 == 0)
        {
            text[random() % n] = static_cast<char>(random() % alphabet);
        }
        verify(text, pattern, can_erase(text, pattern));
    }
}
}

int main()
{
    test_wide_stamps();
    verify("", "", true);
    verify("", "A", true);
    verify("A", "", false);
    verify("A", "AA", false);
    verify("A", "A", true);
    verify("A", "B", false);
    verify("ABCBABC", "ABC", true);
    verify("ABBCABC", "ABC", false);
    verify("AAAAAA", "AAA", true);
    verify(std::string_view{"##\0", 3}, std::string_view{"#\0", 2}, true);
    verify(std::string_view{"\0#", 2}, std::string_view{"#\0", 2}, false);

    for (std::size_t n = 1; n <= 8; ++n)
    {
        for (std::size_t m = 1; m <= std::min(n, std::size_t{4}); ++m)
        {
            for (unsigned pattern = 0; pattern < (1U << m); ++pattern)
            {
                const auto stamp = binary_word(m, pattern);
                const auto reachable = forward_states(n, stamp);
                for (unsigned word = 0; word < (1U << n); ++word)
                {
                    const auto target = binary_word(n, word);
                    verify(target, stamp, reachable.contains(target));
                }
            }
        }
    }
}
