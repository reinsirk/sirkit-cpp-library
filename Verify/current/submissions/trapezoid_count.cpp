#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: b1ae277021822b87a6b5be74e115388721c0f94aa76fa62013dbe4905333963b
// Verify: https://atcoder.jp/contests/abc418/tasks/abc418_e
// Submission: https://atcoder.jp/contests/abc418/submissions/81728830

// Library: Geometry/Trapezoid_Count.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/trapezoid_count.md
//
// API一覧
// TrapezoidPoint = pair<int32_t,int32_t>。
// count_trapezoids(points): 4点の選び方のうち面積が正の台形と平行四辺形の個数を返す。
// TrapezoidCounts の trapezoids は平行四辺形を含み、parallelograms は平行四辺形だけを数える。
// 相異なる n<=92682 点を渡す。3点以上の共線は可。検査時は重複や個数超過で例外。
// O(1+n^2 log(n+1)) 時間、O(n^2+1) 領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TRAPEZOID_COUNT_DEFINED
#define SIRKIT_TRAPEZOID_COUNT_DEFINED

using TrapezoidPoint = std::pair<std::int32_t, std::int32_t>;

struct TrapezoidCounts
{
    std::uint64_t trapezoids, parallelograms;
};

namespace detail
{
struct TrapezoidCounter
{
    struct Direction
    {
        std::uint64_t dx, dy;
    };
    struct Line
    {
        std::uint32_t root, count;
    };

    std::span<const TrapezoidPoint> points;
    std::vector<Line> lines{};
    std::uint64_t parallel_pairs = 0, equal_pairs = 0;

    // 点番号は辞書順。線分を上位24ビットの分類用キーと、各17ビットの両端点で表す。
    static constexpr int kKeyShift = 40;
    static constexpr int kPointBits = 17;
    static constexpr std::uint32_t kPointMask = (1u << kPointBits) - 1;

    static std::uint32_t from(std::uint64_t segment)
    {
        return static_cast<std::uint32_t>(segment >> kPointBits) & kPointMask;
    }
    static std::uint32_t to(std::uint64_t segment)
    {
        return static_cast<std::uint32_t>(segment) & kPointMask;
    }

    static Direction difference(TrapezoidPoint a, TrapezoidPoint b)
    {
        return {static_cast<std::uint64_t>(static_cast<std::int64_t>(b.first) - a.first),
                static_cast<std::uint64_t>(std::abs(static_cast<std::int64_t>(b.second) - a.second))};
    }
    Direction direction(std::uint64_t segment) const
    {
        return difference(points[from(segment)], points[to(segment)]);
    }

    static std::uint64_t key(TrapezoidPoint a, TrapezoidPoint b)
    {
        const auto [dx, dy] = difference(a, b);
        if (dx == 0)
        {
            return 1;
        }
        // |傾き| の小数部を32ビットずつ取り出す。近い傾きも下位の桁で分散させる。
        const auto high = (dy << 32) / dx;
        const auto low = (((dy << 32) % dx) << 32) / dx;
        const auto hash = (high ^ (low * 0xd1b54a32d192ed03ULL)) * 0x9e3779b97f4a7c15ULL;
        return (static_cast<std::uint64_t>(b.second < a.second) << 23) | (hash >> 41);
    }

    static void sort_segments(std::span<std::uint64_t> &segments, std::span<std::uint64_t> scratch)
    {
        // キーが同じなら始点順を保つ。点数の上限から線分数は2^32未満。
        for (int shift = kKeyShift; shift < 64; shift += 8)
        {
            std::array<std::uint32_t, 256> offsets{};
            for (const auto s : segments)
            {
                ++offsets[(s >> shift) & 255];
            }
            std::uint32_t end = 0;
            for (auto &count : offsets)
            {
                end += count;
                count = end - count;
            }
            for (const auto s : segments)
            {
                scratch[offsets[(s >> shift) & 255]++] = s;
            }
            std::swap(segments, scratch);
        }
    }

    void add_parallel(std::span<std::uint64_t> group)
    {
        // 同じ方向なら、垂直なときは y の差、それ以外は x の差だけで長さを比較できる。
        const auto length = [&](std::uint64_t s)
        {
            const auto [dx, dy] = direction(s);
            return dx == 0 ? dy : dx;
        };
        if (group.size() == 2)
        {
            // 同一直線に3点あれば線分が少なくとも3本できる。
            ++parallel_pairs;
            equal_pairs += length(group[0]) == length(group[1]);
            return;
        }

        for (const auto s : group)
        {
            const auto i = from(s);
            lines[i] = {i, 0};
        }
        std::uint64_t pairs = 0;
        for (std::size_t i = 0; i < group.size(); ++i)
        {
            // 各直線の最初の点から他の全点への線分が、その直線上で先に現れる。
            const auto s = group[i];
            const auto root = lines[from(s)].root;
            lines[to(s)].root = root;
            pairs += i - lines[root].count++;
            group[i] = (length(s) << 32) | root;
        }
        if (pairs == 0)
        {
            return;
        }
        parallel_pairs += pairs;

        // 長さ、直線の順に整列し、同じ長さのうち手前の別の直線にある線分を数える。
        std::sort(group.begin(), group.end());
        std::size_t length_start = 0, line_start = 0;
        for (std::size_t i = 1; i < group.size(); ++i)
        {
            if (group[i] != group[i - 1])
            {
                line_start = i;
                if ((group[i] >> 32) != (group[i - 1] >> 32))
                {
                    length_start = i;
                }
            }
            equal_pairs += line_start - length_start;
        }
    }

