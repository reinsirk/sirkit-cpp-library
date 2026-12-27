#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 2aa4e1e684ffc8e9c49669c3bfaca9ccd8a91b03e853533fe67fc7dc50a96ba9
// Verify: https://atcoder.jp/contests/abc388/tasks/abc388_g
// Submission: https://atcoder.jp/contests/abc388/submissions/81728799

// Library: Algorithm/Range_Threshold_Pairing.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（組数と必要な添字差）: https://atcoder.jp/contests/abc388/editorial/11904
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_threshold_pairing.md
//
// API一覧
// RangeThresholdPairing(first_partner): i と組める右側の添字が [first_partner[i],n) のときに使う。
// first_partner は非減少で i < first_partner[i] <= n。相手がなければ n。
// RangeThresholdPairing(values,can_pair): 同じ条件を満たす判定 can_pair(values[i],values[j]) から構築。
// n <= INT_MAX。判定を O(1) として構築は O(n+1) 時間・領域。入力の参照は保持しない。
// size(): 列の長さ。max_pairs(l,r): 半開区間 [l,r) で各添字を高々 1 回使う最大の組数 k。ともに O(1)。
// 整数幅は固定。照会で直接調べる差は unsigned のビット数の 2 倍以下。
// pairs(l,r): その k 組の添字を左側の昇順に返す。O(k+1) 時間・領域。0 <= l <= r <= size()。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_THRESHOLD_PAIRING_DEFINED
#define SIRKIT_RANGE_THRESHOLD_PAIRING_DEFINED

class RangeThresholdPairing
{
    // 1 ブロックを unsigned のビット数と同じ長さにする。表の段数はこれを超えない。
    static constexpr int kBlock = std::numeric_limits<unsigned>::digits;
    std::vector<int> full_, gap_;
    std::vector<int> table_;
    int blocks_ = 0;
    int largest_ = 0;

    // [l,r) 内で min(最初の相手の添字,r)-i の最大値を求める。
    int max_gap(int l, int r) const
    {
        // 最初の相手がすべて r 未満の完全なブロックが right 個ある。
        // 次のブロックより後では、差は r-i なので最大値を更新しない。
        const int right = full_[r - 1];
        const int from = right * kBlock;
        const int left = l / kBlock;
        int answer = 0;
        if (from - l < kBlock)
        {
            const int last = std::min(kBlock, r - from);
            for (int i = l - from; i < last; ++i)
            {
                answer = std::max(answer, std::min(gap_[from + i], (r - from) - i));
            }
            return answer;
        }
        // 左端から 1 ブロック分を見る。中央の表と重なっても最大値は変わらない。
        answer = *std::max_element(gap_.begin() + l, gap_.begin() + l + kBlock);
        int boundary = 0;
        for (int i = 0; i < kBlock; ++i)
        {
            boundary = std::max(boundary, std::min(gap_[static_cast<std::size_t>(from) + i], (r - from) - i));
        }
        answer = std::max(answer, boundary);
        const int count = right - left - 1;
        if (count == 0)
        {
            return answer;
        }
        // 中央の完全なブロックを 2 のべき乗幅の区間 2 個で覆う。
        const int level = std::bit_width(static_cast<unsigned>(count)) - 1;
        const int row = level * blocks_;
        return std::max(answer, std::max(table_[row + left + 1], table_[row + right - (1 << level)]));
    }

