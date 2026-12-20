// SPDX-License-Identifier: CC0-1.0
#include "coefficients.hpp"
#include <cassert>
#include <limits>

int main()
{
    using sirkit_synthesized::weighted_evaluate;
#if defined(TEST_integer)
    assert(weighted_evaluate("") == 2);
    assert(weighted_evaluate("bbb") == -7);
#elif defined(TEST_acl)
    assert(weighted_evaluate("bbb") == 998244346);
#elif defined(TEST_fraction)
    assert(weighted_evaluate("aa") == sirkit::Fraction(-1, 12));
#elif defined(TEST_limit)
    assert(weighted_evaluate("") == std::numeric_limits<std::int64_t>::min());
    try
    {
        (void)weighted_evaluate("a");
        return 1;
    }
    catch (const std::overflow_error &) {}
#else
#error Missing coefficient test
#endif
}