    void count_bucket(std::span<std::uint64_t> bucket)
    {
        // キーの最上位ビットで傾きの符号は一致する。差の絶対値の積は64ビットに収まる。
        const auto same = [&](std::uint64_t a, std::uint64_t b)
        {
            const auto u = direction(a), v = direction(b);
            return u.dx * v.dy == u.dy * v.dx;
        };
        if (std::all_of(bucket.begin() + 1, bucket.end(), [&](auto s)
                        {
                            return same(bucket.front(), s);
                        }))
        {
            add_parallel(bucket);
            return;
        }
        if (bucket.size() == 2)
        {
            return;
        }
        // 衝突したときだけ正確な傾きと端点番号で並べ直す。
        std::sort(bucket.begin(), bucket.end(), [&](auto a, auto b)
                  {
                      const auto u = direction(a), v = direction(b);
                      const auto x = u.dx * v.dy, y = u.dy * v.dx;
                      return x == y ? a < b : x < y;
                  });
        while (!bucket.empty())
        {
            std::size_t size = 1;
            while (size < bucket.size() && same(bucket[0], bucket[size]))
            {
                ++size;
            }
            if (size >= 2)
            {
                add_parallel(bucket.first(size));
            }
            bucket = bucket.subspan(size);
        }
    }

    TrapezoidCounts run()
    {
        const auto a = points[0], b = points[1];
        const auto u = difference(a, b);
        if (std::all_of(points.begin() + 2, points.end(), [&](auto c)
                        {
                            const auto v = difference(a, c);
                            return (b.second < a.second) == (c.second < a.second) && u.dx * v.dy == u.dy * v.dx;
                        }))
        {
            return {};
        }

        const auto n = points.size();
        const auto size = static_cast<std::size_t>(static_cast<std::uint64_t>(n) * (n - 1) / 2);
        auto storage = std::make_unique_for_overwrite<std::uint64_t[]>(size);
        std::span segments(storage.get(), size);
        std::size_t pos = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            for (std::size_t j = i + 1; j < n; ++j)
            {
                segments[pos++] = (key(points[i], points[j]) << kKeyShift) |
                                  (static_cast<std::uint64_t>(i) << kPointBits) | j;
            }
        }
        std::unique_ptr<std::uint64_t[]> scratch;
        if (size < 1024)
        {
            std::sort(segments.begin(), segments.end());
        }
        else
        {
            scratch = std::make_unique_for_overwrite<std::uint64_t[]>(size);
            sort_segments(segments, {scratch.get(), size});
        }

        lines.resize(n);
        while (!segments.empty())
        {
            std::size_t count = 1;
            while (count < segments.size() && (segments[count] >> kKeyShift) == (segments[0] >> kKeyShift))
            {
                ++count;
            }
            if (count >= 2)
            {
                count_bucket(segments.first(count));
            }
            segments = segments.subspan(count);
        }
        // 平行四辺形だけが、長さの等しい平行な対辺を2組持つ。
        const auto parallelograms = equal_pairs / 2;
        return {parallel_pairs - parallelograms, parallelograms};
    }
};
} // namespace detail

[[nodiscard]] inline TrapezoidCounts count_trapezoids(std::span<const TrapezoidPoint> points)
{
#ifndef SKIP_RUNTIME_CHECKS
    // 辺候補は2^32本未満とし、その任意の2本を選ぶ組もuint64_tに収める。
    constexpr std::size_t kMaxPoints = 92682;
    if (points.size() > kMaxPoints)
    {
        throw std::length_error("count_trapezoids: too many points");
    }
#endif
    std::vector<TrapezoidPoint> vertices(points.begin(), points.end());
    std::sort(vertices.begin(), vertices.end());
#ifndef SKIP_RUNTIME_CHECKS
    if (std::adjacent_find(vertices.begin(), vertices.end()) != vertices.end())
    {
        throw std::invalid_argument("count_trapezoids: points must be distinct");
    }
#endif
    if (vertices.size() < 4)
    {
        return {};
    }

    return detail::TrapezoidCounter{vertices}.run();
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <vector>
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


int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<TrapezoidPoint> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    verify_out << count_trapezoids(points).trapezoids << '\n';
}
