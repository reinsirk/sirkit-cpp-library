#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 157c1c9d8da8ab53c59d3a848f168aa3ac9d29cb64b499a8674434ed16fe5372
// Verify: https://onlinejudge.u-aizu.ac.jp/problems/1394
// Submission: https://onlinejudge.u-aizu.ac.jp/solutions/problem/1394/review/11875838/reinsirk/C++23

// Library: Geometry/Polygon_Area_Bisectors.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（面積を二等分する直線）: https://info.atcoder.jp/entry/algorithm_lectures/convex_polygon
// 参考（指定点）: https://codeforces.com/problemset/problem/799/G
// 参考（弦の長さ）: https://judge.u-aizu.ac.jp/onlinejudge/description.jsp?id=1394
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/polygon_area_bisectors.md
//
// API一覧
// PolygonAreaBisectors(vertices): 正の面積を持つ凸多角形を周回順に渡す。O(n)時間・領域。
// Pointはpair<int64_t,int64_t>。頂点と照会点の座標は絶対値10^9以下。時計回り・辺上の中間点も可。
// 同じ点を続けたり、末尾に先頭を重ねたりしない。size()は頂点数。コピーはO(1)、移動元は空。
// bisect(p): pを通り面積を二等分する直線と境界の交点を1組返す。点は外部でもよい。O(log n)時間。
// BoundaryPoint{edge,ratio}: 0始まりの頂点edgeから次の頂点までの比。position(point)で座標を得る。
// length_range(): 面積を二等分するすべての弦の最小長と最大長を返す。O(n)時間。
// 比・座標・長さはlong doubleの近似値。各照会の追加領域はO(1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_POLYGON_AREA_BISECTORS_DEFINED
#define SIRKIT_POLYGON_AREA_BISECTORS_DEFINED

class PolygonAreaBisectors
{
public:
    using Point = std::pair<std::int64_t, std::int64_t>;
    struct BoundaryPoint
    {
        std::size_t edge;
        long double ratio;
    };

    explicit PolygonAreaBisectors(std::span<const Point> vertices)
        : data_(std::make_shared<const Data>(vertices))
    {
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return data_ ? data_->v.size() : 0;
    }

    [[nodiscard]] std::pair<long double, long double> position(BoundaryPoint p) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (p.edge >= size() || !(0 <= p.ratio && p.ratio <= 1))
        {
            throw std::out_of_range("PolygonAreaBisectors: boundary point");
        }
#endif
        const auto &a = data_->v[p.edge];
        const auto &b = data_->v[data_->next(p.edge)];
        return {a.first + p.ratio * (b.first - a.first), a.second + p.ratio * (b.second - a.second)};
    }

    // 両端を境界に沿って進め、どちらかが頂点に達した弦だけを記録する。
    // 最後の弦は最初の弦の逆向き。符号が単調でなくても異符号の区間を半減できる。
    [[nodiscard]] std::pair<BoundaryPoint, BoundaryPoint> bisect(Point p) const
    {
        CheckCoordinate(p);
        const auto &events = Events();
        std::size_t lo = 0, hi = events.size() - 1;
        auto left = data_->side(events.front(), p);
        if (left == 0)
        {
            return events.front().chord();
        }
        auto right = -left;
        while (hi - lo > 1)
        {
            const auto mid = (lo + hi) / 2;
            const auto value = data_->side(events[mid], p);
            if (value == 0)
            {
                return events[mid].chord();
            }
            if ((value < 0) == (left < 0))
            {
                lo = mid;
                left = value;
            }
            else
            {
                hi = mid;
                right = value;
            }
        }
        return data_->between(events[lo], events[hi], p,
                              events[lo].normalize(left), events[hi].normalize(right));
    }

    [[nodiscard]] std::pair<long double, long double> length_range() const
    {
        const auto &events = Events();
        Real minimum = std::numeric_limits<Real>::max(), maximum = 0;
        auto d = data_->direction(events.front());
        for (std::size_t k = 1; k < events.size(); ++k)
        {
            const auto &e = events[k - 1];
            const auto length = Norm(d);
            minimum = std::min(minimum, length);
            maximum = std::max(maximum, length);
            const auto other = data_->direction(events[k]);
            data_->shorten(e, d, other, minimum);
            d = other;
        }
        return {minimum, maximum};
    }

private:
    using Int = std::int64_t;
    using Real = long double;
    using Vector = std::pair<Real, Real>;

    static void CheckCoordinate([[maybe_unused]] Point p)
    {
#ifndef SKIP_RUNTIME_CHECKS
        constexpr Int limit = 1000000000;
        if (p.first < -limit || p.first > limit || p.second < -limit || p.second > limit)
        {
            throw std::out_of_range("PolygonAreaBisectors: coordinate");
        }
#endif
    }

    static Point Subtract(Point a, Point b)
    {
        return {a.first - b.first, a.second - b.second};
    }

    static Int Det(Point a, Point b)
    {
        return a.first * b.second - a.second * b.first;
    }

    static Int Turn(Point p, Point a, Point b)
    {
        return Det(Subtract(a, p), Subtract(b, p));
    }

    static Real Norm(Vector u)
    {
        return std::sqrt(u.first * u.first + u.second * u.second);
    }

    // 重みと外積の積を加えてから丸める。二等分線に極めて近い照会点でも符号が変わらない。
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Sum = __int128_t;
#else
    using Sum = Real;
