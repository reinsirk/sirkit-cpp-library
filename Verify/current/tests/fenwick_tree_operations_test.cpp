// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
#ifndef SIRKIT_FENWICK_TEST_SOURCE
#define SIRKIT_FENWICK_TEST_SOURCE "../../../DataStructure/Fenwick_Tree.cpp"
#endif
#include SIRKIT_FENWICK_TEST_SOURCE
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <utility>
#include <vector>

namespace {
std::uint64_t checks = 0;
void require(bool condition) { ++checks; if (!condition) std::abort(); }

// 順序も整数変換も要求しない、2成分の加法群。
struct Group {
    std::uint32_t first = 0, second = 0;
    Group& operator+=(const Group& x) { first += x.first; second += x.second; return *this; }
    Group& operator-=(const Group& x) { first -= x.first; second -= x.second; return *this; }
    friend Group operator+(Group a, const Group& b) { return a += b; }
    friend Group operator-(Group a, const Group& b) { return a -= b; }
    friend bool operator==(const Group&, const Group&) = default;
};

template<class T>
void check_intervals(fenwick_tree<T>& tree, const std::vector<T>& values) {
    require(tree.size() == values.size());
    require(tree.empty() == values.empty());
    require(tree.values() == values);
    T total{};
    for (std::size_t i = 0; i < values.size(); ++i) {
        require(tree.get(i) == values[i]);
        total += values[i];
        require(tree.sum(0, i + 1) == total);
    }
    require(tree.sum(0, 0) == T{});
    require(tree.sum(0, tree.size()) == total);
    for (std::size_t l = 0; l <= values.size(); ++l) {
        T expected{};
        for (std::size_t r = l; r <= values.size(); ++r) {
            require(tree.sum(l, r) == expected);
            if (r < values.size()) expected += values[r];
        }
    }
}

template<class T>
void check_operations(std::vector<T> values) {
    fenwick_tree<T> tree(values);
    check_intervals(tree, values);
    for (std::size_t i = 0; i < values.size(); ++i) {
        const T delta = values[values.size() - 1 - i];
        tree.add(i, delta); values[i] += delta;
        require(tree.get(i) == values[i]);
    }
    check_intervals(tree, values);
    for (std::size_t i = 0; i < values.size(); ++i) {
        const T replacement = values[values.size() - 1 - i];
        tree.set(i, replacement); values[i] = replacement;
    }
    check_intervals(tree, values);
    auto copy = tree;
    if (!values.empty()) copy.set(0, T{});
    require(tree.values() == values);
    copy = tree;
    auto moved = std::move(copy);
    require(copy.empty()); require(copy.sum(0, 0) == T{});
    check_intervals(moved, values);
    copy.reset(3); copy = std::move(moved);
    require(moved.empty()); require(copy.values() == values);
    copy = std::move(copy);
    require(copy.values() == values);
    moved.swap(copy);
    require(copy.empty()); require(moved.values() == values);
    moved.reset();
    check_intervals(moved, std::vector<T>(values.size()));
    moved.clear(); check_intervals(moved, std::vector<T>{});
    moved.reset(5); check_intervals(moved, std::vector<T>(5));
    moved.reset(0); check_intervals(moved, std::vector<T>{});
}

void check_signed_limits(const std::vector<std::int64_t>& values) {
    fenwick_tree<std::int64_t> tree(values);
    require(tree.values() == values);
    for (std::size_t i = 0; i < values.size(); ++i) require(tree.get(i) == values[i]);
#if defined(__SIZEOF_INT128__)
    // 参照計算だけ拡張整数を使用し、答えがint64_tに収まる区間を照合する。
    for (std::size_t l = 0; l <= values.size(); ++l) {
        __int128 expected = 0;
        for (std::size_t r = l; r <= values.size(); ++r) {
            if (expected >= std::numeric_limits<std::int64_t>::min()
                && expected <= std::numeric_limits<std::int64_t>::max())
                require(tree.sum(l, r) == static_cast<std::int64_t>(expected));
            if (r < values.size()) expected += values[r];
        }
    }
#endif
}

void check_bounds(const std::vector<std::int64_t>& values) {
    fenwick_tree<std::int64_t> tree(values);
    std::int64_t total = 0;
    for (auto value : values) total += value;
    for (std::int64_t target = -1; target <= total + 1; ++target) {
        std::size_t lower = values.size(), upper = values.size();
        std::int64_t prefix = 0;
        for (std::size_t i = 0; i < values.size(); ++i) {
            prefix += values[i];
            if (lower == values.size() && prefix >= target) lower = i;
            if (upper == values.size() && prefix > target) upper = i;
        }
        if (target <= 0) lower = 0;
        if (target < 0) upper = 0;
        require(tree.lower_bound(target) == lower);
        require(tree.upper_bound(target) == upper);
    }
}

// values() はコピー構築のみで要素を取り出せる。
struct CopyOnlySum {
    int value{};
    CopyOnlySum() = default;
    explicit CopyOnlySum(int x) : value(x) {}
    CopyOnlySum(const CopyOnlySum&) = default;
    CopyOnlySum& operator=(const CopyOnlySum&) = delete;
    CopyOnlySum& operator+=(const CopyOnlySum& x) { value += x.value; return *this; }
    CopyOnlySum& operator-=(const CopyOnlySum& x) { value -= x.value; return *this; }
    friend CopyOnlySum operator-(CopyOnlySum a, const CopyOnlySum& b) { return a -= b; }
};

// 512のスロット境界とパディング閾値の両側を検査する。
template<class T>
void check_layout(int size) {
    std::vector<T> values(static_cast<std::size_t>(size));
    const std::array positions{0, 510, 511, 512, 513, size - 2, size - 1};
    for (int position : positions) values[position] = 2;

    using Tree = fenwick_tree<T>;
    Tree tree(values);
    require(tree.size() == size && !tree.empty());
    require(tree.values() == values);
    require(tree.sum(0, size) == 2 * static_cast<T>(positions.size()));

    for (std::size_t i = 0; i < positions.size(); ++i) {
        const auto pos = positions[i];
        require(tree.get(pos) == 2);
        require(tree.lower_bound(2 * static_cast<T>(i) + 1) == pos);
        require(tree.upper_bound(2 * static_cast<T>(i)) == pos);
        tree.add(pos, 1);
        tree.set(pos, 2);
    }
    require(tree.lower_bound(tree.sum(0, size) + 1) == size);
    require(tree.upper_bound(tree.sum(0, size)) == size);
    require(tree.values() == values);

    Tree copy = tree;
    copy.add(0, 1);
    require(tree.get(0) == 2);
    require(copy.get(0) == 3);
    Tree copy_assigned(13);
    copy_assigned = tree;
    require(copy_assigned.values() == values);
    Tree moved(std::move(copy));
    require(copy.empty() && moved.size() == size && moved.get(0) == 3);
    Tree move_assigned(13);
    move_assigned = std::move(moved);
    require(moved.empty() && move_assigned.size() == size && move_assigned.get(0) == 3);

    Tree small(13);
    small.add(0, 9);
    tree.swap(small);
    require(tree.size() == 13 && tree.sum(0, 13) == 9);
    require(small.size() == size && small.values() == values);
    small.reset();
    require(small.size() == size && small.sum(0, size) == 0);
    small.add(size - 1, 1);
    small.clear();
    require(small.empty() && small.values().empty());
    small.reset(size);
    small.add(size - 1, 7);
    require(small.sum(0, size) == 7 && small.get(size - 1) == 7);
    small.reset(3);
    require(small.size() == 3 && small.sum(0, 3) == 0);
    tree.reset(size);
    require(tree.size() == size && tree.sum(0, size) == 0);
}
}