    template <bool Direct>
    void build(auto length, auto partner)
    {
        if (length > std::numeric_limits<int>::max())
        {
            throw std::length_error("RangeThresholdPairing: input too long");
        }
        const int n = static_cast<int>(length);
        const auto size = static_cast<std::size_t>(n);
        full_.reserve(n);
        // 最後のブロックも同じ幅で読めるよう、末尾を 0 で埋める。
        gap_.resize((size + kBlock - 1) / kBlock * kBlock);
        int j = 0;
        for (int i = 0; i < n; ++i)
        {
            j = partner(i, j, n);
            gap_[i] = j - i;
            if constexpr (!Direct)
            {
                if (j == n)
                {
                    // 以降の左側にも相手がいない。添字から構築するときは末尾まで入力を検査する。
                    while (++i < n)
                    {
                        gap_[i] = n - i;
                    }
                    break;
                }
            }
        }
        // 各ブロックの末尾が初めて組める位置を境に、右端 r ごとの完全なブロック数を記録する。
        int start = 0;
        while (blocks_ < n / kBlock)
        {
            const int last = (blocks_ + 1) * kBlock - 1;
            const int threshold = last + gap_[last];
            full_.insert(full_.end(), threshold - start, blocks_);
            start = threshold;
            if (start == n)
            {
                break;
            }
            ++blocks_;
        }
        full_.insert(full_.end(), n - start, blocks_);
        // blocks_ <= n/kBlock かつ levels <= kBlock。表の要素数は n 以下。
        const int levels = std::bit_width(static_cast<unsigned>(blocks_));
        table_.resize(blocks_ * levels);
        for (int b = 0; b < blocks_; ++b)
        {
            table_[b] = *std::max_element(gap_.begin() + b * kBlock, gap_.begin() + (b + 1) * kBlock);
            largest_ = std::max(largest_, table_[b]);
        }
        if (n)
        {
            // 最初に相手がいなくなる位置を含むブロック。以後の差は n-i と減り続ける。
            const auto tail = gap_.begin() + blocks_ * kBlock;
            largest_ = std::max(largest_, *std::max_element(tail, tail + kBlock));
        }
        for (int level = 1; level < levels; ++level)
        {
            const int row = level * blocks_;
            const int previous = row - blocks_;
            const int half = 1 << (level - 1);
            for (int i = 0; i <= blocks_ - 2 * half; ++i)
            {
                table_[row + i] = std::max(table_[previous + i], table_[previous + i + half]);
            }
        }
    }

public:
    explicit RangeThresholdPairing(std::span<const int> first_partner)
    {
        build<true>(first_partner.size(), [&](int i, [[maybe_unused]] int previous, [[maybe_unused]] int n)
                    {
                        const int j = first_partner[i];
#ifndef SKIP_RUNTIME_CHECKS
                        if (j <= i || j > n || j < previous)
                        {
                            throw std::invalid_argument("RangeThresholdPairing: invalid first partner");
                        }
#endif
                        return j;
                    });
    }

    template <class Range, class Predicate>
        requires std::ranges::random_access_range<const Range> && std::ranges::sized_range<const Range>
    RangeThresholdPairing(const Range &values, Predicate can_pair)
    {
        const auto a = std::ranges::begin(values);
        build<false>(std::ranges::size(values), [&](int i, int previous, int n)
                     {
                         int j = std::max(previous, i + 1);
                         while (j < n && !can_pair(a[i], a[j]))
                         {
                             ++j;
                         }
                         return j;
                     });
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(full_.size());
    }

    [[nodiscard]] int max_pairs(int l, int r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || r > size())
        {
            throw std::out_of_range("RangeThresholdPairing: invalid interval");
        }
#endif
        const int width = r - l;
        // 必要な差がどこでも十分小さければ、区間の長さを 2 で割った組数を作れる。
        if (width < 2 || largest_ <= width - width / 2)
        {
            return width / 2;
        }
        if (gap_[l] >= width)
        {
            return 0;
        }
        // 両端から k 個ずつ選ぶと対応する添字の差は width-k になる。
        return std::min(width / 2, width - max_gap(l, r));
    }

    [[nodiscard]] std::vector<std::pair<int, int>> pairs(int l, int r) const
    {
        const int count = max_pairs(l, r);
        std::vector<std::pair<int, int>> result(count);
        for (int i = 0; i < count; ++i)
        {
            result[i] = {l + i, r - count + i};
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


#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<int> a(n);
    for (auto &value : a)
    {
        verify_in >> value;
    }
    const sirkit::RangeThresholdPairing pairing(a, [](int x, int y)
                                                {
                                                    return 2 * x <= y;
                                                });
    int q{};
    verify_in >> q;
    while (q--)
    {
        int l{}, r{};
        verify_in >> l >> r;
        verify_out << pairing.max_pairs(l - 1, r) << '\n';
    }
}
