#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: d329dfae1c75d5e4ea227f227afe4438feaf90bce194d7ffb8737313896e9964
// Verify: https://atcoder.jp/contests/abc460/tasks/abc460_f
// Submission: https://atcoder.jp/contests/abc460/submissions/81741293

// Library: Graph/Dynamic_Weighted_Tree_Diameter.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（辺の重みを更新した後の直径）: https://hsin.hr/ceoi2019/zadaci/day1/diameter.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_weighted_tree_diameter.md
//
// API一覧
// DynamicDiameterEdge{from,to,weight}: 0始まりの無向辺。重みは非負のstd::int64_t。
// DynamicWeightedTreeDiameter(n,edges): n>=1 の木を構築。時間・領域ともにO(n)。
// size(): 頂点数。edge_weight(id): 入力順で0始まりの辺の重み。ともにO(1)。
// set_edge_weight(id,w): 辺の重みを非負のwに変更。O(log(n+1))。
// diameter(): DynamicDiameterResult{length,from,to}をO(1)で返す。直径0では両端が同じでもよい。
// 直径がint64_tを超えると取得時にoverflow_error。更新は続行できる。
// コピーは独立。ムーブ元は頂点数0となり、diameter()はlogic_error。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_WEIGHTED_TREE_DIAMETER_DEFINED
#define SIRKIT_DYNAMIC_WEIGHTED_TREE_DIAMETER_DEFINED

struct DynamicDiameterEdge
{
    int from, to;
    std::int64_t weight;
};
struct DynamicDiameterResult
{
    std::int64_t length;
    int from, to;
};

class DynamicWeightedTreeDiameter
{
    using Distance = std::uint64_t;
    static constexpr Distance kLimit = std::numeric_limits<std::int64_t>::max();
    // 区間の最小の高さを0とする。leftとrightは両端の高さ。
    // far_left,far_rightは各端から区間内の最遠点までの距離。
    struct Node
    {
        Distance left, right, high, far_left, far_right, best;
        int peak, from_left, from_right, from, to;
    };
    struct Edge
    {
        std::size_t down, up;
        int parent, child;
        std::int64_t weight;
    };
    int n_;
    std::vector<Edge> edges_;
    std::vector<std::vector<Node>> levels_;
    static Node Step(int from, int to, Distance left, Distance right, int peak) noexcept
    {
        const auto w = left + right;
        return {left, right, w, w, w, w, peak, to, from, from, to};
    }
    static Node Merge(const Node &a, const Node &b) noexcept
    {
        // 子区間の直径も親の下界。範囲を超えた区間ではbestだけを使う。
        if ((a.best | b.best) > kLimit)
        {
            Node large{};
            large.best = kLimit + 1;
            return large;
        }
        Node c = a.best >= b.best ? a : b;
        // 最低点が左区間にある場合と右区間にある場合。
        const auto rise_a = a.high - a.right;
        const auto rise_b = b.high - b.left;
        auto consider = [&](Distance value, int from, int to)
        {
            if (value > c.best)
            {
                c.best = value;
                c.from = from;
                c.to = to;
            }
        };
        consider(a.far_right + rise_b, a.from_right, b.peak);
        consider(b.far_left + rise_a, a.peak, b.from_left);
        if (c.best > kLimit)
        {
            return c;
        }

        const auto boundary = std::max(a.right, b.left);
        const auto shift_a = boundary - a.right;
        const auto shift_b = boundary - b.left;
        c.left = a.left + shift_a;
        c.right = b.right + shift_b;
        c.high = boundary + std::max(rise_a, rise_b);
        c.peak = rise_a >= rise_b ? a.peak : b.peak;
        // 反対側の最遠点への道が境界を通る場合と、手前で分かれる場合を比べる。
        c.far_left = a.far_left;
        c.from_left = a.from_left;
        c.far_right = b.far_right;
        c.from_right = b.from_right;
        auto extend = [](Distance &best, int &vertex, Distance span, Distance rise, int peak, Distance other, Distance added, Distance removed, int endpoint)
        {
            if (span + rise > best)
            {
                best = span + rise;
                vertex = peak;
            }
            // 引き算を比較の後に回す。比較の両辺は最大でも2*INT64_MAX。
            if (other + added > best + removed)
            {
                best = other + added - removed;
                vertex = endpoint;
            }
        };
        extend(c.far_left, c.from_left, a.left + a.right, rise_b, b.peak, b.far_left, a.left, a.right, b.from_left);
        extend(c.far_right, c.from_right, b.left + b.right, rise_a, a.peak, a.far_right, b.right, b.left, a.from_right);
        return c;
    }
    void WriteSteps(const Edge &e) noexcept
    {
        const auto w = static_cast<Distance>(e.weight);
        levels_[0][e.down] = Step(e.parent, e.child, 0, w, e.child);
        levels_[0][e.up] = Step(e.child, e.parent, w, 0, e.child);
    }
    void Pull(std::size_t level, std::size_t i) noexcept
    {
        const auto &row = levels_[level - 1];
        levels_[level][i] = 2 * i + 1 < row.size() ? Merge(row[2 * i], row[2 * i + 1]) : row[2 * i];
    }
    void CheckEdge(int id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(id) >= edges_.size())
        {
            throw std::out_of_range("DynamicWeightedTreeDiameter: edge");
        }
#else
        (void)id;
#endif
    }
    static void CheckWeight(std::int64_t w)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (w < 0)
        {
            throw std::invalid_argument("DynamicWeightedTreeDiameter: negative weight");
        }
