#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 15ee652654f933f263bceece78d96ab000edfba02f25d307fbb6f8e113affcbd
// Verify: https://atcoder.jp/contests/scpc2026-div1/tasks/scpc2026_div1_l
// Submission: https://atcoder.jp/contests/scpc2026-div1/submissions/81561796

// Library: Graph/Tree_Distance_Sums.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_distance_sums.md
//
// API一覧
// TreeDistanceSums: std::vectorを渡して要素型を推論できる。
// TreeDistanceSums<T>(n,edges,weights={},root=0): 0始まりの重み付き木。空のweightsは全頂点を0で初期化。
//   TreeDistanceSumEdge<T>{from,to,length=1}。d(u,v)は木のパスにある辺長の和。構築O(n)時間・領域。
// add(v,delta): 頂点重みW[v]にdeltaを加える。sum_at(v): Σ W[r]*d(r,v) を返す。
// sum_path(u,v): u..vの両端を含むすべての頂点xについてsum_at(x)の総和を返す。
//   更新と照会は最悪 O(log(n+1))時間。Tは加減乗算と整数からの変換を持つ環の値。
//   組み込み整数Tは型幅で周回。
//   根からの辺長に部分木重みを掛けた和を、重鎖ごとに集約する。
//   根からの経路に集約を重ねると、深さdの辺はdepth(x)-d+1回現れる。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_DISTANCE_SUMS_DEFINED
#define SIRKIT_TREE_DISTANCE_SUMS_DEFINED

template <typename T>
struct TreeDistanceSumEdge
{
    int from;
    int to;
    T length = T{1};
};

template <typename T = std::uint64_t>
class TreeDistanceSums
{
    using Number = std::conditional_t<std::is_integral_v<T>, std::uint64_t, T>;
    static_assert(!std::is_integral_v<T> || (sizeof(T) <= sizeof(std::uint64_t) && !std::is_same_v<T, bool>));

    struct Moments
    {
        Number weighted_length{}, weighted_depth{};

        void append(const Moments &other)
        {
            weighted_length = weighted_length + other.weighted_length;
            weighted_depth = weighted_depth + other.weighted_depth;
        }
    };

    struct Block
    {
        Number weight{};
        Moments moments;

        void append(const Block &other)
        {
            weight = weight + other.weight;
            moments.append(other.moments);
        }
    };

    struct Node
    {
        // head は重鎖の先頭、up はその親。previous / next は鎖内での照会 / 更新用。
        int head = -1, up = -1, depth = 0, previous = -1, next = -1;
        // 鎖の先頭に入る辺も含む辺長の累積和と、辺長×深さの累積和。
        Number length{}, depth_length{};
        // 根からの距離、その根経路上の総和、鎖全体の重み（先頭のみ）。
        Number origin{}, prefix{}, total{};
        Block block;

        Moments weighted(Number amount) const
        {
            return {amount * length, amount * depth_length};
        }
    };

    struct Branch
    {
        unsigned degree = 0;
        int edge = 0, parent = -1, heavy = -1, size = 1;
        Number weight{};
    };

    std::vector<Node> nodes_;
    std::vector<int> index_;
    Number total_weight_{}, weighted_origin_{};

