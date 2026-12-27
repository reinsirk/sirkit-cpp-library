#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 852a4d94d9d7c05bbf468046fafb2de6152f9ebe292628e2cd73ccfd240ffcdb
// Verify: https://atcoder.jp/contests/abc379/tasks/abc379_g
// Submission: https://atcoder.jp/contests/abc379/submissions/81728757

// Library: Algorithm/Grid_List_Colorings.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://atcoder.jp/contests/abc379/editorial/11331
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/grid_list_colorings.md
//
// API一覧
// count_grid_list_colorings(allowed, mod): 格子のリスト3彩色の総数をmodで割った余りをint64_tで返す。
// allowedの各行は同じ長さのvector<int>。要素の下位3ビットは色0,1,2の許可を表し、0は空集合、7は全色。
// 辺で隣り合う2マスには別の色を使う。空格子の彩色は1通り。modは正のint64_t。
// 不揃いな行と0..7以外の値はinvalid_argument。SKIP_RUNTIME_CHECKSでこの2検査を省略。
// modが0以下ならinvalid_argument、短辺が20を超えたらlength_error。両方とも省略しない。
// H行W列、w=min(H,W)としてO(1+H+HW 2^w)時間、O(2^w)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GRID_LIST_COLORINGS_DEFINED
#define SIRKIT_GRID_LIST_COLORINGS_DEFINED
namespace detail
{
template <class Count>
class GridColoringFrontier
{
    // 行の途中では state[直前の色][真上の色]、行と行の間では端から2マスの色。
    using Block = std::array<std::array<Count, 3>, 3>;
    std::span<const std::vector<int>> grid_;
    Count mod_;
    std::size_t h_, w_;

    int mask(std::size_t i, std::size_t j) const
    {
        return h_ == grid_.size() ? grid_[i][j] : grid_[j][i];
    }

    Count add(Count a, Count b) const
    {
        const auto sum = a + b;
        return sum < mod_ ? sum : sum - mod_;
    }

    Count path() const
    {
        std::array<Count, 3> dp{};
        for (int c = 0; c < 3; ++c)
        {
            dp[c] = (mask(0, 0) >> c) & 1;
        }
        for (std::size_t i = 1; i < h_; ++i)
        {
            const auto old = dp;
            const int colors = mask(i, 0);
            for (int c = 0; c < 3; ++c)
            {
                dp[c] = (colors & (1 << c)) ? add(old[(c + 1) % 3], old[(c + 2) % 3]) : 0;
            }
        }
        return add(dp[0], add(dp[1], dp[2]));
    }

    // 左から右へ各行を進み、直近w色の2ビット符号を昇順に保つ。
    // 状態数が増えたら打ち切り、全状態をまとめて扱う方法で計算し直す。
    std::optional<Count> sparse(std::size_t limit) const
    {
        using Key = std::uint64_t;
        struct Entry
        {
            Key code;
            Count ways;
        };
        const auto digit = Key{1} << (2 * (w_ - 1));
        const auto lower = digit - 1;
        std::vector<Entry> states{{0, 1}}, next;
        for (std::size_t i = 0; i < h_; ++i)
        {
            for (std::size_t j = 0; j < w_; ++j)
            {
                const int colors = mask(i, j);
                next.clear();
                if (i == 0 || states.size() == 1)
                {
                    for (const auto &entry : states)
                    {
                        int open = colors;
                        if (i)
                        {
                            open &= ~(1 << (entry.code / digit));
                        }
                        if (j)
                        {
                            open &= ~(1 << (entry.code & 3U));
                        }
                        for (unsigned c = 0; c < 3; ++c)
                        {
                            if (open & (1 << c))
                            {
                                next.push_back({((entry.code & lower) << 2) | c, entry.ways});
                            }
                        }
                    }
                }
                else
                {
                    // 先頭色ごとに並んだ3列を、先頭色を除いた符号の順に併合する。
                    const auto one = std::ranges::lower_bound(states, digit, {}, &Entry::code);
                    const auto two = std::ranges::lower_bound(states, 2 * digit, {}, &Entry::code);
                    auto a = states.begin(), b = one, c = two;
                    while (a != one || b != two || c != states.end())
                    {
                        const auto x = a == one ? digit : a->code;
                        const auto y = b == two ? digit : b->code - digit;
                        const auto z = c == states.end() ? digit : c->code - 2 * digit;
                        const auto key = std::min({x, y, z});
                        const Count v0 = x == key ? (a++)->ways : 0;
                        const Count v1 = y == key ? (b++)->ways : 0;
                        const Count v2 = z == key ? (c++)->ways : 0;
                        const auto avail = j ? colors & ~(1 << (key & 3U)) : colors;
                        auto append = [&](unsigned color, Count ways)
                        {
                            if (ways && (avail & (1 << color)))
                            {
                                next.push_back({(key << 2) | color, ways});
                            }
                        };
                        append(0, add(v1, v2));
                        append(1, add(v2, v0));
                        append(2, add(v0, v1));
                    }
                }
                if (next.empty())
                {
                    return Count{0};
                }
                if (next.size() > limit)
                {
                    return std::nullopt;
                }
                states.swap(next);
            }
        }
        Count result = 0;
        for (const auto &v : states)
        {
            result = add(result, v.ways);
        }
        return result;
    }

