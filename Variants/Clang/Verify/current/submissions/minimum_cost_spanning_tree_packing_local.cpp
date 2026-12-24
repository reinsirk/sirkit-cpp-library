// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: ローカル入力例回帰

// Library: Graph/Minimum_Cost_Spanning_Tree_Packing.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Minimum_Cost_Spanning_Tree_Packing.cpp
// 参考（Roskind–Tarjan の全域木パッキング）: https://doi.org/10.1287/moor.10.4.701
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/minimum_cost_spanning_tree_packing.md
//
// API一覧
// SpanningTreePackingEdge{from,to,weight}: 0始まりの無向辺。重みは符号付き64ビット。
// minimum_cost_spanning_tree_packing(n,edges,k): 辺を共有しないk本の全域木の総費用を最小化する。
// SpanningTreePacking{cost,trees}: 最小費用と各木の入力辺番号列。多重辺・負の重み可。自己辺は使わない。
// 不可能ならnullopt。k=0なら費用0の空列。最小費用がint64_tの範囲外ならoverflow_error。
// 頂点数n、辺数m。O(1+m log(m+1)+(kn)^2)時間、O(1+m+kn)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_DEFINED
#define SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_DEFINED

struct SpanningTreePackingEdge
{
    int from;
    int to;
    std::int64_t weight;
};

struct SpanningTreePacking
{
    std::int64_t cost;
    std::vector<std::vector<std::size_t>> trees;
};

namespace detail
{
class TreePacking
{
    struct Components
    {
        std::vector<int> parents;

        explicit Components(int n) : parents(n, -1) {}

        // 問い合わせた点の深さを 1 以下に戻す。深さが増すのは小さい側での併合時だけ。
        int root(int x)
        {
            int r = parents[x];
            if (r < 0) return x;
            while (parents[r] >= 0) r = parents[r];
            parents[x] = r;
            return r;
        }

        bool connected(int x, int y) { return root(x) == root(y); }

        // 小さい成分の側が y になるよう、必要なら両端を入れ替える。
        void merge(int &x, int &y)
        {
            int a = root(x), b = root(y);
            if (a == b) return;
            if (parents[a] > parents[b])
            {
                std::swap(a, b);
                std::swap(x, y);
            }
            parents[a] += parents[b];
            parents[b] = a;
        }
    };

    struct Forest
    {
        struct Link
        {
            int parent = -1;
            std::size_t id = 0;
        };

        Components parts;
        std::vector<Link> up;
        std::vector<std::size_t> seen;

        explicit Forest(int n) : parts(n), up(n), seen(n, std::size_t(-1)) {}

        // y の親を x にし、取り除く辺の子 stop（省略時は根）まで親子を反転する。
        void attach(int x, int y, std::size_t id, int stop = -1)
        {
            for (;;)
            {
                const auto old = up[y];
                up[y] = {x, id};
                if (y == stop || old.parent < 0) return;
                x = y;
                y = old.parent;
                id = old.id;
            }
        }
    };

    struct Step
    {
        int from;
        int to;
        std::size_t id;
        std::size_t previous;
    };

    int k_;
    std::vector<Forest> forests_;
    Components tight_{0};
    std::vector<Step> queue_;

    void augment(int color, std::size_t i)
    {
        int x = queue_[i].from, y = queue_[i].to;
        forests_[color].parts.merge(x, y);
        // 最後の辺も探索の始点側からつなぐ。交換で外す辺の向きを保つため。
        int stop = -1;
        for (;;)
        {
            const auto &step = queue_[i];
            forests_[color].attach(step.from, step.to, step.id, stop);
            if (i == 0) return;
            stop = step.to;
            i = step.previous;
            color = color == 0 ? k_ - 1 : color - 1;
        }
    }

    template<bool Contract>
    bool exchange(int x, int y, std::size_t id)
    {
        const auto block = [&](int u) { return Contract ? tight_.root(u) : u; };
        queue_.clear();
        queue_.push_back({x, y, id, 0});
        std::size_t head = 0;
        int color = 0;
        const int origin = block(x);
        while (head < queue_.size())
        {
            auto &forest = forests_[color];
            if (forest.seen[origin] != id)
            {
                forest.attach(-1, x, 0);
                forest.seen[origin] = id;
            }
            const auto end = queue_.size();
            for (; head < end; ++head)
            {
                // 一方の端は訪問済み。もう一端から経路の未訪問部分だけをたどる。
                int v = queue_[head].to;
                const auto first = queue_.size();
                int part = block(v);
                while (forest.seen[part] != id)
                {
                    const auto [u, old_id] = forest.up[v];
                    if (u < 0)
                    {
                        augment(color, head);
                        return true;
                    }
                    const int parent = block(u);
                    // 全ての森が同じ頂点集合を内部だけでつなぐなら、そこを 1 頂点とみなす。
                    if (!Contract || part != parent)
                    {
                        queue_.push_back({u, v, old_id, head});
                        forest.seen[part] = id;
                    }
                    v = u;
                    part = parent;
                }
                // 次の森でも、親側の頂点を先に訪問する。
                std::reverse(queue_.begin() + first, queue_.end());
            }
            if (++color == k_) color = 0;
        }
        return false;
    }

public:
    TreePacking(int n, int k) : k_(k)
    {
        forests_.reserve(k);
        for (int i = 0; i < k; ++i) forests_.emplace_back(n);
    }

