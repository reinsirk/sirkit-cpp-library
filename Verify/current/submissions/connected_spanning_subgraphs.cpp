#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 21f62da7b8cab2b12630fe957659e8741cf321c3397fe50a5dcad477dc5e0eba
// Verify: https://atcoder.jp/contests/abc213/tasks/abc213_g
// Submission: https://atcoder.jp/contests/abc213/submissions/81729021

// Library: Graph/Connected_Spanning_Subgraphs.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（部分集合を指定した連結部分グラフの数え上げ）: https://atcoder.jp/contests/abc213/editorial/2392
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/connected_spanning_subgraphs.md
//
// API一覧
// ConnectedSpanningSubgraphs<Mod>(n, edges, weights = {}): 0..17 頂点の無向グラフ。Mod は 2 以上、既定値は 998244353。
// 頂点番号は 0 始まり。各辺は端点の組で、平行辺は区別し、自己辺も選べる。
// 各辺集合を選んだ辺の重みの積で数え、合計を Mod で割った余りを返す。weights が空なら各辺の重みは 1。
// all(mask): mask の頂点が誘導する部分グラフから辺を選ぶ総数。空集合では 1。
// connected(mask): 上のうち全頂点が連結になるものの総数。空集合では 0。
// component_distribution(v)[mask]: グラフ全体で辺を選び、v を含む連結成分の頂点集合が mask となる総数。
// 構築は O(m + 3^n) 時間・O(2^n) 領域。照会は先頭の 2 つが O(1)、分布は O(2^n)。
// 対応 CPU では AVX2 を利用する。SIRKIT_DISABLE_SIMD で標準 C++ のみを使う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_CONNECTED_SPANNING_SUBGRAPHS_DEFINED
#define SIRKIT_CONNECTED_SPANNING_SUBGRAPHS_DEFINED

template <std::uint32_t Mod = 998244353>
class ConnectedSpanningSubgraphs
{
    static_assert(Mod >= 2);
    static constexpr int kLimit = 17;
    using Word = std::uint32_t;
    using Wide = std::uint64_t;
    std::vector<Word> table_;

    [[nodiscard]] Word width() const
    {
        return static_cast<Word>(table_.size() / 2);
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    // rest の下位 4 個の立ったビットで 16 通りの部分集合を作る。
    // ほかのビットを固定したまま、添字 t と s ^ t の値を 8 組ずつ読む。
    [[gnu::target("avx2")]] static Word dense_sum_avx2(const Word *row, Word s, Word rest)
    {
        std::array<int, 4> bits;
        for (auto &bit : bits)
        {
            bit = 1 << std::countr_zero(rest);
            rest &= rest - 1;
        }
        const auto offsets = _mm256_setr_epi32(0, bits[0], bits[1], bits[1] + bits[0], bits[2], bits[2] + bits[0], bits[2] + bits[1], bits[2] + bits[1] + bits[0]);
        const auto fourth = _mm256_set1_epi32(bits[3]);
        const auto whole = _mm256_set1_epi32(static_cast<int>(s));
        const auto *data = reinterpret_cast<const int *>(row);
        Wide sum = 0;
        Word extra = rest;
        do
        {
            auto indices = _mm256_or_si256(offsets, _mm256_set1_epi32(static_cast<int>(extra)));
            auto acc = _mm256_setzero_si256();
            for (int i = 0; i < 2; ++i)
            {
                const auto a = _mm256_i32gather_epi32(data, indices, 4);
                const auto b = _mm256_i32gather_epi32(data, _mm256_xor_si256(indices, whole), 4);
                // 偶数番と奇数番を分けて 32 ビット同士の積を 64 ビットで求める。
                acc = _mm256_add_epi64(acc, _mm256_mul_epu32(a, b));
                acc = _mm256_add_epi64(acc, _mm256_mul_epu32(_mm256_srli_epi64(a, 32), _mm256_srli_epi64(b, 32)));
                indices = _mm256_or_si256(indices, fourth);
            }
            alignas(32) std::array<Wide, 4> parts;
            _mm256_store_si256(reinterpret_cast<__m256i *>(parts.data()), acc);
            sum = (sum + parts[0] + parts[1] + parts[2] + parts[3]) % Mod;
            extra = (extra - 1) & rest;
        } while (extra != rest);
        return static_cast<Word>(sum);
    }
#endif

    // 行のほとんどが非零なら、更新先ごとに部分集合を集め、剰余を取る回数を減らす。
    // 各集合の項数は 2 のべき。Mod <= 2^30 なら、前の余りに 16 項足しても 64 ビットに収まる。
    static void combine_dense(Word *row, Word top)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        const bool use_avx2 = __builtin_cpu_supports("avx2");
#endif
        for (Word bit = 1; bit < top; bit <<= 1)
        {
            for (Word s = 2 * bit - 1; s >= bit; --s)
            {
                const Word rest = s ^ bit;
                Word t = rest;
                Wide sum = 0;
                if (std::popcount(rest) < 4)
                {
                    do
                    {
                        sum += Wide{row[s ^ t]} * row[t];
                        t = (t - 1) & rest;
                    } while (t != rest);
                }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
                else if (use_avx2)
                {
                    sum = dense_sum_avx2(row, s, rest);
                }
#endif
                else
                {
                    do
                    {
                        for (int i = 0; i < 16; ++i)
                        {
                            sum += Wide{row[s ^ t]} * row[t];
                            t = (t - 1) & rest;
                        }
                        sum %= Mod;
                    } while (t != rest);
                }
                row[s] = static_cast<Word>(sum % Mod);
            }
        }
    }

public:
    ConnectedSpanningSubgraphs(int n, std::span<const std::pair<int, int>> edges, std::span<const std::uint32_t> weights = {})
    {
        if (n < 0 || n > kLimit)
        {
            throw std::length_error("ConnectedSpanningSubgraphs: vertex count");
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (!weights.empty() && edges.size() != weights.size())
        {
            throw std::invalid_argument("ConnectedSpanningSubgraphs: weight count");
        }
#endif
        std::array<std::array<Word, kLimit>, kLimit> factor;
        for (int v = 0; v < n; ++v)
        {
            std::fill_n(factor[v].begin(), v + 1, 1);
        }
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto [u, v] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("ConnectedSpanningSubgraphs: endpoint");
            }
#endif
            auto &value = factor[std::max(u, v)][std::min(u, v)];
            const Wide weight = weights.empty() ? 1 : weights[i];
            value = static_cast<Word>(value * (weight + 1) % Mod);
        }

