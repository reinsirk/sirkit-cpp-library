#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 22d8f611d8955e3f59109d098ea84afdd03863ce20205afac761b6600b5591ef
// Verify: https://atcoder.jp/contests/abc411/tasks/abc411_g
// Submission: https://atcoder.jp/contests/abc411/submissions/81728810

// Library: Graph/Simple_Cycle_Counts.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（最大の頂点を固定する部分集合DP）: https://atcoder.jp/contests/abc411/editorial/13360
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/simple_cycle_counts.md
//
// API一覧
// simple_cycle_counts_by_length(n,edges,mod=998244353): 長さiの単純閉路数をmodで割った余りを添字iに格納した長さn+1のint列。
// 0<=n<=20、mod>0。頂点は0始まり。無向辺を入力順に区別し、自己ループは無視する。
// 始点と向きは区別しない。平行な2辺も1閉路。添字0と1は存在すれば0。
// mを辺数としてO(m+n^2 2^n+1)時間、O(n 2^n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SIMPLE_CYCLE_COUNTS_DEFINED
#define SIRKIT_SIMPLE_CYCLE_COUNTS_DEFINED

namespace detail
{
struct SimpleCycleCounter
{
    using Word = std::uint32_t;
    using Wide = std::uint64_t;
    static constexpr int kMax = 20;
    using Row = std::array<Word, kMax>;
    using Matrix = std::array<Row, kMax>;
    using Counts = std::array<Word, kMax + 1>;

    Word twice;
    Matrix weight{};
    Row neighbors{};
    Counts closed{};

    static constexpr Word bit(int i)
    {
        return Word{1} << i;
    }

