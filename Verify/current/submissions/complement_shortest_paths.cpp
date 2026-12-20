#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: dfdee0e3fb94704fe5096090a2d9fd527c408c78603d49dfc98e1cfdbd25e21f
// Verify: https://atcoder.jp/contests/abc319/tasks/abc319_g
// Submission: https://atcoder.jp/contests/abc319/submissions/81520798

// Library: Graph/Complement_Shortest_Paths.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（距離ごとの経路数の集計）: https://atcoder.jp/contests/abc319/editorial/7121
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/complement_shortest_paths.md
//
// API一覧
// complement_bfs(n,edges,source=0,modulus=0): 無向補グラフで幅優先探索。頂点番号は[0,n)。
// edgesは元の無向辺。自己辺・平行辺は結果に影響しない。n=0ならsource=0として空の配列を返す。
// ComplementBfsResult{distance,parent,paths}: 辺数距離、1つの最短経路での直前の頂点、最短経路数。
// 到達不能の距離・直前頂点は-1。始点の直前頂点も-1。経路数はmodulusでの剰余、到達不能なら0。
// modulus=0なら経路数を数えずpathsは空。補辺を作らずO(n+m)時間・領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COMPLEMENT_SHORTEST_PATHS_DEFINED
#define SIRKIT_COMPLEMENT_SHORTEST_PATHS_DEFINED

struct ComplementBfsResult
{
    std::vector<int> distance;
    std::vector<int> parent;
    std::vector<std::uint64_t> paths;
};