        const Word limit = Word{1} << n;
        table_.resize(2 * limit);
        auto *all = table_.data();
        auto *connected = all + limit;
        all[0] = 1;
        for (int v = 0; v < n; ++v)
        {
            const Word top = Word{1} << v;
            const Word loop = factor[v][v];
            auto *row = connected + top;
            // 自己辺の選び方は連結性に関係なく掛かる。
            if (loop == 0)
            {
                continue;
            }
            Word neighbors = 0;
            // v と各集合の間の辺の選び方。まだ使わない連結性の表に一時的に置く。
            row[0] = 1;
            for (int i = 0; i < v; ++i)
            {
                const Word bit = Word{1} << i;
                if (factor[v][i] == 1)
                {
                    std::copy_n(row, bit, row + bit);
                    continue;
                }
                neighbors |= bit;
                for (Word s = 0; s < bit; ++s)
                {
                    row[bit + s] = static_cast<Word>(Wide{row[s]} * factor[v][i] % Mod);
                }
            }
            Word active = 0;
            // v に接続する一つの成分の重み。空の辺集合を除き、少なくとも 1 本選ぶ。
            for (Word s = 1; s < top; ++s)
            {
                all[top + s] = static_cast<Word>(Wide{all[s]} * row[s] % Mod * loop % Mod);
                const Word nonempty = row[s] == 0 ? Mod - 1 : row[s] - 1;
                row[s] = static_cast<Word>(Wide{connected[s]} * nonempty % Mod);
                active += row[s] != 0;
            }
            all[top] = row[0] = loop;
            // 接続先が高々 1 頂点なら成分も高々 1 個。自己辺の係数が 1 なら答えは確定済み。
            if (neighbors == 0 || (loop == 1 && std::has_single_bit(neighbors)))
            {
                continue;
            }
            // 集合数が十分に大きく、寄与のある集合が 15/16 を超える行だけまとめる。
            if constexpr (Mod <= (Word{1} << 30))
            {
                if (top >= 1024 && active * 16 > top * 15)
                {
                    combine_dense(row, top);
                    continue;
                }
            }
            // v を除いた後、残りの最大頂点を含む成分 t を固定する。
            // 同じ最大頂点の中では t を降順に処理し、寄与を真上位集合へ加える。
            for (Word bit = 1; bit < top; bit <<= 1)
            {
                for (Word t = 2 * bit - 1; t >= bit; --t)
                {
                    const Word gain = row[t];
                    if (gain == 0)
                    {
                        continue;
                    }
                    if (loop != 1)
                    {
                        row[t] = static_cast<Word>(Wide{gain} * loop % Mod);
                    }
                    const Word available = (2 * bit - 1) ^ t;
                    // 残りの頂点に接続できないときは、空集合以外の寄与がすべて 0。
                    if ((neighbors & available) == 0)
                    {
                        continue;
                    }
                    for (Word rest = available; rest; rest = (rest - 1) & available)
                    {
                        row[t + rest] = static_cast<Word>((row[t + rest] + Wide{gain} * row[rest]) % Mod);
                    }
                }
            }
        }
    }

    [[nodiscard]] std::uint32_t all(std::uint32_t mask) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (mask >= width())
        {
            throw std::out_of_range("ConnectedSpanningSubgraphs: vertex set");
        }
#endif
        return table_[mask];
    }

    [[nodiscard]] std::uint32_t connected(std::uint32_t mask) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (mask >= width())
        {
            throw std::out_of_range("ConnectedSpanningSubgraphs: vertex set");
        }
#endif
        return table_[width() + mask];
    }

    [[nodiscard]] std::vector<std::uint32_t> component_distribution(int vertex) const
    {
        const Word size = width();
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || vertex >= static_cast<int>(std::bit_width(size)) - 1)
        {
            throw std::out_of_range("ConnectedSpanningSubgraphs: vertex");
        }
#endif
        std::vector<Word> result(size);
        const Word bit = Word{1} << vertex;
        for (Word i = 0; i < size / 2; ++i)
        {
            // i の下位 vertex ビットの直上に 1 を挿入する。
            const Word mask = i + (i & ~(bit - 1)) + bit;
            result[mask] = static_cast<Word>(Wide{table_[size + mask]} * table_[(size - 1) ^ mask] % Mod);
        }
        return result;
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


#include <cstdint>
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

    constexpr std::uint32_t kMod = 998244353;
    const sirkit::ConnectedSpanningSubgraphs<kMod> subgraphs(n, edges);
    const auto count = subgraphs.component_distribution(0);
    for (int v = 1; v < n; ++v)
    {
        std::uint64_t answer = 0;
        for (int mask = 0; mask < (1 << n); ++mask)
        {
            if (mask & (1 << v))
            {
                answer += count[mask];
            }
        }
        verify_out << answer % kMod << '\n';
    }
}