#else
        (void)w;
#endif
    }

public:
    DynamicWeightedTreeDiameter(int n, const std::vector<DynamicDiameterEdge> &edges)
        : n_(n)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 1 || edges.size() != static_cast<std::size_t>(n - 1))
        {
            throw std::invalid_argument("DynamicWeightedTreeDiameter: size");
        }
#endif
        edges_.resize(edges.size());
        levels_.emplace_back(edges.size() * 2 + 1);
        levels_[0][0] = Node{};
        {
            struct Arc
            {
                int to, id;
            };
            std::vector<std::vector<Arc>> adj(n);
            for (int id = 0; id < n - 1; ++id)
            {
                const auto [u, v, w] = edges[id];
#ifndef SKIP_RUNTIME_CHECKS
                if (static_cast<unsigned>(u) >= static_cast<unsigned>(n) || static_cast<unsigned>(v) >= static_cast<unsigned>(n))
                {
                    throw std::out_of_range("DynamicWeightedTreeDiameter: vertex");
                }
#endif
                CheckWeight(w);
                adj[u].push_back({v, id});
                adj[v].push_back({u, id});
            }
            // 親辺だけを飛ばし、往路と復路の位置を辺ごとに保存する。
            std::vector<int> incoming(n, -1);
            std::size_t pos = 1;
            int v = 0;
            for (;;)
            {
                if (!adj[v].empty())
                {
                    const auto [u, id] = adj[v].back();
                    adj[v].pop_back();
                    if (id == incoming[v])
                    {
                        continue;
                    }
#ifndef SKIP_RUNTIME_CHECKS
                    if (u == 0 || incoming[u] != -1)
                    {
                        throw std::invalid_argument("DynamicWeightedTreeDiameter: cycle");
                    }
#endif
                    incoming[u] = id;
                    edges_[id] = {pos++, 0, v, u, edges[id].weight};
                    v = u;
                }
                else
                {
                    if (v == 0)
                    {
                        break;
                    }
                    auto &e = edges_[incoming[v]];
                    e.up = pos++;
                    WriteSteps(e);
                    v = e.parent;
                }
            }
#ifndef SKIP_RUNTIME_CHECKS
            if (pos != levels_[0].size())
            {
                throw std::invalid_argument("DynamicWeightedTreeDiameter: disconnected");
            }
#endif
        }
        while (levels_.back().size() > 1)
        {
            const auto width = (levels_.back().size() + 1) / 2;
            levels_.emplace_back(width);
            for (std::size_t i = 0; i < width; ++i)
            {
                Pull(levels_.size() - 1, i);
            }
        }
    }
    DynamicWeightedTreeDiameter(const DynamicWeightedTreeDiameter &) = default;
    DynamicWeightedTreeDiameter(DynamicWeightedTreeDiameter &&other) noexcept
        : n_(std::exchange(other.n_, 0)), edges_(std::move(other.edges_)), levels_(std::move(other.levels_))
    {
        other.edges_.clear();
    }
    DynamicWeightedTreeDiameter &operator=(DynamicWeightedTreeDiameter other) noexcept
    {
        std::swap(n_, other.n_);
        edges_.swap(other.edges_);
        levels_.swap(other.levels_);
        return *this;
    }
    [[nodiscard]] int size() const noexcept
    {
        return n_;
    }
    [[nodiscard]] std::int64_t edge_weight(int id) const
    {
        CheckEdge(id);
        return edges_[id].weight;
    }
    void set_edge_weight(int id, std::int64_t w)
    {
        CheckEdge(id);
        CheckWeight(w);
        auto &e = edges_[id];
        e.weight = w;
        WriteSteps(e);
        auto a = e.down, b = e.up;
        for (std::size_t level = 1; level < levels_.size(); ++level)
        {
            a /= 2;
            b /= 2;
            Pull(level, a);
            if (a != b)
            {
                Pull(level, b);
            }
        }
    }
    [[nodiscard]] DynamicDiameterResult diameter() const
    {
        if (n_ == 0)
        {
            throw std::logic_error("DynamicWeightedTreeDiameter: empty");
        }
        const auto &root = levels_.back()[0];
        if (root.best > kLimit)
        {
            throw std::overflow_error("DynamicWeightedTreeDiameter: diameter");
        }
        return {static_cast<std::int64_t>(root.best), root.from, root.to};
    }
};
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

#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<sirkit::DynamicDiameterEdge> edges;
    edges.reserve(2 * n - 1);
    for (int i = 0; i < n - 1; ++i)
    {
        int u{}, v{};
        verify_in >> u >> v;
        edges.push_back({u - 1, v - 1, 1});
    }
    // A path with at most one black leaf has length at most 2n-1.
    for (int v = 0; v < n; ++v)
    {
        edges.push_back({v, n + v, n});
    }
    sirkit::DynamicWeightedTreeDiameter tree(2 * n, edges);
    std::vector<unsigned char> black(n, 1);
    int q{};
    verify_in >> q;
    while (q-- > 0)
    {
        int v{};
        verify_in >> v;
        --v;
        black[v] ^= 1;
        tree.set_edge_weight(n - 1 + v, black[v] ? n : 0);
        verify_out << tree.diameter().length - 2 * n << '\n';
    }
}
