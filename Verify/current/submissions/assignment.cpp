#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 21ddbf3ea2ab9d0cae569e7eecd49fdd04d57ebc1ca2bd6420e341a86ad4e6b0
// Verify: https://judge.yosupo.jp/problem/assignment
// Submission: https://judge.yosupo.jp/submission/424945

// Library: Graph/Assignment.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/assignment.md
//
// API一覧
// minimum_assignment(cost): n×m (n≤m) の全行に異なる列を割り当て、合計費用を最小化する。
// AssignmentResult{cost,column}: 最小費用と各行の割当列。空行列なら費用0・空列。
// |cost[i][j]|≤INT64_MAX/(2*(n+1)+1)。O(n²m)時間・O(n+m)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ASSIGNMENT_DEFINED
#define SIRKIT_ASSIGNMENT_DEFINED

struct AssignmentResult
{
    std::int64_t cost;
    std::vector<std::size_t> column;
};

inline AssignmentResult minimum_assignment(std::span<const std::vector<std::int64_t>> cost)
{
    const auto rows = cost.size();
    if (rows == 0)
    {
        return {0, {}};
    }
    const auto cols = cost.front().size();
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    if (rows > cols)
    {
        throw std::length_error("minimum_assignment: unsupported dimensions");
    }
    const auto limit = kMax / (2 * static_cast<std::int64_t>(rows) + 3);
    std::vector<std::int64_t> row_price(rows + 1);
    std::vector<std::size_t> matched_row(cols + 1), pending;
    pending.reserve(rows);
    std::size_t index = 0;
    for (const auto &row : cost)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (row.size() != cols)
        {
            throw std::invalid_argument("minimum_assignment: ragged matrix");
        }
#endif
        auto minimum = kMax;
        for (auto value : row)
        {
            if (value < -limit || value > limit)
            {
                throw std::overflow_error("minimum_assignment: cost outside supported range");
            }
            minimum = std::min(minimum, value);
        }
        // Row minima and zero column prices give a feasible dual.
        // Seed it with disjoint tight edges. Augmentations may reassign them.
        ++index;
        row_price[index] = minimum;
        std::size_t column = 0;
        for (; column < cols; ++column)
        {
            if (row[column] == minimum && matched_row[column + 1] == 0)
            {
                break;
            }
        }
        if (column == cols)
        {
            pending.push_back(index);
        }
        else
        {
            matched_row[column + 1] = index;
        }
    }

    std::vector<std::int64_t> column_price(cols + 1), distance(cols + 1);
    std::vector<std::size_t> previous(cols + 1);
    std::vector<unsigned char> used(cols + 1);
    // In a square assignment every column is used. Raise the price of
    // each free column to its smallest slack, keeping all matched edges tight.
    if (rows == cols && !pending.empty())
    {
        for (const auto i : matched_row)
        {
            used[i] = 1;
        }
        for (std::size_t j = 1; j <= cols; ++j)
        {
            if (matched_row[j] != 0)
            {
                continue;
            }
            auto slack = kMax;
            std::size_t best = 0;
            for (std::size_t i = 1; i <= rows; ++i)
            {
                const auto value = cost[i - 1][j - 1] - row_price[i];
                if (value < slack || (value == slack && !used[i]))
                {
                    slack = value;
                    best = i;
                }
            }
            column_price[j] = slack;
            if (!used[best])
            {
                matched_row[j] = best;
                used[best] = 1;
            }
        }
        std::erase_if(pending, [&](std::size_t i) { return used[i] != 0; });
    }
    for (const auto row : pending)
    {
        matched_row[0] = row;
        std::fill(distance.begin() + 1, distance.end(), kMax);
        std::fill(used.begin(), used.end(), 0);
        std::size_t column = 0;
        distance[0] = 0;
        do
        {
            used[column] = 1;
            const auto active_row = matched_row[column];
            std::size_t next_column = 0;
            auto closest = kMax;
            for (std::size_t candidate = 1; candidate <= cols; ++candidate)
            {
                if (used[candidate])
                {
                    continue;
                }
                const auto trial = distance[column] + (cost[active_row - 1][candidate - 1] -
                                     row_price[active_row] - column_price[candidate]);
                if (trial < distance[candidate])
                {
                    previous[candidate] = column;
                    distance[candidate] = trial;
                }
                if (distance[candidate] < closest)
                {
                    closest = distance[candidate];
                    next_column = candidate;
                }
            }
            column = next_column;
        } while (matched_row[column] != 0);

        // Settle prices once per augmentation. A visited column entered
        // the tree at distance[k], so it receives only the remaining change.
        for (std::size_t k = 0; k <= cols; ++k)
        {
            if (used[k])
            {
                const auto change = distance[column] - distance[k];
                row_price[matched_row[k]] += change;
                column_price[k] -= change;
            }
        }
        do
        {
            const auto predecessor = previous[column];
            matched_row[column] = matched_row[predecessor];
            column = predecessor;
        } while (column != 0);
    }

    AssignmentResult result{0, std::vector<std::size_t>(rows)};
    for (std::size_t column = 1; column <= cols; ++column)
    {
        const auto row = matched_row[column];
        if (row != 0)
        {
            result.column[row - 1] = column - 1;
            result.cost += cost[row - 1][column - 1];
        }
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
#include <vector>

int main()
{
    int n;
    verify_in >> n;
    std::vector<std::vector<std::int64_t>> cost(n, std::vector<std::int64_t>(n));
    for (auto &row : cost)
    {
        for (auto &value : row)
        {
            verify_in >> value;
        }
    }
    const auto result = minimum_assignment(cost);
    verify_out << result.cost << '\n';
    for (int i = 0; i < n; ++i)
    {
        verify_out << result.column[i] << (i + 1 == n ? '\n' : ' ');
    }
}