    int index(int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(v) >= index_.size())
        {
            throw std::out_of_range("TreeDistanceSums: invalid vertex");
        }
#endif
        return index_[v];
    }

    // 根を残して葉を除く。残った接続辺の番号の XOR は、次数 1 のときその辺の番号。
    static std::vector<int> peel(int n, int root, std::span<const TreeDistanceSumEdge<T>> edges, std::span<const T> weights, std::vector<Branch> &tree)
    {
        for (int i = 0; i < n - 1; ++i)
        {
            for (auto v : {edges[i].from, edges[i].to})
            {
#ifndef SKIP_RUNTIME_CHECKS
                if (static_cast<std::size_t>(v) >= tree.size())
                {
                    throw std::out_of_range("TreeDistanceSums: invalid vertex");
                }
#endif
                ++tree[v].degree;
                tree[v].edge ^= i;
            }
        }
        std::vector<int> order;
        order.reserve(n);
        for (int i = 0; i < n; ++i)
        {
            if (!weights.empty())
            {
                tree[i].weight = static_cast<Number>(weights[i]);
            }
            if (i != root && tree[i].degree == 1)
            {
                order.push_back(i);
            }
        }
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const int v = order[i];
            auto &node = tree[v];
#ifndef SKIP_RUNTIME_CHECKS
            if (node.degree != 1)
            {
                throw std::invalid_argument("TreeDistanceSums: not a tree");
            }
#endif
            const auto &edge = edges[node.edge];
            const auto p = edge.from ^ edge.to ^ v;
            node.parent = p;
            auto &parent = tree[p];
            parent.size += node.size;
            parent.weight = parent.weight + node.weight;
            if (parent.heavy < 0 || tree[parent.heavy].size < node.size)
            {
                parent.heavy = v;
            }
            parent.edge ^= node.edge;
            if (--parent.degree == 1 && p != root)
            {
                order.push_back(p);
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (order.size() != edges.size())
        {
            throw std::invalid_argument("TreeDistanceSums: not a tree");
        }
#endif
        order.push_back(root);
        return order;
    }

    // 親を含む重鎖から順に、各鎖に連続した番号を割り当てる。
    void build_chains(int n, int root, std::span<const TreeDistanceSumEdge<T>> edges, const std::vector<Branch> &tree, const std::vector<int> &order, bool initialized)
    {
        total_weight_ = tree[root].weight;
        index_.resize(n);
        nodes_.reserve(n);
        std::vector<std::pair<int, int>> stack;
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const auto p = tree[*it].parent;
            if (p >= 0 && tree[p].heavy == *it)
            {
                continue;
            }
            const int head = static_cast<int>(nodes_.size());
            const int up = p >= 0 ? index_[p] : -1;
            stack.clear();
            for (int v = *it; v >= 0; v = tree[v].heavy)
            {
                const int id = static_cast<int>(nodes_.size());
                index_[v] = id;
                auto &node = nodes_.emplace_back();
                node.head = head;
                node.up = up;
                const auto &subtree = tree[v];
                if (id == head)
                {
                    node.total = subtree.weight;
                }
                if (subtree.parent >= 0)
                {
                    const auto &parent = nodes_[index_[subtree.parent]];
                    const auto length = static_cast<Number>(edges[subtree.edge].length);
                    node.depth = parent.depth + 1;
                    node.origin = parent.origin + length;
                    node.prefix = parent.prefix + node.origin;
                    node.length = length;
                    node.depth_length = length * static_cast<Number>(node.depth);
                    if (id != head)
                    {
                        node.length = node.length + parent.length;
                        node.depth_length = node.depth_length + parent.depth_length;
                    }
                }
                const auto below = subtree.heavy >= 0 ? tree[subtree.heavy].size : 0;
                // 自分と軽い子の部分木を合わせた重み。重い子の分は鎖の先で数える。
                if (initialized)
                {
                    const auto own = subtree.heavy >= 0 ? subtree.weight - tree[subtree.heavy].weight : subtree.weight;
                    node.block = {own, node.weighted(own)};
                    weighted_origin_ = weighted_origin_ + node.block.moments.weighted_length;
                }
                // 割り当てた整数区間 (below, size] に含まれる 2 の冪の倍数の最大指数 + 1。
                // 左右で最も近い、より優先度の高い頂点へそれぞれリンクする。
                const int priority = std::bit_width(static_cast<unsigned>(subtree.size ^ below));
                while (!stack.empty() && stack.back().first < priority)
                {
                    auto &left = nodes_[stack.back().second];
                    left.next = id;
                    if (initialized)
                    {
                        node.block.append(left.block);
                    }
                    stack.pop_back();
                }
                if (!stack.empty())
                {
                    node.previous = stack.back().second;
                }
                stack.emplace_back(priority, id);
            }
        }
    }

public:
    TreeDistanceSums(int n, std::span<const TreeDistanceSumEdge<T>> edges,
                     std::span<const T> weights = {}, int root = 0)
    {
        if (n < 0)
        {
            throw std::length_error("TreeDistanceSums: negative vertex count");
        }
        if (edges.size() != static_cast<std::size_t>(n == 0 ? 0 : n - 1) || (!weights.empty() && weights.size() != static_cast<std::size_t>(n)))
        {
            throw std::invalid_argument("TreeDistanceSums: inconsistent sizes");
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (root < 0 || root >= std::max(1, n))
        {
            throw std::out_of_range("TreeDistanceSums: invalid root");
        }
#endif
        if (n == 0)
        {
            return;
        }
        std::vector<Branch> tree(n);
        auto order = peel(n, root, edges, weights, tree);
        build_chains(n, root, edges, tree, order, !weights.empty());
    }

    void add(int v, const T &delta)
    {
        int i = index(v);
        const auto amount = static_cast<Number>(delta);
        total_weight_ = total_weight_ + amount;
        weighted_origin_ = weighted_origin_ + amount * nodes_[i].origin;
        // 根に入る辺はない。根の項は、鎖全体と先頭からの区間との差でも相殺される。
        while (i > 0)
        {
            const auto &node = nodes_[i];
            const Block update{amount, node.weighted(amount)};
            for (int j = i; j >= 0; j = nodes_[j].next)
            {
                nodes_[j].block.append(update);
            }
            auto &mass = nodes_[node.head].total;
            mass = mass + amount;
            i = node.up;
        }
    }

private:
    // id までの鎖に入る辺について、部分木重みを掛けた辺長と深さ付き辺長を求める。
    Moments local(int id) const
    {
        const auto &node = nodes_[id];
        if (node.head == id)
        {
            return node.weighted(node.total);
        }
        auto prefix = node.block;
        for (int j = node.previous; j >= 0; j = nodes_[j].previous)
        {
            prefix.append(nodes_[j].block);
        }
        // id より先の頂点の重みは、全て id までの累積値に掛ける。
        prefix.moments.append(node.weighted(nodes_[node.head].total - prefix.weight));
        return prefix.moments;
    }

    Moments origin_moments(int id) const
    {
        Moments result;
        for (int i = id; i > 0; i = nodes_[i].up)
        {
            result.append(local(i));
        }
        return result;
    }

    Number at(int i, const Moments &value) const
    {
        return total_weight_ * nodes_[i].origin + weighted_origin_ - value.weighted_length - value.weighted_length;
    }

    Number prefix(int id, const Moments &value) const
    {
        const auto count = static_cast<Number>(static_cast<std::uint64_t>(nodes_[id].depth) + 1);
        const auto lca_sum = count * value.weighted_length - value.weighted_depth;
        return total_weight_ * nodes_[id].prefix + weighted_origin_ * count - lca_sum - lca_sum;
    }

public:
    [[nodiscard]] T sum_at(int v)
    {
        const int id = index(v);
        return static_cast<T>(at(id, origin_moments(id)));
    }

    [[nodiscard]] T sum_path(int u, int v)
    {
        if (u == v)
        {
            return sum_at(u);
        }
        const int x = index(u), y = index(v);
        int a = x, b = y;
        Moments left, right;
        // 先頭番号が大きい方は他方の祖先ではない。共通の重鎖まで左右の和を別々に集める。
        while (nodes_[a].head != nodes_[b].head)
        {
            if (nodes_[a].head > nodes_[b].head)
            {
                left.append(local(a));
                a = nodes_[a].up;
            }
            else
            {
                right.append(local(b));
                b = nodes_[b].up;
            }
        }
        const auto mid = std::min(a, b);
        const auto common = origin_moments(nodes_[mid].up);
        const auto middle = local(mid);
        auto moment = common;
        moment.append(middle);
        left.append(common);
        right.append(common);
        left.append(a == mid ? middle : local(a));
        right.append(b == mid ? middle : local(b));
        const auto m = prefix(mid, moment);
        return static_cast<T>(prefix(x, left) + prefix(y, right) - m - m + at(mid, moment));
    }
};

