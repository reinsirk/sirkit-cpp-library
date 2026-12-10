// SPDX-License-Identifier: CC0-1.0
#include "interval_monoid.hpp"
#include "weighted_evaluate.hpp"

#include <cassert>

int main()
{
    assert(sirkit_synthesized::weighted_evaluate("aabbb") == 6);
    assert(sirkit_synthesized::weighted_evaluate("baa") == 0);

    namespace interval = sirkit_synthesized_interval;
    const auto left = interval::op(interval::lift(-7), interval::lift(3));
    const auto right = interval::op(interval::lift(4), interval::lift(-2));
    assert(interval::extract(interval::op(left, right)) == 7);
    assert(interval::extract(interval::op(interval::e(), interval::lift(-5))) == -5);
    assert(!interval::extract(interval::e()));
}