    bool insert(int x, int y, std::size_t id)
    {
        const bool contracted = !tight_.parents.empty();
        if (contracted && tight_.connected(x, y)) return false;
        // 森 i+1 の連結成分は森 i の連結成分に含まれる。直接入る最初の森を探す。
        int left = 0, right = k_;
        while (left < right)
        {
            const int mid = left + (right - left) / 2;
            if (forests_[mid].parts.connected(x, y)) left = mid + 1;
            else right = mid;
        }
        if (left < k_)
        {
            auto &forest = forests_[left];
            forest.parts.merge(x, y);
            forest.attach(x, y, id);
            return true;
        }
        if (k_ == 1) return false;
        if (contracted ? exchange<true>(x, y, id) : exchange<false>(x, y, id)) return true;
        if (!contracted) tight_.parents.assign(forests_.front().up.size(), -1);
        // 失敗したら到達集合は飽和している。以後は集合内の辺をまとめて除外できる。
        for (const auto &step : queue_)
        {
            int v = step.to;
            tight_.merge(x, v);
        }
        return false;
    }

    SpanningTreePacking result(std::int64_t cost) const
    {
        SpanningTreePacking answer{cost, {}};
        answer.trees.reserve(k_);
        for (const auto &forest : forests_)
        {
            auto &ids = answer.trees.emplace_back();
            ids.reserve(forest.up.size() - 1);
            for (const auto &link : forest.up)
            {
                if (link.parent >= 0) ids.push_back(link.id);
            }
        }
        return answer;
    }
};

// n >= 2、k >= 1、必要な辺数が入力辺数以下の場合を扱う。
inline std::optional<SpanningTreePacking> PackSpanningTrees(
    int n, std::span<const SpanningTreePackingEdge> edges, int k)
{
    const auto needed = static_cast<std::size_t>(k) * (n - 1);
    std::vector<std::size_t> ids;
    ids.reserve(edges.size());
    bool sorted = true;
    auto last = std::numeric_limits<std::int64_t>::min();
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const int u = edges[i].from, v = edges[i].to;
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("tree packing: endpoint");
#endif
        if (u != v) ids.push_back(i);
        sorted &= last <= edges[i].weight;
        last = edges[i].weight;
    }
    if (ids.size() < needed) return std::nullopt;
    const auto less = [&](std::size_t i, std::size_t j)
    {
        return edges[i].weight == edges[j].weight ? i < j : edges[i].weight < edges[j].weight;
    };
    if (!sorted) std::sort(ids.begin(), ids.end(), less);

    TreePacking packing(n, k);
    std::size_t selected = 0;
    for (const auto id : ids)
    {
        if (packing.insert(edges[id].from, edges[id].to, id))
        {
            ids[selected++] = id;
            if (selected == needed) break;
        }
    }
    if (selected < needed) return std::nullopt;

    // 途中和と逆符号を優先する。同符号を足すときは、残りもすべて同符号。
    std::int64_t cost = 0;
    std::size_t begin = 0;
    while (begin < selected)
    {
        const auto id = cost < 0 ? ids[--selected] : ids[begin++];
        const auto w = edges[id].weight;
        if (w < 0 ? cost < std::numeric_limits<std::int64_t>::min() - w
                  : cost > std::numeric_limits<std::int64_t>::max() - w)
        {
            throw std::overflow_error("tree packing: cost does not fit int64_t");
        }
        cost += w;
    }
    return packing.result(cost);
}
} // namespace detail

inline std::optional<SpanningTreePacking> minimum_cost_spanning_tree_packing(
    int n, std::span<const SpanningTreePackingEdge> edges, int k)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0 || k < 0) throw std::invalid_argument("tree packing: negative size");
#endif
    if (k == 0 || n == 1)
    {
        return SpanningTreePacking{0, std::vector<std::vector<std::size_t>>(k)};
    }
    if (n == 0 || static_cast<std::size_t>(k) > edges.size() / (n - 1)) return std::nullopt;
    return detail::PackSpanningTrees(n, edges, k);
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

#include <cstddef>
#include <vector>

int main()
{
    int n = 0, k = 0;
    std::size_t m = 0;
    verify_in >> n >> m >> k;
    std::vector<sirkit::SpanningTreePackingEdge> edges(m);
    for (auto &[u, v, weight] : edges)
    {
        verify_in >> u >> v >> weight;
    }
    if (!verify_in) return 1;
    if (const auto packing = sirkit::minimum_cost_spanning_tree_packing(n, edges, k))
    {
        verify_out << packing->cost << '\n';
    }
    else
    {
        verify_out << "Impossible\n";
    }
}
