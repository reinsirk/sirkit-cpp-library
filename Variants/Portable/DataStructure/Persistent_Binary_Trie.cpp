// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Persistent_Binary_Trie.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/persistent_binary_trie.md
//
// API一覧
// PersistentBinaryTrie<T,MAX_LOG>(expected_updates=0): 空の多重集合。更新回数の見込みに応じて容量を確保する。
// Tはboolを除く符号なし整数。MAX_LOGは最高位ビット番号で既定値はTのビット数-1。B=MAX_LOG+1。
// Version{}: 空集合の版。各版は作成した木で使う。キー・マスクはBビット以内。
// size(version): 多重集合の要素数を返す。O(1)。count(version,key): キーの個数を返す。O(B)。
// insert(version,key): キーを1個追加した版を返す。元の版は保持する。償却O(B)時間・追加O(B)領域。
// erase(version,key): キーを1個除いた版を返す。存在しない場合nullopt。償却O(B)時間・追加O(B)領域。
// kth_xor(before,after,k,mask=0): 差分中でkey^maskが0始まりk番目の値。なければnullopt。O(B)。
// count_xor_less(before,after,bound,mask=0): 差分中でkey^mask<boundとなる要素数。O(B)。
// beforeはafterの部分多重集合。insertで作った接頭辞の版を使えば添字区間を照会できる。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PERSISTENT_BINARY_TRIE_DEFINED
#define SIRKIT_PERSISTENT_BINARY_TRIE_DEFINED

template <std::unsigned_integral T = std::uint32_t, int MAX_LOG = std::numeric_limits<T>::digits - 1>
    requires(!std::same_as<T, bool> && MAX_LOG >= 0 && MAX_LOG < std::numeric_limits<T>::digits)
class PersistentBinaryTrie
{
    using Index = std::uint32_t;
    static constexpr std::size_t kPathNodes = MAX_LOG + 2;

public:
    class Version
    {
        friend class PersistentBinaryTrie;

    public:
        Version() = default;

    private:
        Version(Index root, int top) : root_(root), top_(top)
        {
        }

        Index root_ = 0;
        // 32ビットを超えるキーでは、葉に収まらない上位ビットを常にたどる。
        int top_ = MAX_LOG >= 32 ? MAX_LOG : 0;
    };

    explicit PersistentBinaryTrie(std::size_t expected_updates = 0)
    {
        Prepare(expected_updates);
    }

    std::uint32_t size(Version version) const
    {
        CheckVersion(version);
        return Get(version.root_).count;
    }

    std::uint32_t count(Version version, T key) const
    {
        CheckVersion(version);
        CheckKey(key);
        if ((key >> version.top_) > 1)
        {
            return 0;
        }
        Index node = version.root_;
        for (int bit = version.top_; bit >= 0 && node != 0; --bit)
        {
            const auto &current = nodes_[node - 1];
            if (current.IsLeaf())
            {
                return current.children[0] == static_cast<Index>(key) ? current.count : 0;
            }
            node = current.children[Bit(key, bit)];
        }
        return Get(node).count;
    }

    Version insert(Version version, T key)
    {
        CheckVersion(version);
        CheckKey(key);
        Prepare(1);
        auto root = version.root_;
        int top = version.top_;
        if ((key >> top) > 1)
        {
            const int next = static_cast<int>(std::bit_width(static_cast<std::make_unsigned_t<T>>(key))) - 1;
            if (!Get(root).IsLeaf())
            {
                // 旧版の根を0側に置く。新しい最上位ビットまでの間だけ枝を補う。
                while (++top < next)
                {
                    root = Append({{root, 0}, Get(root).count});
                }
                const auto leaf = Insert(0, key, next - 1);
                return Version(Append({{root, leaf}, Get(root).count + 1}), next);
            }
            top = next;
        }
        return Version(Insert(root, key, top), top);
    }

    std::optional<Version> erase(Version version, T key)
    {
        CheckVersion(version);
        CheckKey(key);
        if ((key >> version.top_) > 1)
        {
            return std::nullopt;
        }
        const auto next = Erase(version.root_, key, version.top_);
        if (next == version.root_)
        {
            return std::nullopt;
        }
        return Version(next, version.top_);
    }

    std::optional<T> kth_xor(Version before, Version after, std::uint32_t k, T mask = 0) const
    {
        CheckInterval(before, after);
        CheckKey(mask);
        if (k >= Difference(before.root_, after.root_))
        {
            return std::nullopt;
        }

        Index left = Align(before, after.top_);
        Index right = after.root_;
        T result = 0;
        for (int bit = after.top_;; --bit)
        {
            const auto &r = nodes_[right - 1];
            if (r.IsLeaf())
            {
                return static_cast<T>((result | SingleKey(r)) ^ mask);
            }
            const auto side = Bit(mask, bit);
            const auto l = Children(left, bit, before.top_);
            const auto count_zero = l[side] == r.children[side] ? 0 : Difference(l[side], r.children[side]);
            auto direction = side;
            if (k >= count_zero)
            {
                k -= count_zero;
                direction ^= 1;
            }
            if constexpr (MAX_LOG >= 32)
            {
                result |= static_cast<T>(direction) << bit;
            }
            left = l[direction];
            right = r.children[direction];
        }
    }

