#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 528d6823a3bbc4c86ab7c3407ecee90e4bcd54c9bb2f7ede118fa9839f90a26a
// Verify: https://atcoder.jp/contests/abc041/tasks/abc041_d
// Submission: https://atcoder.jp/contests/abc041/submissions/81219577

// Library: Graph/Topological_Order_Counter.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（先後関係を満たす順序の数え上げ）: https://atcoder.jp/contests/abc041/tasks/abc041_d
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/topological_order_counter.md
//
// API一覧
// TopologicalOrderCounter(n,edges): 0≤n≤20 の有向グラフ。各辺は (先に置く頂点,後に置く頂点)。
//   頂点は0始まり。閉路があれば順序は0通り。前計算 O(n2^n+m+1) 時間、O(2^n+n) 領域。
// mは辺数。Sは各鎖の(頂点数+1)の積、Dは到達する状態数。O(n²+m+S+nD+1)時間・O(n+S)領域。
// サイズ0の順序は1通り。コピーは独立し、移動元は頂点数0に戻る。
// size()/count(): 頂点数/順序の総数。O(1)。個数は uint64_t の正確値。
// order_at(k): 辞書順で0始まりの第k番目の順序。範囲外はnullopt。O(n²)。
// prefix_range(prefix): prefixで始まる順序の辞書順順位を半開区間で返す。該当しなければnullopt。O(n²+1)。
// rank(order): 指定順序の辞書順順位。トポロジカル順序でなければnullopt。O(n²)。
// count_topological_orders_mod<Prime=998244353>(n,edges): 順序数を任意の32ビット素数で割った余り。
// 弱連結成分ごとに数える。順序が一意でない成分は頂点数20以下（成分の混ぜ方が法の倍数なら0）。
// 閉路は0、空グラフは1。sは一意でない各成分の頂点数。O((n+m)α(n+1)+Σs2^s)時間。
// 領域はO(n+m+max 2^s)。n>=Primeでも使える。多重辺は同じ先後制約として扱う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TOPOLOGICAL_ORDER_COUNTER_DEFINED
#define SIRKIT_TOPOLOGICAL_ORDER_COUNTER_DEFINED

class TopologicalOrderCounter
{
public:
    explicit TopologicalOrderCounter(int n, std::span<const std::pair<int, int>> edges)
        : n_(n)
    {
        if (n < 0 || n > kMaximumVertices)
        {
            throw std::length_error("TopologicalOrderCounter: vertex count must be between 0 and 20");
        }
        std::array<std::uint32_t, kMaximumVertices> prerequisites{};
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (!is_vertex(u) || !is_vertex(v))
            {
                throw std::out_of_range("TopologicalOrderCounter: invalid endpoint");
            }
#endif
            prerequisites[v] |= bit(u);
        }
        full_ = bit(n) - 1;
        // 冗長な辺を含んでも、同じ制約を持つ頂点をまとめられるよう推移閉包を取る。
        for (int k = 0; k < n; ++k)
        {
            for (int v = 0; v < n; ++v)
            {
                if (prerequisites[v] & bit(k))
                {
                    prerequisites[v] |= prerequisites[k];
                }
            }
        }
        std::array<std::uint32_t, kMaximumVertices> successors{};
        for (int v = 0; v < n; ++v)
        {
            if (prerequisites[v] & bit(v))
            {
                completions_.emplace_back();
                return;
            }
            for (auto p = prerequisites[v]; p; p &= p - 1)
            {
                successors[std::countr_zero(p)] |= bit(v);
            }
        }

