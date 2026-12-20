#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/prefix_substring_lcs

// Library: String/Prefix_Substring_LCS.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: String/Prefix_Substring_LCS.cpp
// 参考: A. Tiskin, Semi-local string comparison: Algorithmic techniques and applications
// (https://arxiv.org/abs/0707.3619) のseaweed法。コードは独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prefix_substring_lcs.md
//
// API一覧
// PrefixSubstringLCS(s, t): 文字列を前処理する。比較はバイト単位。空文字列も可。
// length(a, b, c): s[0,a)とt[b,c)の最長共通部分列の長さ。0始まり、空区間では0。
// 通常版で添字が範囲外、またはb>cならout_of_range。
// M=|s|、N=|t|が正なら、前処理O(MN log(N+1))時間・O(M(N/64+1) log(N+1))領域。
// 問い合わせはO(log(N+1)+1)。前処理の作業領域はO(N)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PREFIX_SUBSTRING_LCS_DEFINED
#define SIRKIT_PREFIX_SUBSTRING_LCS_DEFINED

class PrefixSubstringLCS
{
    using Index = std::size_t;
    static constexpr Index kWordBits = 64;

    struct RankBlock
    {
        std::uint64_t bits = 0;
        Index before = 0;
    };

    static Index Ones(const RankBlock *level, Index end)
    {
        const auto &block = level[end / kWordBits];
        const auto mask = (std::uint64_t{1} << (end % kWordBits)) - 1;
        return block.before + static_cast<Index>(std::popcount(block.bits & mask));
    }

public:
    PrefixSubstringLCS(std::string_view s, std::string_view t) : prefix_size_(s.size()), substring_size_(t.size())
    {
        if (s.empty() || t.empty())
        {
            return;
        }
        std::vector<Index> thresholds(t.size()), ordered(t.size()), next(t.size());
        std::iota(thresholds.begin(), thresholds.end(), Index{1});
        stride_ = t.size() / kWordBits + 2;
        bits_ = std::bit_width(t.size());
        rows_.reserve(s.size());

        for (const char symbol : s)
        {
            Index left = 0;
            for (Index j = 0; j < t.size(); ++j)
            {
                // 左端bごとの横方向DP差分は、しきい値がb以下なら1。
                // 一致マスは交換し、不一致マスは小さいしきい値を同行の次のマスへ渡す。
                if (symbol == t[j] || left > thresholds[j])
                {
                    std::swap(left, thresholds[j]);
                }
            }

            // 各行をウェーブレット行列に変換し、区間内のしきい値を数える。
            auto &levels = rows_.emplace_back();
            levels.reserve(bits_ * stride_);
            ordered = thresholds;
            for (auto bit = bits_; bit != 0; --bit)
            {
                Index ones = 0;
                // 各段の先頭に0の総数を置き、以降は64要素ごとに1の累積数を持つ。
                auto &header = levels.emplace_back();
                for (Index start = 0; start <= t.size(); start += kWordBits)
                {
                    std::uint64_t word = 0;
                    const auto width = std::min(kWordBits, t.size() - start);
                    for (Index i = 0; i < width; ++i)
                    {
                        word |= std::uint64_t((ordered[start + i] >> (bit - 1)) & 1) << i;
                    }
                    levels.push_back({word, ones});
                    ones += static_cast<Index>(std::popcount(word));
                }
                header.before = t.size() - ones;
                if (bit > 1)
                {
                    Index position[2] = {0, header.before};
                    for (const auto value : ordered)
                    {
                        next[position[(value >> (bit - 1)) & 1]++] = value;
                    }
                    ordered.swap(next);
                }
            }
        }
    }

    std::size_t length(std::size_t a, std::size_t b, std::size_t c) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (a > prefix_size_ || b > c || c > substring_size_)
        {
            throw std::out_of_range("PrefixSubstringLCS: invalid prefix or substring interval");
        }
#endif
        if (a == 0 || b == c)
        {
            return 0;
        }
        const auto *level = rows_[a - 1].data();
        const auto limit = b + 1;
        Index first = b, last = c, count = 0;
        // b+1 未満を数える。末尾の0だけが残れば、以降の段で答えは増えない。
        const auto stop = static_cast<Index>(std::countr_zero(limit));
        for (Index bit = bits_; bit > stop; --bit, level += stride_)
        {
            const auto first_one = Ones(level + 1, first), last_one = Ones(level + 1, last);
            const auto first_zero = first - first_one, last_zero = last - last_one;
            const bool one = ((limit >> (bit - 1)) & 1) != 0;
            count += one ? last_zero - first_zero : 0;
            first = one ? level->before + first_one : first_zero;
            last = one ? level->before + last_one : last_zero;
        }
        return count;
    }

private:
    [[maybe_unused]] std::size_t prefix_size_;
    [[maybe_unused]] std::size_t substring_size_;
    Index stride_ = 0, bits_ = 0;
    std::vector<std::vector<RankBlock>> rows_;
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
    std::size_t q{};
    std::string s, t;
    verify_in >> q >> s >> t;
    const sirkit::PrefixSubstringLCS lcs(s, t);
    while (q-- != 0)
    {
        std::size_t a{}, b{}, c{};
        verify_in >> a >> b >> c;
        verify_out << lcs.length(a, b, c) << '\n';
    }
}