    std::uint32_t count_xor_less(Version before, Version after, T bound, T mask = 0) const
    {
        CheckInterval(before, after);
        CheckKey(mask);
        Index left = Align(before, after.top_);
        Index right = after.root_;
        // 省いた上位ビットはすべて0なので、XOR後はマスクと一致する。
        if (((bound ^ mask) >> after.top_) > 1)
        {
            return bound > mask ? Difference(left, right) : 0;
        }
        std::uint32_t smaller = 0;
        for (int bit = after.top_; left != right; --bit)
        {
            if (Get(right).IsLeaf())
            {
                const auto value = Get(right).children[0] ^ static_cast<Index>(mask);
                return smaller + (value < static_cast<Index>(bound) ? Difference(left, right) : 0);
            }
            const auto &r = Get(right).children;
            const auto l = Children(left, bit, before.top_);
            const auto zero = Bit(mask, bit);
            const auto allows_zero = Bit(bound, bit);
            if (allows_zero)
            {
                smaller += Difference(l[zero], r[zero]);
            }
            const auto direction = zero ^ allows_zero;
            left = l[direction];
            right = r[direction];
        }
        return smaller;
    }

private:
    struct Node
    {
        std::array<Index, 2> children{};
        Index count{};

        // 内部節点の左右は互いに異なる。葉では両欄に同じキーの下位32ビットを置く。
        bool IsLeaf() const
        {
            return children[0] == children[1];
        }
    };

    static constexpr Node kEmpty{};
    std::vector<Node> nodes_;

    const Node &Get(Index id) const
    {
        return id == 0 ? kEmpty : nodes_[id - 1];
    }

    static std::size_t Bit(T key, int bit)
    {
        return (key >> bit) & T{1};
    }

    static bool Fits(T key)
    {
        return (key >> MAX_LOG) <= T{1};
    }

    void Prepare(std::size_t updates)
    {
        const auto limit = std::min<std::size_t>(std::numeric_limits<Index>::max(), nodes_.max_size());
        if (updates > (limit - nodes_.size()) / kPathNodes)
        {
            throw std::length_error("PersistentBinaryTrie: too many nodes");
        }
        const auto need = nodes_.size() + updates * kPathNodes;
        const auto capacity = nodes_.capacity();
        if (need > capacity)
        {
            const auto growth = std::min(capacity / 2, limit - capacity);
            nodes_.reserve(std::max(need, capacity + growth));
        }
    }

    static T SingleKey(const Node &node)
    {
        return static_cast<T>(node.children[0]);
    }

    // 実際に枝を作らず、版ごとに省略した上位の0と葉の残りのビットを復元する。
    std::array<Index, 2> Children(Index id, int bit, int top) const
    {
        const auto &node = Get(id);
        auto children = node.children;
        if (bit > top || node.IsLeaf())
        {
            children = {};
            const auto side = bit <= top && Bit(SingleKey(node), bit);
            children[side] = id;
        }
        return children;
    }

    // beforeはafterの部分多重集合。beforeだけが持つ上位の枝では全要素が0側にある。
    Index Align(Version before, int top) const
    {
        auto id = before.root_;
        for (int bit = before.top_; bit > top && !Get(id).IsLeaf(); --bit)
        {
            id = Get(id).children[0];
        }
        return id;
    }

    Index Append(const Node &node)
    {
        nodes_.push_back(node);
        return static_cast<Index>(nodes_.size());
    }

    Index Insert(Index id, T key, int bit)
    {
        Node copy = Get(id);
        ++copy.count;
        if (copy.IsLeaf())
        {
            const auto low = static_cast<Index>(key);
            if (bit < 32 && (id == 0 || copy.children[0] == low))
            {
                copy.children = {low, low};
                return Append(copy);
            }
            copy.children = Children(id, bit, MAX_LOG);
        }
        const auto side = Bit(key, bit);
        copy.children[side] = Insert(copy.children[side], key, bit - 1);
        return Append(copy);
    }

    Index Erase(Index id, T key, int bit)
    {
        if (id == 0)
        {
            return 0;
        }
        Node copy = nodes_[id - 1];
        if (copy.IsLeaf())
        {
            if (copy.children[0] != static_cast<Index>(key))
            {
                return id;
            }
            // 存在が確定してから確保する。再確保しても呼び出し元の節点は値で保持している。
            Prepare(1);
            return --copy.count == 0 ? 0 : Append(copy);
        }
        const auto side = Bit(key, bit);
        const auto old = copy.children[side];
        const auto child = Erase(old, key, bit - 1);
        if (child == old)
        {
            return id;
        }
        copy.children[side] = child;
        --copy.count;
        if (child == 0)
        {
            const auto sibling = copy.children[side ^ 1];
            if (sibling == 0 || (bit < 32 && Get(sibling).IsLeaf()))
            {
                return sibling;
            }
        }
        return Append(copy);
    }

    std::uint32_t Difference(Index before, Index after) const
    {
        return Get(after).count - Get(before).count;
    }

    void CheckVersion([[maybe_unused]] Version version) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (version.root_ > nodes_.size())
        {
            throw std::out_of_range("PersistentBinaryTrie: invalid version");
        }
#endif
    }

    static void CheckKey([[maybe_unused]] T key)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!Fits(key))
        {
            throw std::out_of_range("PersistentBinaryTrie: key exceeds MAX_LOG");
        }
#endif
    }

    void CheckInterval([[maybe_unused]] Version before, [[maybe_unused]] Version after) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (size(before) > size(after))
        {
            throw std::invalid_argument("PersistentBinaryTrie: before has more elements than after");
        }
#endif
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
