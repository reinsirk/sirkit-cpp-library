#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 624505030999b140919983b0ebf7520492f9d05f4d42a9051a53d82c1932bfdc
// Verify: https://atcoder.jp/contests/abc234/tasks/abc234_h
// Submission: https://atcoder.jp/contests/abc234/submissions/81728795

// Library: Geometry/Radius_Pairs.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（格子分割と候補数の評価）: https://atcoder.jp/contests/abc234/editorial/3235
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/radius_pairs.md
//
// API一覧
// geo::for_each_radius_pair(points,radius,visit): ユークリッド距離がradius以下の添字対(i,j)をi<jで1回ずつvisitに渡す。
// 添字は0始まり、列挙順は未規定。visit(i,j)の戻り値はvoidかbool。falseで列挙を打ち切ってfalseを返す。完走ならtrue。
// geo::radius_pairs(points,radius): 全対を辞書順のstd::vector<std::pair<std::size_t,std::size_t>>で返す。
// pointsはstd::sizeで点数が分かり、各点を2整数に構造化束縛できる列。geo::PointI、std::pair、std::arrayなど。
// 各座標の型は値域がstd::int64_tに収まる整数型。重複点も別々に数える。半径は非負のstd::int64_t。負なら常にinvalid_argument。
// n点、該当する組がm個。各点の読み取りとvisitがO(1)なら、固定長整数でO(n+m+1)時間、O(n+1)領域。
// 辞書順の場合も同じ時間。領域は結果を含めてO(n+m+1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIUS_PAIRS_DEFINED
#define SIRKIT_RADIUS_PAIRS_DEFINED

namespace detail
{
struct RadiusPairSearch
{
    using Coord = std::uint64_t;

    struct Point
    {
        Coord x, y;
        std::size_t id;
    };

    // 符号ビットを反転し、座標の大小と距離を保ったまま0始まりにする。
    template <std::integral T>
    static Coord offset(T x) noexcept
    {
        static_assert(std::numeric_limits<T>::digits <= std::numeric_limits<std::int64_t>::digits);
        return static_cast<Coord>(x) ^ (Coord{1} << 63);
    }

    static Coord distance(Coord a, Coord b) noexcept
    {
        return a > b ? a - b : b - a;
    }

#if defined(__SIZEOF_INT128__) && !defined(GEO_DISABLE_INT128) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Square = __uint128_t;
    static Square square(Coord x) noexcept
    {
        return static_cast<Square>(x) * x;
    }

    static bool inside(Coord dx, Coord dy, Square limit) noexcept
    {
        return square(dx) + square(dy) <= limit;
    }
#else
    struct Square
    {
        Coord high, low;
    };

    // x = a*2^32 + b とし、x^2 = a^2*2^64 + ab*2^33 + b^2 を2語で表す。
    static Square square(Coord x) noexcept
    {
        const Coord a = x >> 32, b = static_cast<std::uint32_t>(x);
        const Coord cross = a * b, bottom = b * b;
        const Coord low = bottom + (cross << 33);
        return {a * a + (cross >> 31) + (low < bottom), low};
    }

    static bool inside(Coord dx, Coord dy, Square limit) noexcept
    {
        const auto x = square(dx), y = square(dy);
        const Coord low = x.low + y.low;
        const Coord high = x.high + y.high + (low < x.low);
        return high < limit.high || (high == limit.high && low <= limit.low);
    }
#endif

    Coord radius;
    Square limit;

    // dyは呼び出し側で半径以下と確認済み。dxも絞れば二乗和は127ビット以内。
    template <class Visit>
    bool test(const Point &a, const Point &b, Coord dy, Visit &visit) const
    {
        const auto dx = distance(a.x, b.x);
        if (dx > radius || !inside(dx, dy, limit))
        {
            return true;
        }
        const auto i = std::min(a.id, b.id), j = std::max(a.id, b.id);
        if constexpr (std::same_as<decltype(visit(i, j)), void>)
        {
            visit(i, j);
            return true;
        }
        else
        {
            static_assert(std::same_as<decltype(visit(i, j)), bool>);
            return visit(i, j);
        }
    }

    // 小さい列は比較ソート、大きい列は変化する桁だけを読む安定な基数ソート。
    template <class Key>
    static void sort_by(std::span<Point> a, std::vector<Point> &work, Key key)
    {
        const auto less = [key](const Point &p, const Point &q)
        {
            return key(p) < key(q);
        };
        if (std::is_sorted(a.begin(), a.end(), less))
        {
            return;
        }
        if (a.size() < 256)
        {
            std::sort(a.begin(), a.end(), less);
            return;
        }
        if (work.size() < a.size())
        {
            work.resize(a.size());
        }

        Coord variable = 0;
        const auto base = key(a.front());
        for (const auto &p : a)
        {
            variable |= base ^ key(p);
        }
        // 整列済みなら既に戻っているので、少なくとも1ビットは異なる。
        auto src = a, dest = std::span(work).first(a.size());
        do
        {
            constexpr Coord kMask = 255;
            const auto skip = std::countr_zero(variable);
            std::array<std::size_t, kMask + 1> next{};
            for (const auto &p : src)
            {
                ++next[(key(p) >> skip) & kMask];
            }
            std::exclusive_scan(next.begin(), next.end(), next.begin(), std::size_t{0});
            for (const auto &p : src)
            {
                dest[next[(key(p) >> skip) & kMask]++] = p;
            }
            std::swap(src, dest);
            variable &= ~(kMask << skip);
        } while (variable != 0);
        if (src.data() != a.data())
        {
            std::copy(src.begin(), src.end(), a.begin());
        }
    }