        // 先行・後続の両方が等しい頂点は、個数を求めるときだけ番号順に選ぶ。
        auto canonical = prerequisites;
        std::array<std::uint32_t, kMaximumVertices> choices{}, chains{}, equivalent{};
        int chain_count = 0;
        for (auto rest = full_; rest;)
        {
            int u = std::countr_zero(rest);
            std::uint32_t twins = bit(u);
            for (auto left = rest & (rest - 1); left; left &= left - 1)
            {
                int v = std::countr_zero(left);
                if (prerequisites[u] == prerequisites[v] && successors[u] == successors[v])
                {
                    twins |= bit(v);
                }
            }
            for (auto left = twins; left; left &= left - 1)
            {
                int v = std::countr_zero(left);
                canonical[v] |= twins ^ left;
                equivalent[v] = twins;
                choices[v] = std::popcount(left);
            }
            // 各鎖では選んだ頂点が先頭に並ぶ。同じ組の全頂点は同じ鎖へ入れる。
            auto comparable = prerequisites[u] | successors[u];
            int c = 0;
            while (c < chain_count && (chains[c] & ~comparable) != 0)
            {
                ++c;
            }
            if (c == chain_count)
            {
                ++chain_count;
            }
            chains[c] |= twins;
            rest ^= twins;
        }
        // 鎖ごとの選択数を混合基数の1桁とする。長さ k の鎖には k+1 通りある。
        std::uint32_t states = 1;
        for (int c = 0; c < chain_count; ++c)
        {
            for (auto left = chains[c]; left; left &= left - 1)
            {
                stride_[std::countr_zero(left)] = states;
            }
            states *= 1 + std::popcount(chains[c]);
        }
        completions_.resize(states);
        completions_.back().ways = 1;
        // DAG の有効な接頭辞は必ず完成できるので、0を未計算の印にできる。
        const auto solve = [&](auto &&self, std::uint32_t mask, std::uint32_t index) -> std::uint64_t
        {
            auto &state = completions_[index];
            auto &ways = state.ways;
            if (ways != 0)
            {
                return ways;
            }
            for (auto rest = full_ ^ mask; rest; rest &= rest - 1)
            {
                const int v = std::countr_zero(rest);
                if ((canonical[v] & ~mask) == 0)
                {
                    state.ready |= equivalent[v];
                    ways += choices[v] * self(self, mask | bit(v), index + stride_[v]);
                }
            }
            return ways;
        };
        solve(solve, 0, 0);
    }

    TopologicalOrderCounter(const TopologicalOrderCounter &) = default;
    TopologicalOrderCounter(TopologicalOrderCounter &&other) noexcept
        : n_(std::exchange(other.n_, 0)), full_(std::exchange(other.full_, 0)),
          stride_(other.stride_), completions_(std::move(other.completions_))
    {
    }

    TopologicalOrderCounter &operator=(TopologicalOrderCounter other) noexcept
    {
        n_ = other.n_;
        full_ = other.full_;
        stride_ = other.stride_;
        completions_.swap(other.completions_);
        return *this;
    }

    int size() const noexcept
    {
        return n_;
    }

    std::uint64_t count() const noexcept
    {
        return n_ == 0 ? 1 : completions_[0].ways;
    }

    std::optional<std::vector<int>> order_at(std::uint64_t k) const
    {
        if (k >= count())
        {
            return std::nullopt;
        }
        std::vector<int> order(n_);
        if (count() == 1)
        {
            // 順序が一意なら全頂点が 1 本の鎖をなし、各段で候補は 1 個。
            for (int i = 0; i < n_; ++i)
            {
                order[i] = std::countr_zero(completions_[i].ready);
            }
            return order;
        }
        std::uint32_t mask = 0, index = 0;
        for (int &v : order)
        {
            auto left = completions_[index].ready & ~mask;
            // 候補を番号順に2個ずつ比較する。残り1個なら、そこに順位 k が必ず入る。
            const auto *base = completions_.data() + index;
            int u;
            for (;;)
            {
                u = std::countr_zero(left);
                left &= left - 1;
                if (!left)
                {
                    break;
                }
                auto w = base[stride_[u]].ways;
                if (k < w)
                {
                    break;
                }
                k -= w;
                u = std::countr_zero(left);
                w = base[stride_[u]].ways;
                if (k < w)
                {
                    break;
                }
                k -= w;
                left &= left - 1;
            }
            index += stride_[u];
            mask |= bit(u);
            v = u;
        }
        return order;
    }

    std::optional<std::pair<std::uint64_t, std::uint64_t>> prefix_range(std::span<const int> prefix) const
    {
        if (prefix.size() > static_cast<std::size_t>(n_) || count() == 0)
        {
            return std::nullopt;
        }
        std::uint32_t mask = 0, index = 0;
        std::uint64_t position = 0;
        for (int u : prefix)
        {
            const auto ready = completions_[index].ready & ~mask;
            if (!is_vertex(u) || !(ready & bit(u)))
            {
                return std::nullopt;
            }
            for (auto left = (bit(u) - 1) & ready; left; left &= left - 1)
            {
                position += completions_[index + stride_[std::countr_zero(left)]].ways;
            }
            mask |= bit(u);
            index += stride_[u];
        }
        return std::pair{position, position + (n_ == 0 ? 1 : completions_[index].ways)};
    }

    std::optional<std::uint64_t> rank(std::span<const int> order) const
    {
        if (order.size() != static_cast<std::size_t>(n_))
        {
            return std::nullopt;
        }
        auto r = prefix_range(order);
        if (!r)
        {
            return std::nullopt;
        }
        return r->first;
    }