    void first_row(std::vector<Block> &dp, bool unrestricted) const
    {
        if (unrestricted)
        {
            // 端の2色が別なら、各ビット列から合法な1行が一意に決まる。
            const Block row{{{0, 1, 1}, {1, 0, 1}, {1, 1, 0}}};
            std::fill(dp.begin(), dp.end(), row);
            return;
        }
        // 右から2番目の色から、差のビット列に従って左端まで戻る。
        for (std::size_t bits = 0; bits < dp.size(); ++bits)
        {
            for (int second = 0; second < 3; ++second)
            {
                int color = second;
                std::size_t j = w_ - 2;
                while (j && (mask(0, j) & (1 << color)))
                {
                    --j;
                    color = (color + 1 + static_cast<int>((bits >> j) & 1U)) % 3;
                }
                if (j == 0 && (mask(0, 0) & (1 << color)))
                {
                    for (int last = 0; last < 3; ++last)
                    {
                        if (last != second && (mask(0, w_ - 1) & (1 << last)))
                        {
                            dp[bits][last][second] = 1;
                        }
                    }
                }
            }
        }
    }

    void start_row(std::vector<Block> &dp, int colors) const
    {
        for (auto &state : dp)
        {
            const auto old = state;
            state = {};
            for (int c = 0; c < 3; ++c)
            {
                if (colors & (1 << c))
                {
                    const int a = (c + 1) % 3, b = (c + 2) % 3;
                    state[c][c] = add(old[a][c], old[b][c]);
                    state[c][a] = old[b][a];
                    state[c][b] = old[a][b];
                }
            }
        }
    }

    void middle(std::vector<Block> &dp, int colors, std::size_t bit) const
    {
        // 上段の隣り合う2色の差を1個読み、同じ場所に下段を逆にたどる色の差を書く。
        for (std::size_t base = 0; base < dp.size(); base += 2 * bit)
        {
            for (std::size_t i = base; i < base + bit; ++i)
            {
                const auto low = dp[i], high = dp[i + bit];
                Block out[2]{};
                for (int c = 0; c < 3; ++c)
                {
                    if (colors & (1 << c))
                    {
                        const int a = (c + 1) % 3, b = (c + 2) % 3;
                        for (int sign = 0; sign < 2; ++sign)
                        {
                            // 上段の次の色が c なら2通り、a または b なら1通り。
                            const int side = sign ? b : a;
                            out[sign][c][c] = add(low[side][b], high[side][a]);
                            out[sign][c][a] = high[side][b];
                            out[sign][c][b] = low[side][a];
                        }
                    }
                }
                dp[i] = out[0];
                dp[i + bit] = out[1];
            }
        }
    }

