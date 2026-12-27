// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace
{
struct Event
{
    int u, v, delta; // v < 0 なら頂点uへの加算
};

struct Period
{
    int begin, end;
    Event event;
};

sirkit::SegmentTreeDivideConquer<Event> read_timeline(int q, std::vector<int> &queries)
{
    std::vector<Period> periods;
    periods.reserve(q);
    {
        sirkit::HashMap<std::uint64_t, std::size_t> active(static_cast<std::size_t>(q) / 3);
        for (int i = 0; i < q; ++i)
        {
            int type = 0, u = 0;
            verify_in >> type >> u;
            // 答えを出す照会だけを時刻として数える。
            const int t = static_cast<int>(queries.size());
            if (type < 2)
            {
                int v = 0;
                verify_in >> v;
                const auto [a, b] = std::minmax(u, v);
                const auto key = (static_cast<std::uint64_t>(a) << 32) | static_cast<std::uint32_t>(b);
                if (type == 0)
                {
                    active[key] = periods.size();
                    periods.push_back({t, -1, {u, v, 0}});
                }
                else
                {
                    const auto it = active.find(key);
                    periods[it->second].end = t;
                    active.erase(it, false);
                }
            }
            else if (type == 2)
            {
                int delta = 0;
                verify_in >> delta;
                periods.push_back({t, -1, {u, -1, delta}});
            }
            else
            {
                queries.push_back(u);
            }
        }
    }
    sirkit::SegmentTreeDivideConquer<Event> timeline(static_cast<int>(queries.size()));
    timeline.reserve(periods.size());
    for (const auto &[begin, end, event] : periods)
    {
        timeline.add(begin, end < 0 ? timeline.time_count() : end, event);
    }
    return timeline;
}
}

int main()
{
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<std::int64_t> sum(n);
    for (auto &value : sum)
    {
        verify_in >> value;
    }
    std::vector<int> queries;
    const auto timeline = read_timeline(q, queries);
    sirkit::RollbackUnionFind components(n);
    components.reserve_history(n);
    std::vector<std::pair<int, std::int64_t>> history;
    history.reserve(timeline.size());

    auto snapshot = [&] { return std::pair{components.get_state(), history.size()}; };
    auto apply = [&](const Event &event)
    {
        int root = components.leader(event.u);
        auto value = sum[root] + event.delta;
        if (event.v >= 0)
        {
            const int other = components.leader(event.v);
            if (root == other)
            {
                return;
            }
            value += sum[other];
            components.unite(root, other);
            root = components.leader(root);
        }
        history.emplace_back(root, sum[root]);
        sum[root] = value;
    };
    auto rollback = [&](std::pair<int, std::size_t> saved)
    {
        components.rollback(saved.first);
        while (history.size() > saved.second)
        {
            const auto [root, old] = history.back();
            history.pop_back();
            sum[root] = old;
        }
    };
    auto answer = [&](int t) { verify_out << sum[components.leader(queries[t])] << '\n'; };
    timeline.run_with_rollback(snapshot, apply, rollback, answer);
}