template <class T, class Allocator>
TreeDistanceSums(int, const std::vector<TreeDistanceSumEdge<T>, Allocator> &,
                 std::span<const std::type_identity_t<T>> = {}, int = 0)
    -> TreeDistanceSums<T>;

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif

// Verify support: Verify/current/common/matrix_field.hpp
// SPDX-License-Identifier: CC0-1.0
#include <cstdint>
#include <stdexcept>
#ifndef SIRKIT_VERIFY_MATRIX_FIELD_DEFINED
#define SIRKIT_VERIFY_MATRIX_FIELD_DEFINED
struct VerifyMatrixField {
    static constexpr std::uint32_t modulus=998244353;
    std::uint32_t value=0;
    VerifyMatrixField()=default;
    VerifyMatrixField(std::uint64_t input):value(static_cast<std::uint32_t>(input%modulus)){}
    std::uint32_t get()const noexcept{return value;}
    VerifyMatrixField& operator+=(VerifyMatrixField b)noexcept{value+=b.value;if(value>=modulus)value-=modulus;return *this;}
    VerifyMatrixField& operator-=(VerifyMatrixField b)noexcept{value=value>=b.value?value-b.value:value+modulus-b.value;return *this;}
    VerifyMatrixField& operator*=(VerifyMatrixField b)noexcept{value=static_cast<std::uint32_t>(std::uint64_t{value}*b.value%modulus);return *this;}
    friend VerifyMatrixField operator+(VerifyMatrixField a,VerifyMatrixField b)noexcept{return a+=b;}
    friend VerifyMatrixField operator-(VerifyMatrixField a,VerifyMatrixField b)noexcept{return a-=b;}
    friend VerifyMatrixField operator*(VerifyMatrixField a,VerifyMatrixField b)noexcept{return a*=b;}
    friend bool operator==(VerifyMatrixField,VerifyMatrixField)=default;
    friend VerifyMatrixField operator/(VerifyMatrixField a,VerifyMatrixField b){
        if(b.value==0)throw std::domain_error("verification field: zero divisor");
        VerifyMatrixField inverse{1};std::uint32_t exponent=modulus-2;
        while(exponent){if(exponent&1)inverse*=b;b*=b;exponent>>=1;}return a*inverse;
    }
};
#endif


#include <cstdint>
#include <vector>

int main()
{
    int n{}, q{};
    verify_in >> n >> q;
    std::vector<sirkit::TreeDistanceSumEdge<VerifyMatrixField>> edges(n - 1);
    for (auto &edge : edges)
    {
        verify_in >> edge.from >> edge.to;
        --edge.from;
        --edge.to;
    }
    sirkit::TreeDistanceSums<VerifyMatrixField> distance(n, edges);
    for (int i = 0; i < q; ++i)
    {
        int kind{}, u{};
        verify_in >> kind >> u;
        --u;
        if (kind == 1)
        {
            std::uint64_t amount{};
            verify_in >> amount;
            distance.add(u, amount);
        }
        else
        {
            int v{};
            verify_in >> v;
            verify_out << distance.sum_path(u, v - 1).get() << '\n';
        }
    }
}
