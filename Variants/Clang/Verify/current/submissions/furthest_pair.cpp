#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/furthest_pair

// Library: Geometry/Furthest_Pair.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Geometry/Furthest_Pair.cpp
// 参考（回転キャリパー法）: https://info.atcoder.jp/entry/algorithm_lectures/convex_polygon
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/furthest_pair.md
//
// API一覧
// furthest_pair(points): int32_t座標の最遠点対の距離二乗と元の添字を返す。2点未満ならnullopt。
// FurthestPairResult{distance_squared,first_index,second_index}: 距離二乗はuint64_t、添字は0始まりで昇順。
// 同じ座標の点も扱う。同距離の対は任意。距離二乗がuint64_tを超える場合はoverflow_error。
// 入力を変更せず、座標が固定幅なのでN点をO(N+1)時間、O(N+1)追加領域で処理。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FURTHEST_PAIR_DEFINED
#define SIRKIT_FURTHEST_PAIR_DEFINED

struct FurthestPairResult
{
    std::uint64_t distance_squared;
    std::size_t first_index;
    std::size_t second_index;
};

namespace detail
{
using FurthestPairPoint = std::pair<std::int32_t, std::int32_t>;

inline std::uint64_t FurthestPairMagnitude(std::int64_t value)
{
    // 呼出側はint32_tの座標差だけを渡す。
    return static_cast<std::uint64_t>(value < 0 ? -value : value);
}

inline int FurthestPairCrossSign(const FurthestPairPoint &a, const FurthestPairPoint &b,
                                 const FurthestPairPoint &c, const FurthestPairPoint &d, bool narrow)
{
    const auto ab_x = static_cast<std::int64_t>(b.first) - a.first;
    const auto ab_y = static_cast<std::int64_t>(b.second) - a.second;
    const auto cd_x = static_cast<std::int64_t>(d.first) - c.first;
    const auto cd_y = static_cast<std::int64_t>(d.second) - c.second;

    if (narrow)
    {
        const auto left = ab_x * cd_y;
        const auto right = ab_y * cd_x;
        return (left > right) - (left < right);
    }
    // 各積の大きさはuint64_tに収まる。差は求めず、積の順序だけ比較する。
    const auto left = FurthestPairMagnitude(ab_x) * FurthestPairMagnitude(cd_y);
    const auto right = FurthestPairMagnitude(ab_y) * FurthestPairMagnitude(cd_x);
    const bool left_negative = left != 0 && ((ab_x < 0) != (cd_y < 0));
    const bool right_negative = right != 0 && ((ab_y < 0) != (cd_x < 0));
    if (left_negative != right_negative)
    {
        return left_negative ? -1 : 1;
    }
    const int order = (left > right) - (left < right);
    return left_negative ? -order : order;
}

inline std::uint64_t FurthestPairDistance(FurthestPairPoint a, FurthestPairPoint b)
{
    const auto dx = FurthestPairMagnitude(static_cast<std::int64_t>(a.first) - b.first);
    const auto dy = FurthestPairMagnitude(static_cast<std::int64_t>(a.second) - b.second);
    const auto square_x = dx * dx;
    const auto squared = square_x + dy * dy;
    if (squared < square_x)
    {
        throw std::overflow_error("furthest_pair: squared distance exceeds uint64_t");
    }
    return squared;
}

// x座標を下位桁から順に整列する。最上位ビットを反転して符号順をそろえる。
inline void SortFurthestPairPoints(std::vector<FurthestPairPoint> &points)
{
    if (points.size() < 64)
    {
        std::ranges::sort(points, {}, &FurthestPairPoint::first);
        return;
    }
    std::vector<FurthestPairPoint> work(points.size());
    std::array<std::array<std::size_t, 256>, 4> counts{};
    const auto digit = [](FurthestPairPoint p, unsigned i)
    {
        return ((static_cast<std::uint32_t>(p.first) ^ 0x80000000u) >> (i * 8)) & 255u;
    };
    for (auto p : points)
    {
        for (unsigned i = 0; i < 4; ++i)
        {
            ++counts[i][digit(p, i)];
        }
    }
    for (unsigned i = 0; i < 4; ++i)
    {
        auto &count = counts[i];
        if (count[digit(points.front(), i)] == points.size())
        {
            continue;
        }
        std::size_t offset = 0;
        for (auto &c : count)
        {
            const auto size = c;
            c = offset;
            offset += size;
        }
        for (auto p : points)
        {
            work[count[digit(p, i)]++] = p;
        }
        points.swap(work);
    }
}

inline std::vector<FurthestPairPoint> FurthestPairHull(std::vector<FurthestPairPoint> &points, bool narrow)
{
    if (!std::ranges::is_sorted(points, {}, &FurthestPairPoint::first))
    {
        if (std::ranges::is_sorted(points.rbegin(), points.rend(), {}, &FurthestPairPoint::first))
        {
            std::reverse(points.begin(), points.end());
        }
        else
        {
            SortFurthestPairPoints(points);
        }
    }
    // 同じx座標を持つ点のうち、上下の端点だけが凸包の頂点になり得る。
    std::size_t size = 0;
    for (std::size_t i = 0; i < points.size();)
    {
        const auto [x, y] = points[i++];
        auto low = y, high = y;
        while (i < points.size() && points[i].first == x)
        {
            low = std::min(low, points[i].second);
            high = std::max(high, points[i].second);
            ++i;
        }
        points[size++] = {x, low};
        if (low != high)
        {
            points[size++] = {x, high};
        }
    }
    points.resize(size);
    if (points.size() <= 2)
    {
        return std::move(points);
    }
    std::vector<FurthestPairPoint> hull;
    hull.reserve(points.size() + 1);
    const auto append = [&](const FurthestPairPoint &point, std::size_t first)
    {
        while (hull.size() - first >= 2 &&
               FurthestPairCrossSign(hull[hull.size() - 2], hull.back(), hull.back(), point, narrow) <= 0)
        {
            hull.pop_back();
        }
        hull.push_back(point);
    };
    for (const auto &point : points)
    {
        append(point, 0);
    }
    const auto first = hull.size() - 1;
    for (auto i = points.size() - 1; i != 0; --i)
    {
        append(points[i - 1], first);
    }
    hull.pop_back();
    return hull;
}

inline FurthestPairResult FurthestPairAtLeastThree(std::span<const FurthestPairPoint> points)
{
    if (points.front() == points.back() &&
        std::all_of(points.begin() + 1, points.end() - 1, [&](auto p) { return p == points.front(); }))
    {
        return FurthestPairResult{0, 0, 1};
    }
    if (points.size() <= 16)
    {
        FurthestPairResult best{0, 0, 1};
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto d = FurthestPairDistance(points[i], points[j]);
                if (d > best.distance_squared)
                {
                    best = {d, j, i};
                }
            }
        }
        return best;
    }

    using Point = FurthestPairPoint;
    // 同じ並びを繰り返す両端を圧縮する。除く各点には1周期後に同じ点がある。
    const auto original = points;
    const auto redundant = [](auto first, auto last) -> std::size_t
    {
        const auto end = first + std::min<std::ptrdiff_t>(256, (last - first) / 2) + 1;
        const auto repeat = std::find(first + 1, end, *first);
        if (repeat == end)
        {
            return 0;
        }
        const auto same = [](Point a, Point b)
        {
            return (a.first == b.first) & (a.second == b.second);
        };
        return static_cast<std::size_t>(std::mismatch(repeat, last, first, same).first - repeat);
    };
    points = points.subspan(redundant(points.begin(), points.end()));
    points = points.first(points.size() - redundant(points.rbegin(), points.rend()));
    auto [xmin, ymin] = points.front();
    auto xmax = xmin, ymax = ymin;
    auto lo = points.front(), hi = lo, left = lo, right = lo;
    const auto sum = [](Point p) { return static_cast<std::int64_t>(p.first) + p.second; };
    const auto diff = [](Point p) { return static_cast<std::int64_t>(p.first) - p.second; };
    for (auto p : points)
    {
        xmin = std::min(xmin, p.first);
        xmax = std::max(xmax, p.first);
        ymin = std::min(ymin, p.second);
        ymax = std::max(ymax, p.second);
        if (sum(p) < sum(lo))
        {
            lo = p;
        }
        if (sum(p) > sum(hi))
        {
            hi = p;
        }
        if (diff(p) < diff(left))
        {
            left = p;
        }
        if (diff(p) > diff(right))
        {
            right = p;
        }
    }
    const auto gap = [](std::int32_t high, std::int32_t low)
    {
        return static_cast<std::uint64_t>(static_cast<std::int64_t>(high) - low);
    };
    const auto width = gap(xmax, xmin);
    const auto height = gap(ymax, ymin);
    auto best = FurthestPairDistance(lo, hi);
    const auto improve = [&](Point a, Point b)
    {
        const auto d = FurthestPairDistance(a, b);
        if (d > best)
        {
            best = d;
            lo = a;
            hi = b;
        }
    };
    improve(left, right);
    // 同じ距離の点対はどれを返してもよい。実在する対の距離は超えたときだけ更新する。
    // 幅・高さの下界には添字が付いていないので、そちらとは等しい場合も残す。
    const auto limit = std::max(best, std::max(width * width, height * height) - 1);
    std::vector<Point> candidates;
    candidates.reserve(points.size());
    for (auto [x, y] : points)
    {
        // 外接矩形の最遠の隅までの距離が上界になる。二乗が64ビットを超えれば候補に残す。
        const auto dx = std::max(gap(x, xmin), gap(xmax, x));
        const auto dy = std::max(gap(y, ymin), gap(ymax, y));
        const auto xx = dx * dx;
        const auto upper = xx + dy * dy;
        if ((upper > limit || upper < xx) && (candidates.empty() || candidates.back() != Point{x, y}))
        {
            candidates.emplace_back(x, y);
        }
    }
    if (candidates.size() <= 32)
    {
        for (std::size_t i = 1; i < candidates.size(); ++i)
        {
            for (std::size_t j = 0; j < i; ++j)
            {
                improve(candidates[i], candidates[j]);
            }
        }
    }
    else
    {
        const bool narrow = width * height <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        const auto hull = FurthestPairHull(candidates, narrow);
        const auto next = [&](std::size_t i)
        {
            return i + 1 == hull.size() ? 0 : i + 1;
        };
        std::size_t opposite = 1;
        for (std::size_t i = 0; i < hull.size(); ++i)
        {
            const auto j = next(i);
            auto after = next(opposite);
            while (FurthestPairCrossSign(hull[i], hull[j], hull[opposite], hull[after], narrow) > 0)
            {
                opposite = after;
                after = next(opposite);
            }
            // 直径の両端で接する2本の支持線を、片方が辺に重なるまで反時計回りに回す。
            // 両側で同時に辺に重なるときも、辺の始点同士が候補になる。
            improve(hull[i], hull[opposite]);
        }
    }
    auto a = static_cast<std::size_t>(std::find(original.begin(), original.end(), lo) - original.begin());
    auto b = static_cast<std::size_t>(std::find(original.begin(), original.end(), hi) - original.begin());
    return FurthestPairResult{best, std::min(a, b), std::max(a, b)};
}
} // namespace detail

inline std::optional<FurthestPairResult> furthest_pair(
    std::span<const std::pair<std::int32_t, std::int32_t>> points)
{
    if (points.size() < 2)
    {
        return std::nullopt;
    }
    if (points.size() == 2)
    {
        return FurthestPairResult{detail::FurthestPairDistance(points[0], points[1]), 0, 1};
    }
    return detail::FurthestPairAtLeastThree(points);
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
#include <utility>
#include <vector>

int main()
{
    int tests{};
    verify_in >> tests;
    std::vector<std::pair<std::int32_t, std::int32_t>> points;
    while (tests-- != 0)
    {
        int n{};
        verify_in >> n;
        points.resize(n);
        for (auto &[x, y] : points)
        {
            verify_in >> x >> y;
        }
        const auto answer = furthest_pair(points);
        verify_out << answer->first_index << ' ' << answer->second_index << '\n';
    }
}