    void end_row(std::vector<Block> &dp, int colors) const
    {
        for (auto &state : dp)
        {
            const auto old = state;
            state = {};
            for (int c = 0; c < 3; ++c)
            {
                if (colors & (1 << c))
                {
                    const int a = (c + 1) % 3, b = (c + 2) % 3;
                    state[c][a] = add(old[a][a], old[a][b]);
                    state[c][b] = add(old[b][a], old[b][b]);
                }
            }
        }
    }

public:
    GridColoringFrontier(std::span<const std::vector<int>> grid, Count mod, std::size_t h, std::size_t w)
        : grid_(grid), mod_(mod), h_(h), w_(w)
    {
    }

    Count count() const
    {
        if (w_ == 1)
        {
            return path();
        }
        const auto blocks = std::size_t{1} << (w_ - 2);
        bool unrestricted = true;
        for (std::size_t j = 0; j < w_; ++j)
        {
            unrestricted &= mask(0, j) == 7;
        }
        // 短辺が小さい場合や最初から全状態を使う場合は、配列で始める。
        if (!unrestricted && w_ >= 7)
        {
            if (auto value = sparse(blocks))
            {
                return *value;
            }
        }
        std::vector<Block> dp(blocks);
        first_row(dp, unrestricted);
        // 行を変えるたびに進む向きを反転すると、直前の2色をそのまま使える。
        for (std::size_t i = 1; i < h_; ++i)
        {
            const bool reverse = i % 2 != 0;
            start_row(dp, mask(i, reverse ? w_ - 1 : 0));
            for (std::size_t j = 1; j + 1 < w_; ++j)
            {
                const std::size_t col = reverse ? w_ - 1 - j : j;
                middle(dp, mask(i, col), std::size_t{1} << (col - 1));
            }
            end_row(dp, mask(i, reverse ? 0 : w_ - 1));
        }
        Count result = 0;
        for (const auto &state : dp)
        {
            for (const auto &row : state)
            {
                for (Count value : row)
                {
                    result = add(result, value);
                }
            }
        }
        return result;
    }
};
} // namespace detail

inline std::int64_t count_grid_list_colorings(std::span<const std::vector<int>> allowed, std::int64_t mod)
{
    if (mod <= 0)
    {
        throw std::invalid_argument("grid coloring modulus");
    }
    const auto rows = allowed.size(), cols = rows == 0 ? 0 : allowed.front().size();
    const auto h = std::max(rows, cols), w = std::min(rows, cols);
    constexpr auto kLimit = std::min(20, std::numeric_limits<std::size_t>::digits);
    if (w > kLimit)
    {
        throw std::length_error("grid coloring width");
    }
    bool multiple = false, impossible = false;
    for (std::size_t i = 0; i < rows; ++i)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (allowed[i].size() != cols)
        {
            throw std::invalid_argument("grid coloring shape");
        }
#endif
        for (std::size_t j = 0; j < cols; ++j)
        {
            const auto mask = allowed[i][j];
#ifndef SKIP_RUNTIME_CHECKS
            if (static_cast<unsigned>(mask) > 7)
            {
                throw std::invalid_argument("grid coloring mask");
            }
#endif
            if (mask & (mask - 1))
            {
                multiple = true;
            }
            else if (!mask || (i && allowed[i - 1][j] == mask) || (j && allowed[i][j - 1] == mask))
            {
                impossible = true;
            }
        }
    }
    if (impossible || mod == 1)
    {
        return 0;
    }
    if (!multiple)
    {
        return 1;
    }
    // 余り2個の和が収まる符号なし型を使う。
    if (mod <= (std::int64_t{1} << 31))
    {
        return detail::GridColoringFrontier<std::uint32_t>(allowed, static_cast<std::uint32_t>(mod), h, w).count();
    }
    return static_cast<std::int64_t>(detail::GridColoringFrontier<std::uint64_t>(allowed, static_cast<std::uint64_t>(mod), h, w).count());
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
    std::size_t h{}, w{};
    verify_in >> h >> w;
    std::vector<std::vector<int>> masks(h, std::vector<int>(w));
    for (auto &row : masks)
    {
        for (int &mask : row)
        {
            char cell{};
            verify_in >> cell;
            mask = cell == '?' ? 7 : 1 << (cell - '1');
        }
    }
    verify_out << sirkit::count_grid_list_colorings(masks, 998244353) << '\n';
}
