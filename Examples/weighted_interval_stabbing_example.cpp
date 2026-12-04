#include "../Algorithm/Weighted_Interval_Stabbing.cpp"

#include <array>
#include <cassert>
#include <vector>

int main()
{
    const std::array<sirkit::StabbingInterval, 3> intervals{{
        {0, 3, 10},
        {1, 4, -10},
        {2, 5, 10},
    }};
    const auto result = sirkit::maximize_interval_stabbing_weight(5, intervals);
    assert(result.weight == 20);
    assert((result.points == std::vector<int>{0, 4}));

    const std::array<sirkit::StabbingInterval, 3> positive{{
        {0, 3, 4}, {1, 4, 9}, {4, 5, 6},
    }};
    const auto bounded = sirkit::maximize_bounded_interval_stabbing_weight(5, positive, 1);
    assert(bounded.weight == 13 && bounded.points.size() == 1);
}