#endif
    static Sum WeightedSum(Int x, Int y, Int a, Int b)
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        return static_cast<Sum>(x) * a + static_cast<Sum>(y) * b;
#else
        using Word = std::uint64_t;
        struct Wide
        {
            Word high, low;
            Wide negate() const { return {~high + (low == 0), Word{0} - low}; }
        };
        const auto product = [](Int value, Int weight)
        {
            constexpr auto mask = Word{0xffffffff};
            const auto u = static_cast<Word>(std::abs(value)), v = static_cast<Word>(weight);
            const auto low = (u & mask) * (v & mask);
            const auto mid = (u >> 32) * (v & mask) + (low >> 32);
            const auto top = (u & mask) * (v >> 32) + (mid & mask);
            const Wide result{(u >> 32) * (v >> 32) + (mid >> 32) + (top >> 32),
                              (top << 32) | (low & mask)};
            return value < 0 ? result.negate() : result;
        };
        const auto l = product(x, a), r = product(y, b);
        const auto low = l.low + r.low;
        const Wide sum{l.high + r.high + (low < l.low), low};
        const bool negative = (sum.high >> 63) != 0;
        const auto magnitude = negative ? sum.negate() : sum;
        const Real result = static_cast<Real>(magnitude.high) * 0x1p64L + magnitude.low;
        return negative ? -result : result;