    SimpleCycleCounter(int n, std::span<const std::pair<int, int>> edges, int mod)
        : twice(Word{2} * static_cast<Word>(mod))
    {
        if (n < 0 || n > kMax)
        {
            throw std::length_error("simple_cycle_counts_by_length: vertex count must be in [0,20]");
        }
        if (mod <= 0)
        {
            throw std::invalid_argument("simple_cycle_counts_by_length: nonpositive modulus");
        }
        // 同じ辺が続く入力でもカウンターへの書き込みを2本に分ける。
        using Frequencies = std::array<std::array<std::size_t, kMax>, kMax>;
        std::array<Frequencies, 2> count{};
        unsigned lane = 0;
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("simple_cycle_counts_by_length: invalid endpoint");
            }
#endif
            ++count[lane++ & 1][u][v];
        }
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < u; ++v)
            {
                const Word c = static_cast<Word>((count[0][v][u] + count[0][u][v] + count[1][v][u] + count[1][u][v]) % twice);
                // 長さ2の閉路には異なる2辺が必要。向き付きでは c(c-1) 通り。
                closed[2] = static_cast<Word>((closed[2] + Wide{c} * (c - 1)) % twice);
                if (c != 0 && c != static_cast<Word>(mod))
                {
                    weight[u][v] = weight[v][u] = c;
                    neighbors[u] |= bit(v);
                    neighbors[v] |= bit(u);
                }
            }
        }
        blocks(bit(n) - 1);
    }

    // 関節点の両側にはまたがれない。残りの連結成分ごとに関節点を残して分ける。
    void blocks(Word vertices)
    {
        while (std::popcount(vertices) >= 3)
        {
            bool split = false;
            for (auto cut = vertices; cut; cut &= cut - 1)
            {
                const int u = std::countr_zero(cut);
                const auto rest = vertices ^ bit(u);
                if (std::popcount(neighbors[u] & rest) < 2)
                {
                    vertices = rest;
                    split = true;
                    break;
                }
                Word seen = 0, queue = rest & (0U - rest);
                while (queue)
                {
                    const int v = std::countr_zero(queue);
                    seen |= bit(v);
                    queue = (queue | neighbors[v]) & rest & ~seen;
                }
                if (seen != rest)
                {
                    blocks(seen | bit(u));
                    vertices ^= seen;
                    split = true;
                    break;
                }
            }
            if (!split)
            {
                solve(vertices);
                return;
            }
        }
    }

    bool equivalent(int u, int v, Word vertices) const
    {
        for (auto left = vertices & ~(bit(u) | bit(v)); left; left &= left - 1)
        {
            const int w = std::countr_zero(left);
            if (weight[u][w] != weight[v][w])
            {
                return false;
            }
        }
        return true;
    }

    struct Block
    {
        Matrix w{};
        Row adj{}, choices{}, stride{};
        std::array<int, kMax> begin{}, end{};
        Word twins = 0, states = 0;

        // 同じ組では先頭から使っていく。mask の各組の末尾だけが終点候補になる。
        template <bool dense, bool large>
        void paths(Row *dp, int start, Word twice, Counts &closed) const
        {
            const auto all = bit(start) - 1;
            const Word rows = stride[start - 1];
            Word cursor = 0;
            std::vector<Word> live;
            if constexpr (!dense)
            {
                live.resize(states);
                for (auto next = adj[start] & all & ~(twins << 1); next; next &= next - 1)
                {
                    const int u = std::countr_zero(next);
                    live[stride[u]] = bit(u);
                }
            }
            Word mask = 0;
            for (Word i = 1; i < states; ++i)
            {
                if (++cursor == rows)
                {
                    cursor = 0;
                }
                // 混合基数の次の状態。最初の空き位置を埋めて下位の組を0個に戻す。
                if (twins)
                {
                    const int add = std::countr_one(mask);
                    mask = (mask | bit(add)) & ~(bit(begin[add]) - 1);
                }
                else
                {
                    mask = i;
                }
                Word ends;
                if constexpr (dense)
                {
                    ends = mask ^ ((mask >> 1) & twins);
                }
                else
                {
                    ends = live[i];
                    if (!ends)
                    {
                        continue;
                    }
                }
                Wide sum = 0;
                Word links = 0;
                Row current{};
                for (; ends; ends &= ends - 1)
                {
                    const int u = std::countr_zero(ends);
                    const auto prior = i - stride[u];
                    Wide ways = w[start][u];
                    if (prior)
                    {
                        ways = 0;
                        const Word slot = (cursor < stride[u] ? cursor + rows : cursor) - stride[u];
                        const auto *previous = dp[slot].data();
                        if constexpr (dense)
                        {
                            for (int v = 0; v < kMax; ++v)
                            {
                                ways += Wide{previous[v]} * w[u][v];
                            }
                        }
                        else
                        {
                            for (auto from = live[prior] & adj[u]; from; from &= from - 1)
                            {
                                const int v = std::countr_zero(from);
                                ways += Wide{previous[v]} * w[u][v];
                                if constexpr (large)
                                {
                                    ways %= twice;
                                }
                            }
                        }
                    }
                    const auto value = static_cast<Word>(ways * choices[u] % twice);
                    current[u] = value;
                    if constexpr (!dense)
                    {
                        if (value)
                        {
                            links |= adj[u];
                        }
                    }
                    sum += Wide{value} * w[start][u];
                    if constexpr (large)
                    {
                        sum %= twice;
                    }
                }
                // 最古の参照先は i-rows なので、全て読み終えてから上書きする。
                dp[cursor] = current;
                if constexpr (!dense)
                {
                    if (adj[start] & all & ~mask)
                    {
                        for (auto next = (links & all & ~mask) & ~((twins & ~mask) << 1); next; next &= next - 1)
                        {
                            const int v = std::countr_zero(next);
                            live[i + stride[v]] |= bit(v);
                        }
                    }
                }
                const int length = std::popcount(mask) + 1;
                if (length >= 3)
                {
                    closed[length] = static_cast<Word>((closed[length] + sum) % twice);
                }
            }
        }

        // 各組の使用個数を1桁にまとめる。stride[i]は頂点iを加えたときの増分。
        void count(int n, Word largest, Word common, Word twice, Counts &closed)
        {
            std::unique_ptr<Row[]> dp;
            for (int start = n - 1; start >= 2; --start)
            {
                const Word all = bit(start) - 1;
                if (std::popcount(adj[start] & all) < 2)
                {
                    continue;
                }
                int arcs = 0;
                states = 1;
                for (int i = 0; i < start; ++i)
                {
                    arcs += std::popcount(adj[i] & all);
                    choices[i] = std::min(end[i], start) - i;
                    stride[i] = states;
                    if (choices[i] == 1)
                    {
                        states *= i + 2 - begin[i];
                    }
                }
                if (!dp)
                {
                    dp = std::make_unique_for_overwrite<Row[]>(stride[start - 1]);
                }
                // 20ビット以下の重みなら、20項の和をさらに20倍しても64ビットに収まる。
                if (largest >= bit(20))
                {
                    paths<false, true>(dp.get(), start, twice, closed);
                }
                else if (arcs * 2 > start * start && common == 1)
                {
                    paths<true, false>(dp.get(), start, twice, closed);
                }
                else
                {
                    paths<false, false>(dp.get(), start, twice, closed);
                }
            }
        }
    };

    void solve(Word vertices)
    {
        int n = 0;
        Block block;
        std::array<int, kMax> order{};
        for (auto rest = vertices; rest;)
        {
            const int first = n;
            const int u = std::countr_zero(rest);
            for (auto options = rest; options; options &= options - 1)
            {
                const int v = std::countr_zero(options);
                if (equivalent(u, v, vertices))
                {
                    order[n++] = v;
                    rest ^= bit(v);
                }
            }
            for (int i = first; i < n; ++i)
            {
                block.begin[i] = first;
                block.end[i] = n;
                if (i + 1 < n)
                {
                    block.twins |= bit(i);
                }
            }
        }
        Word largest = 0, common = twice / 2;
        for (int i = 0; i < n; ++i)
        {
            for (int j = 0; j < n; ++j)
            {
                if (auto value = weight[order[i]][order[j]])
                {
                    largest = std::max(largest, value);
                    if (common > 1)
                    {
                        common = std::gcd(common, value);
                    }
                    block.w[i][j] = value;
                    block.adj[i] |= bit(j);
                }
            }
        }

        block.count(n, largest, common, twice, closed);
    }
};
} // namespace detail

inline std::vector<int> simple_cycle_counts_by_length(
    int n, std::span<const std::pair<int, int>> edges, int mod = 998244353)
{
    detail::SimpleCycleCounter counter(n, edges, mod);
    std::vector<int> result(n + 1);
    for (int len = 2; len <= n; ++len)
    {
        result[len] = static_cast<int>(counter.closed[len] / 2);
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


#include <cstdint>
#include <numeric>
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
    constexpr int kMod = 998244353;
    const auto counts = sirkit::simple_cycle_counts_by_length(n, edges, kMod);
    verify_out << std::accumulate(counts.begin(), counts.end(), std::int64_t{0}) % kMod << '\n';
}
