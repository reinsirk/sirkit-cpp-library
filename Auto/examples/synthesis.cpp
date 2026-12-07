// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/greedy.hpp>
#include <sirkit/synthesis/incremental.hpp>
#include <sirkit/synthesis/monoid.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

int main(int argc, char** argv)
{
    using namespace sirkit::synthesis;
    using Int = std::int64_t;

    const auto interval_oracle = [](std::span<const Int> values) {
        std::optional<Int> best;
        for (std::size_t start = 0; start < values.size(); ++start) {
            Int sum = 0;
            for (const auto value : values.subspan(start)) {
                sum += value;
                if (!best || sum > *best) best = sum;
            }
        }
        return best;
    };
    const std::vector<std::vector<Int>> intervals{{}, {-8, -2, -5}, {4, -1, 3, -8}};
    const std::vector<std::vector<Int>> interval_holdout{{-7, 3, 4, -2}};
    const auto rule = synthesize_interval_monoid(interval_oracle, intervals, interval_holdout);
    if (!rule) return 1;
    if (argc == 2 && std::string_view(argv[1]) == "--emit-monoid") {
        std::cout << emit_interval_monoid_cpp(rule->kind);
        return 0;
    }
    if (argc != 1) {
        std::cerr << "usage: auto_synthesis [--emit-monoid]\n";
        return 2;
    }
    const auto value = with_interval_monoid(rule->kind, [&]<class Monoid> {
        auto node = Monoid::e();
        for (const auto x : interval_holdout.front()) node = Monoid::op(node, Monoid::lift(x));
        return Monoid::extract(node);
    });
    if (!value || *value != 7) return 1;
    std::cout << "Maximum subarray sum: " << *value << '\n';

    using Field = PrimeField<998244353>;
    const auto sum = [](std::span<const Field> values) {
        Field result;
        for (const auto value : values) result += value;
        return result;
    };
    const std::vector<std::vector<Field>> batches{{}, {1}, {8}, {-5, 1}, {2, 3, 4}};
    const std::vector<std::vector<Field>> batch_holdout{{2, 4, 6}};
    const auto incremental = synthesize_incremental<Field>(batches, batch_holdout, sum);
    if (!incremental) return 1;
    IncrementalWindow<Field> window(incremental->model);
    for (const auto x : batch_holdout.front()) window.push_back(x);
    window.slide(8);
    const auto window_sum = window.value();
    if (!window_sum || *window_sum != Field(18)) return 1;
    std::cout << "Sliding sum: " << window_sum->value() << '\n';

    using Job = GreedyItem<2>;
    const auto completion_cost = [](std::span<const Job> jobs) {
        std::uint64_t elapsed = 0;
        std::uint64_t cost = 0;
        for (const auto& job : jobs) {
            elapsed += job[0];
            cost += elapsed * job[1];
        }
        return cost;
    };
    const std::array pairs{
        std::array{Job{1, 1}, Job{2, 10}},
        std::array{Job{2, 3}, Job{3, 4}},
        std::array{Job{2, 2}, Job{3, 4}},
    };
    const std::vector<std::vector<Job>> schedule_holdout{{{9, 2}, {2, 3}, {5, 7}}};
    const auto greedy = synthesize_greedy_order<2>(pairs, schedule_holdout, completion_cost);
    if (!greedy) return 1;
    auto jobs = schedule_holdout.front();
    std::sort(jobs.begin(), jobs.end(), greedy->order);
    std::cout << "Weighted completion time: " << completion_cost(jobs) << '\n';
}