int main() {
    for (int size : {1048575, 1048576, 1048577}) {
        check_layout<std::uint64_t>(size);
        check_layout<std::int64_t>(size);
        check_layout<std::int32_t>(size);
    }
    std::vector<CopyOnlySum> copy_only{CopyOnlySum(3), CopyOnlySum(5)};
    const auto recovered = fenwick_tree<CopyOnlySum>(copy_only).values();
    require(recovered[0].value == 3 && recovered[1].value == 5);
    check_operations<std::uint32_t>({});
    check_operations<Group>({});
    for (std::size_t n = 1; n <= 79; ++n) {
        std::vector<std::uint32_t> integers(n);
        std::vector<Group> groups(n);
        for (std::size_t i = 0; i < n; ++i) {
            integers[i] = std::uint32_t{0xfffffff0U} + static_cast<std::uint32_t>(i * 17);
            groups[i] = {integers[i], static_cast<std::uint32_t>(i * 31 + 7)};
        }
        check_operations(integers); check_operations(groups);
        std::vector<std::int64_t> zeros(n), gaps(n);
        for (std::size_t i = 2; i < n; i += 7) gaps[i] = 3;
        check_bounds(zeros); check_bounds(gaps);
    }
    check_bounds({});
    const auto low = std::numeric_limits<std::int64_t>::min();
    const auto high = std::numeric_limits<std::int64_t>::max();
    check_signed_limits({low}); check_signed_limits({high});
    check_signed_limits({low, 0, high, 1});
    check_signed_limits({high, 0, -high, -1});
    const std::vector<std::int64_t> cancellation{0, 0, 0, 0, -high, 0, high, 0, -2};
    check_signed_limits(cancellation);
    require(fenwick_tree<std::int64_t>(cancellation).sum(7, 9) == -2);
#ifndef SKIP_RUNTIME_CHECKS
    bool rejected = false;
    try { fenwick_tree<std::int64_t> invalid(-1); }
    catch (const std::exception&) { rejected = true; }
    require(rejected);
    fenwick_tree<std::int64_t> retained(std::vector<std::int64_t>{1, 2, 3});
    rejected = false;
    try { retained.reset(-1); }
    catch (const std::exception&) { rejected = true; }
    require(rejected); require(retained.values() == std::vector<std::int64_t>({1, 2, 3}));
#endif
    std::printf("fenwick_tree supplemental checks=%ju\n", static_cast<std::uintmax_t>(checks));
}
