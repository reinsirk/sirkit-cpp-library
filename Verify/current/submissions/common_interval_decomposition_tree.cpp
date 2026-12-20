#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 646b2bdf0cde4464ca79d3c5da22a90d78665e1d6b50d13e7333a9e025cbeae5
// Verify: https://judge.yosupo.jp/problem/common_interval_decomposition_tree
// Submission: https://judge.yosupo.jp/submission/425808

// Library: Algorithm/Common_Interval_Decomposition.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: I. Belghiti, M. Habib, A general method for common intervals
// (https://arxiv.org/abs/1309.7141) の商と分解木。区間探索を含むコードは独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/common_interval_decomposition.md
//
// API一覧
// common_interval_decomposition(permutation): 0..N-1の順列の強区間木を、親が先の順序で返す。O(N)時間・領域。
// CommonIntervalNode: 位置[left,right)、値[value_begin,value_end)、親parent（根は-1）、種類kind。
// 順列の部分区間の値が連続し、他の連続値区間と包含・互いに素であるとき強区間という。
// CommonIntervalKind: leaf（1要素）、increasing/decreasing（子の値区間が順/逆順）、prime（それ以外）。
// 空列は空。通常版で範囲外や重複値はinvalid_argument。節の添字はint。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COMMON_INTERVAL_DECOMPOSITION_DEFINED
#define SIRKIT_COMMON_INTERVAL_DECOMPOSITION_DEFINED

enum class CommonIntervalKind
{
    leaf,
    increasing,
    decreasing,
    prime,
};

struct CommonIntervalNode
{
    int left;
    int right;
    int value_begin;
    int value_end;
    int parent;
    CommonIntervalKind kind;
};

namespace detail
{
inline int CommonIntervalSize(std::size_t count)
{
    constexpr auto kMaximum = static_cast<std::size_t>(std::numeric_limits<int>::max() / 2) + 1;
    if (count > kMaximum)
    {
        throw std::length_error("common_interval_decomposition: node indices do not fit in int");
    }
    return static_cast<int>(count);
}

inline std::vector<int> CommonIntervalLimits(std::span<const int> p, int n)
{
    struct Links
    {
        int lower;
        int upper;
    };
    // まず逆順列を作り、値の昇順に位置を双方向リストで結ぶ。n は番兵。
    std::vector<int> limit(n, -1);
    for (int i = 0; i < n; ++i)
    {
        const int x = p[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (x < 0 || x >= n || limit[x] != -1)
        {
            throw std::invalid_argument("common_interval_decomposition: expected a permutation of 0..N-1");
        }
#endif
        limit[x] = i;
    }
    std::vector<Links> path;
    path.reserve(n + 1);
    for (const auto x : p)
    {
        path.push_back({x == 0 ? n : limit[x - 1], x + 1 == n ? n : limit[x + 1]});
    }
    path.push_back({-1, -1});
    // 左から順に除く。残った値のうち p[i] から p[i+1] 側に隣接する値の
    // 位置を記録する。長さ2以上の共通区間が i から始まるなら必ずこの位置を含む。
    for (int i = 0; i + 1 < n; ++i)
    {
        const auto [lower, upper] = path[i];
        limit[i] = p[i + 1] < p[i] ? lower : upper;
        path[lower].upper = upper;
        path[upper].lower = lower;
    }
    limit[n - 1] = n - 1;
    return limit;
}

} // namespace detail

inline std::vector<CommonIntervalNode> common_interval_decomposition(std::span<const int> permutation)
{
    if (permutation.empty())
    {
        return {};
    }
    const int n = detail::CommonIntervalSize(permutation.size());
    const auto limit = detail::CommonIntervalLimits(permutation, n);
    struct Interval
    {
        int left, low, high;
        CommonIntervalKind kind;
    };
    std::vector<Interval> raw;
    raw.reserve(n - 1);

    // 右端の候補で森を区切る。各ブロックで値を覆う最小の半開区間を [low,high)
    // とし、複数の根を含むときだけ several を立てる。先頭ブロックは末尾に置く。
    struct Block
    {
        int right, low, high;
        bool several;
    };
    std::vector<Block> blocks;
    blocks.reserve(n);
    for (int l = n - 1; l >= 0; --l)
    {
        const int x = permutation[l];
        Block current{l + 1, x, x + 1, false};
        // limit[l] を含まない右端は、左に延ばしても使えない。右端 n は必ず残る。
        while (!blocks.empty() && blocks.back().right <= limit[l])
        {
            const auto tail = blocks.back();
            blocks.pop_back();
            auto &last = blocks.back();
            last.several = true;
            last.low = std::min(last.low, tail.low);
            last.high = std::max(last.high, tail.high);
        }
        // 近い候補から順に結合する。値の抜けは候補より右にはないので、
        // 一度失敗したら、さらに右の候補もこの左端では共通区間にならない。
        while (!blocks.empty())
        {
            const auto block = blocks.back();
            const int low = std::min(block.low, current.low);
            const int high = std::max(block.high, current.high);
            if (high - low != block.right - l)
            {
                break;
            }
            blocks.pop_back();
            auto kind = CommonIntervalKind::prime;
            if (!block.several)
            {
                kind = current.low == low ? CommonIntervalKind::increasing : CommonIntervalKind::decreasing;
            }
            raw.push_back({l, low, high, kind});
            current = {block.right, low, high, false};
        }
        blocks.push_back(current);
    }

    // 内部節を逆順に読むと左端の小さい順で、同じ左端なら親から先に現れる。
    // 同じ向きの線形節をまとめながら各位置の葉を挿入する。
    std::vector<CommonIntervalNode> result;
    result.reserve(static_cast<std::size_t>(n) + raw.size());
    int parent = -1;
    for (int l = 0; l < n; ++l)
    {
        while (parent >= 0 && result[parent].right == l)
        {
            parent = result[parent].parent;
        }
        while (!raw.empty() && raw.back().left == l)
        {
            const auto [left, low, high, kind] = raw.back();
            raw.pop_back();
            if (parent >= 0 && kind != CommonIntervalKind::prime && result[parent].kind == kind)
            {
                continue;
            }
            result.push_back({left, left + (high - low), low, high, parent, kind});
            parent = static_cast<int>(result.size()) - 1;
        }
        result.push_back({l, l + 1, permutation[l], permutation[l] + 1, parent, CommonIntervalKind::leaf});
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

#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<int> permutation(n);
    for (auto &value : permutation)
    {
        verify_in >> value;
    }
    const auto tree = sirkit::common_interval_decomposition(permutation);
    verify_out << tree.size() << '\n';
    for (const auto &interval : tree)
    {
        verify_out << interval.parent << ' ' << interval.left << ' ' << interval.right - 1
                   << (interval.kind == sirkit::CommonIntervalKind::prime ? " prime\n" : " linear\n");
    }
}