#endif
    }

    struct Event
    {
        std::size_t i, j;
        Int a, b;
        bool second;

        Real normalize(Sum value) const
        {
            return b == 0 ? static_cast<Real>(value) : static_cast<Real>(value) / (static_cast<Real>(a) + b);
        }

        Real mix(Int x, Int y) const
        {
            return static_cast<Real>(WeightedSum(x, y, a, b)) / (static_cast<Real>(a) + b);
        }

        std::pair<BoundaryPoint, BoundaryPoint> chord() const
        {
            const Real t = b / (static_cast<Real>(a) + b);
            return {{i, second ? 0 : t}, {j, second ? t : 0}};
        }
    };

    struct Data
    {
        std::vector<Point> v;
        std::vector<Event> events;

        std::size_t next(std::size_t i) const
        {
            return i + 1 == v.size() ? 0 : i + 1;
        }

#ifndef SKIP_RUNTIME_CHECKS
        void validate() const
        {
            for (auto p : v)
            {
                CheckCoordinate(p);
            }
            int sign = 0;
            std::size_t changes = 0;
            for (std::size_t i = 0; i < v.size(); ++i)
            {
                const auto a = v[i], b = v[next(i)], c = v[next(next(i))];
                const bool change = (a < b) != (b < c);
                changes += change;
                const auto turn = Turn(a, b, c);
                const auto side = (turn > 0) - (turn < 0);
                if (a == b || (side == 0 && change) || side * sign < 0)
                {
                    throw std::invalid_argument("PolygonAreaBisectors: expected convex polygon");
                }
                if (side != 0)
                {
                    sign = side;
                }
            }
            if (changes != 2)
            {
                throw std::invalid_argument("PolygonAreaBisectors: expected one circuit");
            }
        }
#endif
        explicit Data(std::span<const Point> vertices) : v(vertices.begin(), vertices.end())
        {
#ifndef SKIP_RUNTIME_CHECKS
            validate();
#endif
            const auto n = v.size();
            std::vector<Int> prefix(n);
            for (std::size_t i = 1; i + 1 < n; ++i)
            {
                prefix[i + 1] = prefix[i] + Turn(v[0], v[i], v[i + 1]);
            }
            const auto total = std::abs(prefix.back());
            const auto difference = [&](std::size_t i, std::size_t j)
            {
                const auto end = j == n ? 0 : j;
                const auto area = std::abs((j == n ? prefix.back() : prefix[j]) - prefix[i] -
                                           Turn(v[0], v[i], v[end]));
                return area - (total - area);
            };
            events.reserve(n + 1);
            std::size_t i = 0, j = 1;
            while (difference(0, j + 1) <= 0)
            {
                ++j;
            }
            events.push_back({0, j, difference(0, j + 1), -difference(0, j), true});
            while (j < n)
            {
                const auto to = next(j);
                const auto d = difference(i + 1, j + 1);
                if (d > 0)
                {
                    ++i;
                    events.push_back({i, j, d, -difference(i, j), true});
                }
                else if (d < 0)
                {
                    ++j;
                    events.push_back({i, to, -d, difference(i, j), false});
                }
                else
                {
                    ++i;
                    ++j;
                    events.push_back({i, to, 1, 0, true});
                }
            }
        }

        Sum side(const Event &e, Point p) const
        {
            const auto a = v[e.i], b = v[e.j];
            const auto start = Turn(p, a, b);
            if (e.b == 0)
            {
                return start;
            }
            const auto end = e.second ? Turn(p, a, v[next(e.j)]) : Turn(p, v[next(e.i)], b);
            return WeightedSum(start, end, e.a, e.b);
        }

        Vector direction(const Event &e) const
        {
            const auto start = Subtract(v[e.j], v[e.i]);
            const auto end = e.second ? Subtract(v[next(e.j)], v[e.i]) : Subtract(v[e.j], v[next(e.i)]);
            return {e.mix(start.first, end.first), e.mix(start.second, end.second)};
        }

        // 2辺上の端点をA,Bとする。前の弦から次の弦までAをsだけ進めると、
        // 面積一定の条件によりBの進みは s*h1 / ((1-s)*h0+s*h1) となる。
        // h0,h1はそれぞれのAと、Bの載る辺から作る三角形の面積の2倍。
        // 二等分線が辺と重なることはないのでh0,h1は正。r=s/(1-s)の二次式では
        // 定数項と二次の係数が異符号になり、正の根がちょうど1個ある。
        std::pair<BoundaryPoint, BoundaryPoint> between(const Event &e, const Event &f, Point p,
                                                        Real left, Real right) const
        {
            const auto a = v[e.i], b = v[e.j], c = v[next(e.i)], d = v[next(e.j)];
            const auto [x, y] = e.chord();
            const auto [z, w] = f.chord();
            const Real x0 = x.ratio, y0 = y.ratio;
            const Real x1 = e.i == f.i ? z.ratio : 1, y1 = e.j == f.j ? w.ratio : 1;
            const Real ha = std::abs(Turn(a, b, d)), hc = std::abs(Turn(c, b, d));
            const Real h0 = std::lerp(ha, hc, x0), h1 = std::lerp(ha, hc, x1);
            const Real ab = Turn(p, a, b), ad = Turn(p, a, d), cb = Turn(p, c, b), cd = Turn(p, c, d);
            const auto cross = [&](Real u, Real t)
            {
                return std::lerp(std::lerp(ab, cb, u), std::lerp(ad, cd, u), t);
            };
            const Real a2 = h1 * right, a0 = h0 * left;
            const Real a1 = h1 * cross(x0, y1) + h0 * cross(x1, y0);
            const auto root = std::sqrt(a1 * a1 - 4 * a0 * a2);
            const auto q = -(a1 + std::copysign(root, a1)) / 2;
            const auto r = q * a2 > 0 ? q / a2 : a0 / q;
            const auto s = r / (1 + r), t = r * h1 / (h0 + r * h1);
            return {{e.i, std::lerp(x0, x1, s)}, {e.j, std::lerp(y0, y1, t)}};
        }

        // 弦の方向と2辺の単位方向ベクトルの差が直交するところで長さは最小。
        // 端点から反対の辺への距離の積は一定なので、支持直線の交点を求めずに済む。
        void shorten(const Event &e, Vector from, Vector to, Real &minimum) const
        {
            const auto a = v[e.i], b = v[e.j], c = v[next(e.i)], d = v[next(e.j)];
            const auto u = Subtract(c, a), w = Subtract(d, b);
            const auto lu = Norm(u), lw = Norm(w);
            const Real dot = u.first * w.first + u.second * w.second;
            Vector axis{u.first / lu - w.first / lw, u.second / lu - w.second / lw};
            if (dot > 0)
            {
                axis = {u.second / lu + w.second / lw, -u.first / lu - w.first / lw};
            }
            const auto projection = [&](Vector x) { return x.first * axis.first + x.second * axis.second; };
            if (projection(from) * projection(to) > 0)
            {
                return;
            }
            const auto twice_sine = dot > 0 ? 2.0L * std::abs(Det(u, w)) / (lu * lw * Norm(axis)) : Norm(axis);
            const auto h = Turn(a, c, b), k = Turn(b, d, a);
            const auto first = e.second ? e.mix(h, Turn(a, c, d)) : static_cast<Real>(h);
            const auto second = e.second ? static_cast<Real>(k) : e.mix(k, Turn(b, d, c));
            const auto length = 2 * std::sqrt(std::abs(first * second) / (lu * lw)) / twice_sine;
            minimum = std::min(minimum, length);
        }
    };

    std::shared_ptr<const Data> data_;

    const std::vector<Event> &Events() const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!data_)
        {
            throw std::logic_error("PolygonAreaBisectors: moved-from object");
        }
#endif
        return data_->events;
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
    int n = 0;
    verify_in >> n;
    std::vector<sirkit::PolygonAreaBisectors::Point> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    const sirkit::PolygonAreaBisectors polygon(points);
    const auto [shortest, longest] = polygon.length_range();
    verify_out.fixed(15) << shortest << '\n' << longest << '\n';
}