private:
    static constexpr int kMaximumVertices = 20;

    static constexpr std::uint32_t bit(int vertex) noexcept
    {
        return std::uint32_t{1} << vertex;
    }

    bool is_vertex(int vertex) const noexcept
    {
        return 0 <= vertex && vertex < n_;
    }

    struct State
    {
        std::uint64_t ways = 0;
        // 同じ制約の全頂点を含める。照会では実際に使った頂点だけを除く。
        std::uint32_t ready = 0;
    };

    int n_;
    std::uint32_t full_ = 0;
    std::array<std::uint32_t, kMaximumVertices> stride_{};
    std::vector<State> completions_;
};

namespace detail
{
constexpr bool topological_order_prime(std::uint32_t value) noexcept
{
    if (value < 2)
    {
        return false;
    }
    for (std::uint32_t d = 2; d <= value / d; ++d)
    {
        if (value % d == 0)
        {
            return false;
        }
    }
    return true;
}

template <std::uint32_t Prime>
std::pair<std::uint32_t, std::uint64_t> topological_order_factorial(int n)
{
    std::uint32_t unit = 1;
    std::uint64_t exponent = 0;
    for (std::uint32_t i = 2; i <= static_cast<std::uint32_t>(n); ++i)
    {
        std::uint32_t factor = i;
        while (factor % Prime == 0)
        {
            factor /= Prime;
            ++exponent;
        }
        unit = std::uint64_t{unit} * factor % Prime;
    }
    return {unit, exponent};
}

template <std::uint32_t Prime>
std::uint32_t topological_order_inverse(std::uint32_t value)
{
    std::uint64_t power = value;
    std::uint64_t result = 1;
    for (std::uint32_t exponent = Prime - 2; exponent != 0; exponent >>= 1)
    {
        if (exponent & 1U)
        {
            result = result * power % Prime;
        }
        power = power * power % Prime;
    }
    return static_cast<std::uint32_t>(result);
}
} // namespace detail

template <std::uint32_t Prime = 998244353>
std::uint32_t count_topological_orders_mod(int n, std::span<const std::pair<int, int>> edges)
{
    static_assert(detail::topological_order_prime(Prime), "topological order modulus must be prime");
    if (n < 0)
    {
        throw std::length_error("count_topological_orders_mod: negative vertex count");
    }
    if (edges.empty())
    {
        if (static_cast<std::uint32_t>(n) >= Prime)
        {
            return 0;
        }
        return detail::topological_order_factorial<Prime>(n).first;
    }
    // 頂点数が少なく同じ制約が何度も現れるときは、後段で多重辺をたどるのを避ける。
    std::vector<std::pair<int, int>> distinct;
    if (n <= 20 && edges.size() > static_cast<std::size_t>(n * n))
    {
        std::array<std::uint32_t, 20> targets{};
        for (auto [u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("count_topological_orders_mod: invalid endpoint");
            }
#endif
            targets[u] |= std::uint32_t{1} << v;
        }
        for (int u = 0; u < n; ++u)
        {
            for (auto t = targets[u]; t; t &= t - 1)
            {
                distinct.emplace_back(u, std::countr_zero(t));
            }
        }
        edges = distinct;
    }
    std::vector<int> parent(n, -1);
    const auto find = [&](int u)
    {
        while (parent[u] >= 0)
        {
            const int p = parent[u];
            if (parent[p] >= 0)
            {
                parent[u] = parent[p];
            }
            u = p;
        }
        return u;
    };
    std::vector<std::size_t> offset(static_cast<std::size_t>(n) + 1);
    std::vector<std::size_t> indegree(n);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("count_topological_orders_mod: invalid endpoint");
        }
