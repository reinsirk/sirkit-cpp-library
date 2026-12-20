// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Rooted_Tree_Isomorphism.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rooted_tree_isomorphism.md
//
// API一覧
// rooted_subtree_classes(parent): 各頂点を根とする部分木を同型ごとに分類する。
// parent[v]は親の番号[0,n)または根を表す-1。森も指定可。兄弟順は無視する。
// RootedSubtreeClasses{count,class_id}: 分類数と各頂点の分類番号[0,count)。O(n)時間・O(n)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ROOTED_TREE_ISOMORPHISM_DEFINED
#define SIRKIT_ROOTED_TREE_ISOMORPHISM_DEFINED

struct RootedSubtreeClasses
{
    int count;
    std::vector<int> class_id;
};

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline int rooted_tree_vertex_count(std::size_t size)
{
    if (size > std::numeric_limits<int>::max())
    {
        throw std::length_error("rooted_subtree_classes: too many vertices");
    }
    return static_cast<int>(size);
}

// 同じ分類の頂点をまとめ、親のある頂点について分類番号順に visit(頂点, 親) を呼ぶ。
template <class F>
inline RootedSubtreeClasses classify_rooted_subtrees(std::span<const int> parent, F visit)
{
    const auto n = rooted_tree_vertex_count(parent.size());
    std::vector<int> remaining(n);
    for (int p : parent)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (p < -1 || p >= n)
        {
            throw std::out_of_range("rooted_subtree_classes: invalid parent");
        }
#endif
        if (p != -1)
        {
            ++remaining[p];
        }
    }

    // 未完成の頂点には、これまで受け取った子の分類列の接頭辞番号を付ける。
    // 同じ番号を足しても、そこで列が完成する場合と、続きがある場合を分ける。
    struct Transition
    {
        int prefix = 0;
        int terminal = 0;
    };
    // 新しい接頭辞は辺ごとに高々1個。空列を含めても n 個以内（空の森では空列だけ）。
    std::vector<Transition> step;
    step.reserve(n);
    step.emplace_back();
    std::vector<int> head;
    head.reserve(n);
    // 完成後は未処理の子の数が不要になるので、同じ分類の次の頂点を入れる。
    int leaves = -1;
    for (int i = 0; i < n; ++i)
    {
        if (remaining[i] == 0)
        {
            remaining[i] = leaves;
            leaves = i;
        }
    }
    if (leaves != -1)
    {
        head.push_back(leaves);
    }
    std::vector<int> label(n);
    [[maybe_unused]] int processed = 0;
    for (std::size_t group = 0; group < head.size(); ++group)
    {
        // 番号は増加順に割り当てる。この分類の処理開始より前の遷移先は
        // 別の分類を足した結果なので、今回の遷移先で上書きできる。
        const int first_prefix = static_cast<int>(step.size());
        const int first_terminal = static_cast<int>(head.size());
        for (int v = head[group]; v != -1; v = remaining[v])
        {
            ++processed;
            const int p = parent[v];
            if (p == -1)
            {
                continue;
            }
            visit(v, p);
            auto &edge = step[label[p]];
            if (--remaining[p] != 0)
            {
                if (edge.prefix < first_prefix)
                {
                    edge.prefix = static_cast<int>(step.size());
                    step.emplace_back();
                }
                label[p] = edge.prefix;
            }
            else
            {
                if (edge.terminal < first_terminal)
                {
                    edge.terminal = static_cast<int>(head.size());
                    head.push_back(-1);
                }
                label[p] = edge.terminal;
                remaining[p] = head[edge.terminal];
                head[edge.terminal] = p;
            }
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (processed != n)
    {
        throw std::invalid_argument("rooted_subtree_classes: parent cycle");
    }
#endif
    return {static_cast<int>(head.size()), std::move(label)};
}
} // namespace detail

inline RootedSubtreeClasses rooted_subtree_classes(std::span<const int> parent)
{
    return detail::classify_rooted_subtrees(parent, [](int, int) {});
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