    static std::size_t end_of_band(const std::vector<Point> &a, std::size_t l, int shift) noexcept
    {
        const auto band = a[l].x >> shift;
        auto r = l + 1;
        while (r < a.size() && (a[r].x >> shift) == band)
        {
            ++r;
        }
        return r;
    }

    static void arrange(std::vector<Point> &a, int shift)
    {
        std::vector<Point> work;
        sort_by(a, work, [shift](const Point &p)
                {
                    return p.x >> shift;
                });
        for (std::size_t l = 0; l < a.size();)
        {
            const auto r = end_of_band(a, l, shift);
            if (r - l > 1)
            {
                sort_by(std::span(a).subspan(l, r - l), work, [](const Point &p)
                        {
                            return p.y;
                        });
            }
            l = r;
        }
    }

    template <class Points, class Visit>
    bool run(const Points &points, Visit &visit) const
    {
        std::vector<Point> a;
        a.reserve(std::size(points) - 1);
        Point first{};
        std::size_t index = 0;
        for (const auto &[x, y] : points)
        {
            const Point p{offset(x), offset(y), index++};
            if (p.id == 0)
            {
                first = p;
            }
            else
            {
                a.push_back(p);
            }
        }

        // 最初の点と組になるものは並べ替え前に列挙し、早期終了できるようにする。
        for (const auto &p : a)
        {
            const auto dy = distance(first.y, p.y);
            if (dy <= radius && !test(first, p, dy, visit))
            {
                return false;
            }
        }

        // 幅は半径より大きい最小の2のべき。半径0なら幅1。シフト数は0以上63以下。
        const auto shift = std::bit_width(radius);
        arrange(a, shift);

        std::size_t previous = 0;
        for (std::size_t l = 0; l < a.size();)
        {
            const auto band = a[l].x >> shift;
            const auto r = end_of_band(a, l, shift);
            // 同じ帯では後ろの点だけ、隣の帯では左の帯だけを調べる。
            const bool adjacent = l != 0 && radius != 0 && band - (a[l - 1].x >> shift) == 1;
            auto low = adjacent ? previous : l;
            for (auto i = l; i < r; ++i)
            {
                for (auto j = i + 1; j < r && a[j].y - a[i].y <= radius; ++j)
                {
                    if (!test(a[i], a[j], a[j].y - a[i].y, visit))
                    {
                        return false;
                    }
                }

                // 今の点より下で、さらに半径より離れた点は以後も候補にならない。
                while (low < l && a[low].y < a[i].y && a[i].y - a[low].y > radius)
                {
                    ++low;
                }
                for (auto j = low; j < l; ++j)
                {
                    const auto dy = distance(a[i].y, a[j].y);
                    if (dy > radius)
                    {
                        break;
                    }
                    if (!test(a[i], a[j], dy, visit))
                    {
                        return false;
                    }
                }
            }
            previous = l;
            l = r;
        }
        return true;
    }
};

inline void sort_radius_pairs(std::vector<std::pair<std::size_t, std::size_t>> &pairs, std::size_t n)
{
    if (std::is_sorted(pairs.begin(), pairs.end()))
    {
        return;
    }
    if (pairs.size() < 512)
    {
        std::sort(pairs.begin(), pairs.end());
        return;
    }

    // (i,j)をj別にまとめる。各組のiだけを保存し、jの小さい順に書き戻す。
    std::vector<std::size_t> next(n), end(n);
    for (auto [i, j] : pairs)
    {
        ++next[i];
        ++end[j];
    }
    std::exclusive_scan(next.begin(), next.end(), next.begin(), std::size_t{0});
    std::exclusive_scan(end.begin(), end.end(), end.begin(), std::size_t{0});
    std::vector<std::size_t> first(pairs.size());
    for (auto [i, j] : pairs)
    {
        first[end[j]++] = i;
    }
    for (std::size_t j = 0, p = 0; j < n; ++j)
    {
        while (p < end[j])
        {
            const auto i = first[p++];
            pairs[next[i]++] = {i, j};
        }
    }
}
} // namespace detail

namespace geo
{
template <class Points, class Visit>
bool for_each_radius_pair(const Points &points, std::int64_t radius, Visit &&visit)
{
    if (radius < 0)
    {
        throw std::invalid_argument("for_each_radius_pair: negative radius");
    }
    if (std::size(points) < 2)
    {
        return true;
    }
    const auto r = static_cast<std::uint64_t>(radius);
    const detail::RadiusPairSearch search{r, detail::RadiusPairSearch::square(r)};
    return search.run(points, visit);
}

template <class Points>
std::vector<std::pair<std::size_t, std::size_t>> radius_pairs(const Points &points, std::int64_t radius)
{
    std::vector<std::pair<std::size_t, std::size_t>> result;
    const auto collect = [&](std::size_t i, std::size_t j)
    {
        result.emplace_back(i, j);
    };
    geo::for_each_radius_pair(points, radius, collect);
    detail::sort_radius_pairs(result, std::size(points));
    return result;
}
} // namespace geo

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
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    std::size_t n{};
    std::int64_t radius{};
    verify_in >> n >> radius;
    std::vector<std::pair<std::int64_t, std::int64_t>> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    const auto pairs = sirkit::geo::radius_pairs(points, radius);
    verify_out << pairs.size() << '\n';
    for (const auto &[i, j] : pairs)
    {
        verify_out << i + 1 << ' ' << j + 1 << '\n';
    }
}
