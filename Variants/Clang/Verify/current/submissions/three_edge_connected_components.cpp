#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/three_edge_connected_components

// Library: Graph/Three_Edge_Connected_Components.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Three_Edge_Connected_Components.cpp
// 参考（DFS木辺・後退辺と2辺カット）: https://doi.org/10.4230/LIPIcs.SEA.2021.20
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/three_edge_connected_components.md
//
// API一覧
// three_edge_connected_component_ids(n,edges): countと、頂点ごとの成分番号idsを返す。
// three_edge_connected_components(n,edges): 各成分の頂点列を返す。
// 元の無向グラフで任意の2辺を除いても互いに到達できる頂点をまとめる（除く辺は0～2本）。
// 頂点・成分番号は0始まり。多重辺を1本ずつ扱い、自己辺は無視する。空グラフの成分数は0。
// どちらも決定的なO((n+m) α(n+1))時間・O(n+m)領域。再帰を使わない。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_THREE_EDGE_CONNECTED_COMPONENTS_DEFINED
#define SIRKIT_THREE_EDGE_CONNECTED_COMPONENTS_DEFINED

struct ThreeEdgeComponentIds
{
    int count;
    std::vector<int> ids;
};

namespace detail
{
struct ThreeEdgeDfs
{
    std::vector<int> parent;
    std::vector<int> depth;
    std::vector<int> order;
    std::vector<std::ptrdiff_t> crossing;
    std::vector<int> highest;
};

// 処理済みの木辺を飛び越え、最初の未割り当ての祖先を求める。
class ThreeEdgeAncestors
{
    std::vector<int> links_;
    std::vector<int> top_;

    int root(int v)
    {
        while (links_[v] >= 0)
        {
            const int p = links_[v];
            if (links_[p] >= 0)
            {
                links_[v] = links_[p];
            }
            v = links_[v];
        }
        return v;
    }

public:
    explicit ThreeEdgeAncestors(int n) : links_(n, -1), top_(n)
    {
        std::iota(top_.begin(), top_.end(), 0);
    }

    int first(int v)
    {
        return top_[root(v)];
    }

    void erase(int v, int above)
    {
        int from = root(v), to = root(above);
        const int top = top_[to];
        if (links_[from] > links_[to])
        {
            std::swap(from, to);
        }
        links_[from] += links_[to];
        links_[to] = from;
        top_[from] = top;
    }
};

inline ThreeEdgeDfs three_edge_dfs(int n, std::span<const std::pair<int, int>> edges)
{
    // 入力順を保った隣接配列。再帰から戻る代わりに親と次の読取位置を使う。
    std::vector<std::size_t> begin(static_cast<std::size_t>(n) + 1);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("three_edge_connected_components: edge endpoint out of range");
        }
#endif
        if (u != v)
        {
            ++begin[u + 1];
            ++begin[v + 1];
        }
    }
    std::partial_sum(begin.begin(), begin.end(), begin.begin());
    std::vector<int> adjacent(begin.back());
    auto cursor = begin;
    for (const auto &[u, v] : edges)
    {
        if (u != v)
        {
            adjacent[cursor[u]++] = v;
            adjacent[cursor[v]++] = u;
        }
    }
    cursor = begin;

    constexpr int kUnseen = -2;
    ThreeEdgeDfs dfs{
        std::vector<int>(n, kUnseen), std::vector<int>(n), {}, std::vector<std::ptrdiff_t>(n), std::vector<int>(n, -1)};
    dfs.order.reserve(n);
    ThreeEdgeAncestors unassigned(n);
    for (int root = 0; root < n; ++root)
    {
        if (dfs.parent[root] != kUnseen)
        {
            continue;
        }
        dfs.parent[root] = -1;
        dfs.order.push_back(root);
        int v = root;
        while (v >= 0)
        {
            if (cursor[v] == begin[v + 1])
            {
                v = dfs.parent[v];
                continue;
            }
            const int to = adjacent[cursor[v]++];
            if (dfs.parent[to] == kUnseen)
            {
                dfs.parent[to] = v;
                dfs.depth[to] = dfs.depth[v] + 1;
                dfs.order.push_back(to);
                v = to;
            }
            else if (dfs.depth[to] > dfs.depth[v])
            {
                // 探索済みの子孫への辺だけが後退辺の上端。親子間の平行辺もここで数える。
                ++dfs.crossing[to];
                --dfs.crossing[v];
                // 子孫の探索が済んでいるので、深い上端から順に木辺を確定できる。
                for (int w = unassigned.first(to); dfs.depth[w] > dfs.depth[v]; w = unassigned.first(w))
                {
                    dfs.highest[w] = dfs.depth[v];
                    unassigned.erase(w, dfs.parent[w]);
                }
            }
        }
    }
    for (auto it = dfs.order.rbegin(); it != dfs.order.rend(); ++it)
    {
        const int v = *it;
        if (dfs.parent[v] >= 0)
        {
            dfs.crossing[dfs.parent[v]] += dfs.crossing[v];
        }
    }
    return dfs;
}

inline ThreeEdgeComponentIds three_edge_components_from_dfs(const ThreeEdgeDfs &dfs, std::size_t edge_count)
{
    const auto n = dfs.order.size();
    // 木辺をまたぐ後退辺の集合が等しいものを、根からの経路上でまとめる。
    // 2本以上の場合、群の最後の辺の下端だけが最初の辺の上端と同じ成分に戻る。
    std::vector<int> previous(n), last(edge_count + 1, -1), path;
    path.reserve(n);
    ThreeEdgeComponentIds result{0, std::vector<int>(n, -1)};
    auto &join = result.ids;
    for (const int v : dfs.order)
    {
        while (!path.empty() && path.back() != dfs.parent[v])
        {
            const int u = path.back();
            path.pop_back();
            if (dfs.crossing[u] >= 2)
            {
                last[dfs.crossing[u]] = previous[u];
            }
        }
        const auto size = dfs.crossing[v];
        if (size >= 2)
        {
            const int nearest = last[size];
            previous[v] = nearest;
            last[size] = v;
            if (nearest >= 0 && dfs.highest[v] < dfs.depth[nearest])
            {
                // 同じ群の途中では2辺カットを越えられない。接続先を末尾へ移す。
                join[v] = join[nearest];
                join[nearest] = -1;
            }
            else
            {
                join[v] = dfs.parent[v];
            }
        }
        path.push_back(v);
    }
    // 接続先は必ず祖先なので、DFSの行きがけ順にその場で成分番号へ置換できる。
    for (const int v : dfs.order)
    {
        join[v] = join[v] < 0 ? result.count++ : join[join[v]];
    }
    return result;
}
} // namespace detail

inline ThreeEdgeComponentIds three_edge_connected_component_ids(
    int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("three_edge_connected_components: negative vertex count");
    }
    const auto dfs = detail::three_edge_dfs(n, edges);
    return detail::three_edge_components_from_dfs(dfs, edges.size());
}

inline std::vector<std::vector<int>> three_edge_connected_components(
    int n, std::span<const std::pair<int, int>> edges)
{
    const auto [count, ids] = three_edge_connected_component_ids(n, edges);
    std::vector<std::vector<int>> result(count);
    for (int v = 0; v < n; ++v)
    {
        result[ids[v]].push_back(v);
    }
    return result;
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
    int n, m;
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
    }
    const auto groups = three_edge_connected_components(n, edges);
    verify_out << groups.size() << '\n';
    for (const auto &group : groups)
    {
        verify_out << group.size();
        for (int v : group)
        {
            verify_out << ' ' << v;
        }
        verify_out << '\n';
    }
}