inline ComplementBfsResult complement_bfs(int n, std::span<const std::pair<int, int>> edges,
                                          int source = 0, std::uint64_t modulus = 0)
{
    if (n < 0)
    {
        throw std::length_error("complement_bfs: negative vertex count");
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (source < 0 || source >= std::max(n, 1))
    {
        throw std::out_of_range("complement_bfs: source vertex");
    }
#endif
    std::vector<int> neighbor_of(n, -1);
    bool has_inner_edge = false;
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("complement_bfs: edge endpoint");
        }
#endif
        if (u == source)
        {
            neighbor_of[v] = source;
        }
        else if (v == source)
        {
            neighbor_of[u] = source;
        }
        else
        {
            has_inner_edge = true;
        }
    }
    if (n == 0)
    {
        return {};
    }
    ComplementBfsResult result{std::vector<int>(n, -1), std::vector<int>(n, -1), {}};
    result.distance[source] = 0;
    if (modulus != 0)
    {
        result.paths.resize(n);
        result.paths[source] = 1 % modulus;
    }

    // 距離1の頂点には始点から直接行く経路が1本だけある。
    std::vector<int> unseen, visited;
    visited.reserve(n);
    for (int v = 0; v < n; ++v)
    {
        if (v == source)
        {
            continue;
        }
        if (neighbor_of[v] == source)
        {
            unseen.push_back(v);
        }
        else
        {
            visited.push_back(v);
            result.parent[v] = source;
            result.distance[v] = 1;
            if (modulus != 0)
            {
                result.paths[v] = result.paths[source];
            }
        }
    }
    if (visited.empty() || unseen.empty())
    {
        return result;
    }

    // 始点に接続する辺しかなければ、残る頂点はすべて距離2。
    if (!has_inner_edge)
    {
        for (int v : unseen)
        {
            result.distance[v] = 2;
            result.parent[v] = visited.front();
            if (modulus != 0)
            {
                result.paths[v] = visited.size() % modulus;
            }
        }
        return result;
    }

    const auto size = static_cast<std::size_t>(n);
    const auto words = (size + 63) / 64;
    // 行列全体が辺数以下の語数に収まる場合だけビット列を使う。
    const bool dense = words <= edges.size() / size;
    std::vector<std::uint64_t> rows;
    std::vector<std::size_t> offset;
    std::vector<int> graph;
    if (dense)
    {
        rows.resize(size * words);
        for (const auto &[u, v] : edges)
        {
            const auto a = static_cast<unsigned>(u);
            const auto b = static_cast<unsigned>(v);
            rows[a * words + b / 64] |= std::uint64_t{1} << (b % 64);
            rows[b * words + a / 64] |= std::uint64_t{1} << (a % 64);
        }
    }
    else
    {
        offset.resize(size + 1);
        for (const auto &[u, v] : edges)
        {
            if (u != source && v != source)
            {
                ++offset[u];
                ++offset[v];
            }
        }
        std::partial_sum(offset.begin(), offset.end(), offset.begin());
        graph.resize(offset.back());
        for (const auto &[u, v] : edges)
        {
            if (u != source && v != source)
            {
                graph[--offset[u]] = v;
                graph[--offset[v]] = u;
            }
        }
    }
    const auto adjacent = [&](int u, unsigned v)
    {
        return (rows[u * words + v / 64] >> (v % 64)) & 1;
    };
    const auto first_layer = visited.size();
    for (std::size_t cursor = 0; cursor < visited.size() && !unseen.empty(); ++cursor)
    {
        const int u = visited[cursor];
        if (!dense)
        {
            for (auto i = offset[u]; i < offset[u + 1]; ++i)
            {
                neighbor_of[graph[i]] = u;
            }
        }
        std::size_t kept = 0;
        for (int v : unseen)
        {
            if (dense ? adjacent(u, v) : neighbor_of[v] == u)
            {
                unseen[kept++] = v;
            }
            else
            {
                result.distance[v] = result.distance[u] + 1;
                result.parent[v] = u;
                visited.push_back(v);
            }
        }
        unseen.resize(kept);
    }
    if (modulus <= 1 || first_layer == visited.size())
    {
        return result;
    }
    if (dense)
    {
        // 直前の層と補辺の共通部分だけを列挙する。距離1の経路数は一律1。
        std::vector<std::uint64_t> previous(words);
        std::size_t begin = 0;
        for (std::size_t i = first_layer; i < visited.size(); ++i)
        {
            const int u = visited[i];
            if (result.distance[u] != result.distance[visited[i - 1]])
            {
                std::fill(previous.begin(), previous.end(), 0);
                for (; begin < i; ++begin)
                {
                    const auto v = static_cast<unsigned>(visited[begin]);
                    previous[v / 64] |= std::uint64_t{1} << (v % 64);
                }
            }
            std::uint64_t count = 0;
            for (std::size_t j = 0; j < words; ++j)
            {
                auto parents = previous[j] & ~rows[u * words + j];
                if (result.distance[u] == 2)
                {
                    count += std::popcount(parents);
                    continue;
                }
                while (parents)
                {
                    const auto add = result.paths[j * 64 + std::countr_zero(parents)];
                    count = count >= modulus - add ? count - (modulus - add) : count + add;
                    parents &= parents - 1;
                }
            }
            result.paths[u] = count % modulus;
        }
        return result;
    }
    std::vector<std::uint64_t> layer_total(static_cast<std::size_t>(result.distance[visited.back()]) + 1);
    layer_total[1] = first_layer % modulus;
    std::fill(neighbor_of.begin(), neighbor_of.end(), -1);
    for (std::size_t cursor = first_layer; cursor < visited.size(); ++cursor)
    {
        const int u = visited[cursor];
        const int layer = result.distance[u];
        auto count = layer_total[layer - 1];
        for (auto i = offset[u]; i < offset[u + 1]; ++i)
        {
            const int v = graph[i];
            if (result.distance[v] == layer - 1 && neighbor_of[v] != u)
            {
                neighbor_of[v] = u;
                // 直前の層のうち、補グラフで辺のない頂点の経路数を引く。
                const auto invalid = result.paths[v];
                count = count >= invalid ? count - invalid : modulus - (invalid - count);
            }
        }
        result.paths[u] = count;
        auto &total = layer_total[layer];
        total = total >= modulus - count ? total - (modulus - count) : total + count;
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
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    const auto answer = sirkit::complement_bfs(n, edges, 0, 998244353);
    if (answer.distance.back() == -1)
    {
        verify_out << -1 << '\n';
    }
    else
    {
        verify_out << answer.paths.back() << '\n';
    }
}