#endif
        ++offset[u];
        ++indegree[v];
        int a = find(u), b = find(v);
        if (a != b)
        {
            if (parent[a] > parent[b])
            {
                std::swap(a, b);
            }
            parent[a] += parent[b];
            parent[b] = a;
        }
    }

    std::size_t end = 0;
    for (auto &x : offset)
    {
        end += x;
        x = end;
    }
    std::vector<int> targets(edges.size());
    for (auto [u, v] : edges)
    {
        targets[--offset[u]] = v;
    }
    const auto outgoing = [&](int v)
    {
        return std::span<const int>(targets).subspan(offset[v], offset[v + 1] - offset[v]);
    };

    struct Component
    {
        int first = -1;
        int last = -1;
        int size = 0;
        bool unique = true;
    };
    std::vector<Component> components(n);
    std::vector<int> next(n, -1), local(n, -1), ready;
    ready.reserve(n);
    for (int u = 0; u < n; ++u)
    {
        if (indegree[u] == 0)
        {
            ready.push_back(u);
        }
    }
    for (std::size_t head = 0; head < ready.size(); ++head)
    {
        const int u = ready[head];
        auto &component = components[find(u)];
        // 取り出し前の local は最後に入次数を減らした頂点。成分内の直前の頂点と
        // 一致しなければ、順序を入れ替えることができる。
        component.unique &= local[u] == component.last;
        if (component.last < 0)
        {
            component.first = u;
        }
        else
        {
            next[component.last] = u;
        }
        component.last = u;
        local[u] = component.size++;
        for (int v : outgoing(u))
        {
            if (--indegree[v] == 0)
            {
                local[v] = u;
                ready.push_back(v);
            }
        }
    }
    if (ready.size() != static_cast<std::size_t>(n))
    {
        return 0;
    }

    const auto &first_component = components[find(0)];
    if (first_component.size == n)
    {
        if (first_component.unique)
        {
            return 1;
        }
        return static_cast<std::uint32_t>(TopologicalOrderCounter(n, edges).count() % Prime);
    }
    // n! / ∏ size! の素因数 Prime を除いてから、残った分母の逆元を取る。
    auto [numerator, exponent] = detail::topological_order_factorial<Prime>(n);
    std::uint64_t denominator = 1;
    for (const auto &component : components)
    {
        if (component.size <= 1)
        {
            continue;
        }
        const auto [unit, power] = detail::topological_order_factorial<Prime>(component.size);
        denominator = denominator * unit % Prime;
        exponent -= power;
    }
    if (exponent != 0)
    {
        return 0;
    }
    std::uint64_t ways = std::uint64_t{numerator} *
                         detail::topological_order_inverse<Prime>(static_cast<std::uint32_t>(denominator)) % Prime;
    std::vector<std::pair<int, int>> local_edges;
    for (const auto &component : components)
    {
        if (component.unique)
        {
            continue;
        }
        local_edges.clear();
        for (int v = component.first; v >= 0; v = next[v])
        {
            for (int w : outgoing(v))
            {
                local_edges.emplace_back(local[v], local[w]);
            }
        }
        const auto count = TopologicalOrderCounter(component.size, local_edges).count();
        ways = ways * (count % Prime) % Prime;
    }
    return static_cast<std::uint32_t>(ways);
}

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


#include <utility>
#include <vector>

int main()
{
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    const sirkit::TopologicalOrderCounter orders(n, edges);
    verify_out << orders.count() << '\n';
}
