#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 9c46e43fd6a9ae88576c0311682ba4764cc3d99763db4dc366e8d6c83f3ccc0f
// Verify: https://atcoder.jp/contests/abc381/tasks/abc381_e
// Submission: https://atcoder.jp/contests/abc381/submissions/81561844

// Library: String/Balanced_Pivot_Subsequence.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（照会の用途）: https://atcoder.jp/contests/abc381/tasks/abc381_e
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/balanced_pivot_subsequence.md
//
// API一覧
// BalancedPivotSubsequenceIndex(text,left,middle,right): 3バイトを指定し、固定文字列をO(n+1)時間・領域で前処理。
// size(): 元の文字列のバイト数、O(1)。コピーは独立し、移動元は空になる。
// query(l,r): 半開区間[l,r)でleft^k,middle,right^kとなる最長部分列の中央位置とk。中央がなければnullopt。
// queryはO(1)時間。同点なら最小の中央位置を返す。指定3バイトが重なってもよい。
// BalancedPivotSubsequenceResultのpivotは元の0始まり位置、pairsは両側それぞれの個数。length(): 2*pairs+1、O(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_BALANCED_PIVOT_SUBSEQUENCE_DEFINED
#define SIRKIT_BALANCED_PIVOT_SUBSEQUENCE_DEFINED

struct BalancedPivotSubsequenceResult
{
    std::size_t pivot;
    std::size_t pairs;

    [[nodiscard]] std::size_t length() const noexcept
    {
        return pairs * 2 + 1;
    }
};

class BalancedPivotSubsequenceIndex
{
    struct Rank
    {
        std::uint64_t mask = 0;
        std::size_t count = 0;

        // この語の先頭より前の個数と、語の中で i より前の個数を足す。
        std::size_t before(std::size_t i) const noexcept
        {
            const auto prefix = (std::uint64_t{1} << (i % 64)) - 1;
            // 左右の文字が連続する区間では、popcount 命令がなくても長さをそのまま使える。
            const auto active = mask & prefix;
            return count + (active == prefix ? i % 64 : std::popcount(active));
        }
    };

    struct Block
    {
        Rank left, right;
        std::uint64_t middle = 0;
        std::size_t next = 0; // 次の語以降で最初の中央。なければ n_。
    };

    std::size_t n_ = 0;
    std::vector<Block> blocks_;
    std::vector<Rank> steps_;
    std::vector<std::size_t> pivots_;

    // 8 バイトのうち key に等しい位置を下位から 1 ビットずつ並べる。
    static std::uint64_t matches(std::uint64_t word, char key) noexcept
    {
        constexpr std::uint64_t ones = 0x0101010101010101ULL;
        constexpr auto low = ones * 127;
        const auto x = word ^ (ones * static_cast<unsigned char>(key));
        // 下位 7 ビットに 127 を足すと非零のときだけ最上位ビットが立つ。
        const auto high = ~(((x & low) + low) | x) & ~low;
        // 各バイトの 1 を積の最上位バイトの異なる位置に集める。
        return ((high >> 7) * 0x0102040810204080ULL) >> 56;
    }

    void build_masks(std::string_view text, char left, char middle, char right)
    {
        blocks_.resize(n_ / 64 + 1);
        std::size_t i = 0;
        if constexpr (std::endian::native == std::endian::little && sizeof(std::uint64_t) == 8)
        {
            for (; n_ - i >= 8; i += 8)
            {
                std::uint64_t word;
                std::memcpy(&word, text.data() + i, 8);
                auto &block = blocks_[i / 64];
                block.left.mask |= matches(word, left) << (i % 64);
                block.right.mask |= matches(word, right) << (i % 64);
                block.middle |= matches(word, middle) << (i % 64);
            }
        }
        for (; i < n_; ++i)
        {
            auto &block = blocks_[i / 64];
            block.left.mask |= std::uint64_t{text[i] == left} << (i % 64);
            block.right.mask |= std::uint64_t{text[i] == right} << (i % 64);
            block.middle |= std::uint64_t{text[i] == middle} << (i % 64);
        }
    }

    // 1 始まりの k 番目の左文字より後にある最初の中央を p(k) とする。
    // 右文字の接頭辞個数を R として、k + R(p(k)+1) - 1 に印を付ける。
    // 連続する 1〜64 個の k が同じ p に対応するときは一括で処理できる。
    void append(std::size_t p, int count)
    {
        const auto first = pivots_.size() + blocks_[(p + 1) / 64].right.before(p + 1);
        if (count == 1)
        {
            steps_[first / 64].mask |= std::uint64_t{1} << (first % 64);
            pivots_.push_back(p);
            return;
        }
        const auto end = first + count;
        const auto mask = ~std::uint64_t{0} >> (64 - count);
        steps_[first / 64].mask |= mask << (first % 64);
        if (first / 64 != end / 64)
        {
            steps_[end / 64].mask |= (std::uint64_t{1} << (end % 64)) - 1;
        }
        pivots_.resize(pivots_.size() + count, p);
    }

