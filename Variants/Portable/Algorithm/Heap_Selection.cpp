// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Heap_Selection.cpp
// 参考（Soft-Select）: https://arxiv.org/abs/1802.07041
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/heap_selection.md
//
// API一覧
// heap_select_k(root,k,children,less={}): ヒープ順の二分木から小さい順にk個を順不同で返す。
//   children(node,emit) は各子についてemit(child)を呼ぶ。根を含めてk個未満なら全件。
// heap_select_indices(heap,k,less={}): 0始まりの二分ヒープ配列から同じ選択を添字で返す。
//   子の取得、比較、コピーが定数時間なら両関数ともO(k+1)時間・領域。入力は変更しない。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HEAP_SELECTION_DEFINED
#define SIRKIT_HEAP_SELECTION_DEFINED

template<class T, class Children, class Less = std::less<>>
std::vector<T> heap_select_k(T root, std::size_t k, Children children, Less less = {})
{
    if (!k) return {};
    using Id = std::size_t;
    constexpr Id none = std::numeric_limits<Id>::max();
    constexpr int ranks = std::numeric_limits<Id>::digits;
    struct Node
    {
        Id first, last, key, left, right;
    };
    std::vector<T> items;
    std::vector<Id> next, pending;
    std::vector<Node> nodes;
    std::array<Id, ranks> roots;
    std::array<Id, ranks + 1> minimum;
    roots.fill(none);
    minimum.fill(none);

    // The root key bounds every item in its list from above.
    auto smaller = [&](Id x, Id y) {
        return less(items[nodes[x].key], items[nodes[y].key]);
    };
    auto refresh = [&](int rank) {
        for (int i = rank; i >= 0; --i)
        {
            const Id j = minimum[i + 1];
            minimum[i] = j;
            if (roots[i] != none && (j == none || smaller(roots[i], roots[j])))
                minimum[i] = i;
        }
    };

    // Pull two lists on every other level above rank 5. At rank 6 the
    // incoming lists are singletons: notify their owners exactly once.
    auto refill = [&](auto &self, Id x, int rank) -> void {
        Node &u = nodes[x];
        u.first = none;
        const int pulls = rank >= 6 && rank % 2 == 0 ? 2 : 1;
        for (int i = 0; i < pulls; ++i)
        {
            if (u.right != none && (u.left == none || smaller(u.right, u.left)))
                std::swap(u.left, u.right);
            if (u.left == none) break;
            Node &child = nodes[u.left];
            if (rank == 6) pending.push_back(child.first);
            if (u.first == none) u.first = child.first;
            else next[u.last] = child.first;
            u.last = child.last;
            u.key = child.key;
            self(self, u.left, rank - 1);
            if (child.first == none) u.left = none;
        }
    };

    auto insert = [&](T value) {
        const Id id = items.size();
        items.push_back(std::move(value));
        next.push_back(none);
        Id x = nodes.size();
        nodes.push_back({id, id, id, none, none});
        int rank = 0;
        while (roots[rank] != none)
        {
            nodes.push_back({none, none, none, roots[rank], x});
            x = nodes.size() - 1;
            roots[rank++] = none;
            refill(refill, x, rank);
        }
        roots[rank] = x;
        refresh(rank);
    };
    insert(std::move(root));
    for (Id i = 1; i < k && minimum[0] != none; ++i)
    {
        const int rank = static_cast<int>(minimum[0]);
        const Id x = roots[rank];
        auto &u = nodes[x];
        if (rank < 6) pending.push_back(u.first);
        u.first = next[u.first];
        if (u.first == none)
        {
            refill(refill, x, rank);
            if (u.first == none) roots[rank] = none;
            refresh(rank);
        }
        // Inserting a child may trigger more notifications. Copy the parent
        // before calling user code, since insert can reallocate items.
        while (!pending.empty())
        {
            const T parent = items[pending.back()];
            pending.pop_back();
#ifndef SKIP_RUNTIME_CHECKS
            int count = 0;
#endif
            children(parent, [&](T child) {
#ifndef SKIP_RUNTIME_CHECKS
                if (++count > 2 || less(child, parent))
                    throw std::invalid_argument("expected a heap-ordered binary tree");
#endif
                insert(std::move(child));
            });
        }
    }
    if (items.size() <= k) return items;

    // Median of medians keeps the final exact selection worst-case linear.
    auto select = [&](auto &self, auto begin, auto end, auto nth) -> void {
        while (end - begin > 24)
        {
            auto out = begin;
            for (auto group = begin; end - group >= 5; group += 5)
            {
                std::sort(group, group + 5, less);
                std::iter_swap(out++, group + 2);
            }
            const auto mid = begin + (out - begin) / 2;
            self(self, begin, out, mid);
            const T pivot = *mid;
            const auto lo = std::partition(begin, end, [&](const T &v) { return less(v, pivot); });
            const auto hi = std::partition(lo, end, [&](const T &v) { return !less(pivot, v); });
            if (nth < lo) end = lo;
            else if (nth >= hi) begin = hi;
            else return;
        }
        std::sort(begin, end, less);
    };
    select(select, items.begin(), items.end(), items.begin() + k);
    items.erase(items.begin() + k, items.end());
    return items;
}

template<class Range, class Less = std::less<>>
std::vector<std::size_t> heap_select_indices(const Range &heap, std::size_t k, Less less = {})
{
    const std::size_t n = heap.size();
    if (!n) return {};
    return heap_select_k(std::size_t{0}, k, [n](std::size_t i, auto emit) {
        if (i >= n / 2) return;
        emit(2 * i + 1);
        if (2 * i + 2 < n) emit(2 * i + 2);
    }, [&](std::size_t a, std::size_t b) { return less(heap[a], heap[b]); });
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
