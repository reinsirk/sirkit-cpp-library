#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: c20bb7eb35870194dcb4569d0392f75f2be3d9383f48689d2e41830104318974
// Verify: https://judge.yosupo.jp/problem/intersection_of_f2_vector_spaces
// Submission: https://judge.yosupo.jp/submission/424953

// Library: Math/Xor_Basis_Intersection.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/xor_basis_intersection.md
//
// API一覧
// xor_basis_intersection(left, right): 64bit整数をGF(2)のベクトルとして、両方のXOR生成空間に共通する部分の基底を返す。
// 入力は生成元の列。0・重複・従属を許す。空間が{0}なら空の基底を返す。
// ビット幅W=64、入力の総数Nに対してO((N+1)W)時間、O(W)補助領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_XOR_BASIS_INTERSECTION_DEFINED
#define SIRKIT_XOR_BASIS_INTERSECTION_DEFINED

inline std::vector<std::uint64_t> xor_basis_intersection(std::span<const std::uint64_t> left,
                                                         std::span<const std::uint64_t> right)
{
    if (left.empty() || right.empty())
    {
        return {};
    }
    constexpr auto kWidth = std::numeric_limits<std::uint64_t>::digits;
    std::array<std::uint64_t, kWidth> rows{}, origins{};
    std::uint64_t occupied = 0;
    for (auto value : left)
    {
        while (value != 0)
        {
            const auto index = std::bit_width(value) - 1;
            auto &row = rows[index];
            if (row == 0)
            {
                row = value;
                occupied |= std::bit_floor(value);
                break;
            }
            value ^= row;
        }
    }

    std::array<std::uint64_t, kWidth> common{};
    // 下位から連続して支点がある部分では、左の行だけですべての値を作れる。
    const auto covered = occupied & ~(occupied + 1);
    std::uint64_t pivots = 0;
    const auto reduce = [&](std::uint64_t value, std::uint64_t from_right)
    {
        unsigned steps = 0;
        // value XOR from_right は左の空間に属する。行を足すときは右由来の値も一緒に足す。
        while (value > covered)
        {
            const auto index = std::bit_width(value) - 1;
            auto &row = rows[index];
            if (row == 0)
            {
                row = value;
                origins[index] = from_right;
                return steps;
            }
            ++steps;
            value ^= row;
            from_right ^= origins[index];
        }
        // 残りを左の行だけで消せるとき、from_rightは両空間に属する。重複を除いて独立にする。
        while (from_right != 0)
        {
            auto &pivot = common[std::bit_width(from_right) - 1];
            if (pivot == 0)
            {
                pivot = from_right;
                pivots |= std::bit_floor(from_right);
                break;
            }
            from_right ^= pivot;
        }
        return steps;
    };

    // 短い消去では一括処理の準備を避ける。切り替えは性能だけに影響する。
    std::array<std::uint64_t, kWidth> residual;
    bool previous_long = false;
    std::uint64_t previous = 0;
    while (!right.empty())
    {
        const auto next = right.front();
        right = right.subspan(1);
        // 既に取り込んだ生成元をもう一度加えても、右の空間は変わらない。
        if (next == previous)
        {
            previous_long = false;
            continue;
        }
        previous = next;
        const auto steps = reduce(next, next);
        const bool long_chain = steps >= 5;
        const bool batch = previous_long && long_chain;
        previous_long = long_chain;
        if (!batch || right.size() < 4 || occupied == covered)
        {
            continue;
        }
        previous_long = false;
        // 左の支点を上位から消す。右の列が途中で変化しても、次のブロックで再判定する。
        const auto block = right.first(std::min(right.size(), residual.size()));
        right = right.subspan(block.size());
        std::uint64_t active = 0;
        for (std::size_t i = 0; i < block.size(); ++i)
        {
            active |= block[i];
            residual[i] = block[i];
        }
        // 消去で最上位ビットは上がらない。ブロックの全要素より上の支点を省く。
        if (active == 0)
        {
            continue;
        }
        const auto highest = std::bit_floor(active);
        const auto mask = highest | (highest - 1);
        for (auto bits = (occupied ^ covered) & mask; bits != 0;)
        {
            const auto pivot = rows[std::bit_width(bits) - 1];
            for (std::size_t i = 0; i < block.size(); ++i)
            {
                residual[i] = std::min(residual[i], residual[i] ^ pivot);
            }
            bits ^= std::bit_floor(bits);
        }
        for (std::size_t i = 0; i < block.size(); ++i)
        {
            reduce(residual[i], block[i]);
        }
    }
    std::vector<std::uint64_t> result;
    result.reserve(std::popcount(pivots));
    for (; pivots != 0; pivots &= pivots - 1)
    {
        result.push_back(common[std::countr_zero(pivots)]);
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

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

int main()
{
    int tests{};
    verify_in >> tests;
    std::array<std::uint64_t, 30> left{}, right{};
    for (int test = 0; test < tests; ++test)
    {
        std::size_t left_count{}, right_count{};
        verify_in >> left_count;
        for (std::size_t i = 0; i < left_count; ++i)
        {
            verify_in >> left[i];
        }
        verify_in >> right_count;
        for (std::size_t i = 0; i < right_count; ++i)
        {
            verify_in >> right[i];
        }
        const auto common = sirkit::xor_basis_intersection(std::span(left).first(left_count),
                                                           std::span(right).first(right_count));
        verify_out << common.size();
        for (const auto value : common)
        {
            verify_out << ' ' << value;
        }
        verify_out << '\n';
    }
}