    void build_steps()
    {
        for (std::size_t i = 0; i < blocks_.size(); ++i)
        {
            const auto &block = blocks_[i];
            auto bits = block.left.mask;
            while (bits)
            {
                // 最初の左文字より後に残る中央。なければ次の語以降を使う。
                const auto middle = block.middle & ~(bits ^ (bits - 1));
                const auto p = middle ? i * 64 + std::countr_zero(middle) : block.next;
                if (p == n_)
                {
                    break;
                }
                // p より前の左文字はすべて p に対応する。middle が 0 なら語末まで。
                const auto group = bits & ((middle & -middle) - 1);
                append(p, std::popcount(group));
                bits ^= group;
            }
        }
        std::size_t count = 0;
        for (auto &step : steps_)
        {
            step.count = count;
            count += std::popcount(step.mask);
        }
    }

    void swap(BalancedPivotSubsequenceIndex &other) noexcept
    {
        std::swap(n_, other.n_);
        blocks_.swap(other.blocks_);
        steps_.swap(other.steps_);
        pivots_.swap(other.pivots_);
    }

public:
    BalancedPivotSubsequenceIndex(std::string_view text, char left, char middle, char right)
        : n_(text.size())
    {
        if (text.find(middle) == std::string_view::npos)
        {
            return;
        }
        build_masks(text, left, middle, right);
        std::size_t a = 0, b = 0;
        for (auto &block : blocks_)
        {
            block.left.count = a;
            block.right.count = b;
            a += std::popcount(block.left.mask);
            b += std::popcount(block.right.mask);
        }
        std::size_t next = n_;
        for (auto i = blocks_.size(); i-- > 0;)
        {
            blocks_[i].next = next;
            if (blocks_[i].middle)
            {
                next = i * 64 + std::countr_zero(blocks_[i].middle);
            }
        }
        // 左右が同じ文字でも、a 個の位置を確保できれば a + b は size_t に収まる。
        pivots_.reserve(a);
        steps_.resize((a + b) / 64 + 1);
        // 一方の文字がなければ、どの区間でも両側から 1 個以上は取れない。
        if (a && b)
        {
            build_steps();
        }
    }

    BalancedPivotSubsequenceIndex(const BalancedPivotSubsequenceIndex &) = default;

    BalancedPivotSubsequenceIndex(BalancedPivotSubsequenceIndex &&other) noexcept
    {
        swap(other);
    }

    BalancedPivotSubsequenceIndex &operator=(BalancedPivotSubsequenceIndex other) noexcept
    {
        swap(other);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return n_;
    }

#if defined(__GNUC__) && !defined(__clang__)
    // GCC 15 で結果を optional の配列に代入する場合を考慮し、インライン化を避ける。
    // nullopt の一時領域で異なる幅の書き込みと読み出しが続くと遅くなる。
    [[gnu::noinline]]
#endif
    [[nodiscard]] std::optional<BalancedPivotSubsequenceResult> query(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("BalancedPivotSubsequenceIndex: invalid range");
        }
#endif
        if (blocks_.empty())
        {
            return std::nullopt;
        }
        const auto &block = blocks_[left / 64];
        const auto bits = block.middle >> (left % 64);
        const auto first = bits ? left + std::countr_zero(bits) : block.next;
        if (first >= right)
        {
            return std::nullopt;
        }

        // k + R(p(k)+1) <= L(left) + R(right) の最大の k を、印の個数から得る。
        const auto count = block.left.before(left);
        const auto t = count + blocks_[right / 64].right.before(right);
        const auto k = steps_[t / 64].before(t);
        if (k > count)
        {
            return BalancedPivotSubsequenceResult{pivots_[k - 1], k - count};
        }
        return BalancedPivotSubsequenceResult{first, 0};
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


#include <cstddef>
#include <string>

int main()
{
    std::size_t n{}, queries{};
    std::string text;
    verify_in >> n >> queries >> text;
    const sirkit::BalancedPivotSubsequenceIndex index(text, '1', '/', '2');
    for (std::size_t i = 0; i < queries; ++i)
    {
        std::size_t left{}, right{};
        verify_in >> left >> right;
        const auto result = index.query(left - 1, right);
        verify_out << (result ? result->length() : 0) << '\n';
    }
}
