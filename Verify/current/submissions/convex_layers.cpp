#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 879f39f8f9f4825e12f7262389a245b788869df6281e9475c9e2f75d1c691ba6
// Verify: https://judge.yosupo.jp/problem/convex_layers
// Submission: https://judge.yosupo.jp/submission/425802

// Library: Geometry/Convex_Layers.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: M. H. Overmars, J. van Leeuwen, Maintenance of configurations in the plane
// (https://doi.org/10.1016/0022-0000(81)90012-X)。接線探索を含むコードは独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/convex_layers.md
//
// API一覧
// convex_layers(points): 凸包の境界上にあるすべての点を取り除く操作を繰り返し、各点の削除回を返す。
// 戻り値は入力順、最初の層は1。同じ座標の点は同じ層。辺上の点や一直線上の残点も同時に取り除く。
// x、yそれぞれの最大値と最小値の差は10^6以下。超える場合はoverflow_error。
// O(N log(N+1))時間・O(N)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <limits>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_CONVEX_LAYERS_DEFINED
#define SIRKIT_CONVEX_LAYERS_DEFINED

namespace detail
{
using ConvexLayerPoint = std::pair<std::int64_t, std::int64_t>;

inline std::int64_t layer_cross(const ConvexLayerPoint &a, const ConvexLayerPoint &b, const ConvexLayerPoint &c)
{
    return (b.first - a.first) * (c.second - a.second) - (b.second - a.second) * (c.first - a.first);
}

// 内部節の番号は右の子の開始位置、葉 i の番号は n+i。最大値は空の印に使う。
template <class Operation>
void with_layer_index(std::size_t count, Operation operation)
{
    if (count <= std::numeric_limits<std::uint32_t>::max() / 2)
    {
        operation.template operator()<std::uint32_t>();
    }
    else
    {
        operation.template operator()<std::size_t>();
    }
}

template <class Index>
class ConvexLayerHull
{
    static constexpr Index kNone = Index(-1);

    struct Link
    {
        Index prev = kNone, next = kNone;
    };

    // 左の鎖を a まで、右の鎖を b から使う。切り離した a の次と b の前を保存する。
    struct Bridge
    {
        Index a, b, after, before;
    };

    struct Node
    {
        Index first, last, left, right;
        Bridge lower, upper;
    };

    std::span<const ConvexLayerPoint> points_;
    std::vector<Link> lower_, upper_;
    std::vector<Node> tree_;
    Index n_, root_;

    Index First(Index node) const
    {
        return node < n_ ? tree_[node].first : node - n_;
    }

    Index Last(Index node) const
    {
        return node < n_ ? tree_[node].last : node - n_;
    }

    // x+εy で左右を厳密に分離する。分割位置 m での直線 ac と db の高さの差を比較する。
    // 傾きの分母を払うと定数項と ε の一次項だけが残る。
    template <int Direction>
    static bool AdvanceLeft(const ConvexLayerPoint &a, const ConvexLayerPoint &c, const ConvexLayerPoint &d,
                            const ConvexLayerPoint &b, const ConvexLayerPoint &m)
    {
        const auto ac = layer_cross(a, c, m), db = layer_cross(d, b, m);
        const auto ordinary = db * (c.first - a.first) - ac * (b.first - d.first);
        const auto diff = ordinary != 0 ? ordinary : db * (c.second - a.second) - ac * (b.second - d.second);
        return Direction * diff <= 0;
    }

    static Bridge Connect(std::vector<Link> &links, Index a, Index b)
    {
        const auto c = links[a].next, d = links[b].prev;
        links[a].next = b;
        links[b].prev = a;
        return {a, b, c, d};
    }

    template <int Direction>
    Bridge Join(std::vector<Link> &links, Index split, Index a, Index b) const
    {
        for (;;)
        {
            const auto c = links[a].next, d = links[b].prev;
            const bool left = c != kNone && Direction * layer_cross(points_[a], points_[c], points_[b]) >= 0;
            const bool right = d != kNone && Direction * layer_cross(points_[a], points_[d], points_[b]) >= 0;
            if (!left && !right)
            {
                return Connect(links, a, b);
            }
            // 両方進める場合も、分割位置で外側の支持線は反対側の鎖を切らない。
            if (left && (!right || AdvanceLeft<Direction>(points_[a], points_[c], points_[d], points_[b], points_[split - 1])))
            {
                a = c;
            }
            else
            {
                b = d;
            }
        }
    }

    Index Build(Index begin, Index end)
    {
        if (end == begin + 1)
        {
            return begin + n_;
        }
        const auto split = begin + (end - begin) / 2;
        auto &node = tree_[split];
        node.first = begin;
        node.last = end - 1;
        node.left = Build(begin, split);
        node.right = Build(split, end);
        node.lower = Join<1>(lower_, split, begin, end - 1);
        node.upper = Join<-1>(upper_, split, begin, end - 1);
        return split;
    }

    static Bridge Detach(Bridge bridge, std::vector<Link> &links, std::span<const std::size_t> layers, std::size_t layer)
    {
        links[bridge.a].next = bridge.after;
        links[bridge.b].prev = bridge.before;
        // 前の境界に残った点は引き続き境界にある。子を更新する前に接点の候補を控える。
        while (bridge.a != kNone && layers[bridge.a] == layer)
        {
            bridge.a = links[bridge.a].prev;
        }
        while (bridge.b != kNone && layers[bridge.b] == layer)
        {
            bridge.b = links[bridge.b].next;
        }
        return bridge;
    }

    template <int Direction>
    void Restore(Index split, std::vector<Link> &links, Bridge &old, Bridge start) const
    {
        if (start.a == old.a && start.b == old.b)
        {
            old = Connect(links, start.a, start.b);
            return;
        }
        old = Join<Direction>(links, split, start.a == kNone ? tree_[split].first : start.a,
                             start.b == kNone ? tree_[split].last : start.b);
    }

    Index EraseRange(Index id, std::span<const std::size_t> &sorted, std::span<const std::size_t> layers, std::size_t layer)
    {
        if (id >= n_)
        {
            sorted = sorted.subspan(1);
            return kNone;
        }
        auto &node = tree_[id];
        const auto lower = Detach(node.lower, lower_, layers, layer);
        const auto upper = Detach(node.upper, upper_, layers, layer);
        if (sorted.front() < id)
        {
            node.left = EraseRange(node.left, sorted, layers, layer);
        }
        if (!sorted.empty() && sorted.front() <= node.last)
        {
            node.right = EraseRange(node.right, sorted, layers, layer);
        }
        if (node.left == kNone)
        {
            return node.right;
        }
        if (node.right == kNone)
        {
            return node.left;
        }
        node.first = First(node.left);
        node.last = Last(node.right);
        Restore<1>(id, lower_, node.lower, lower);
        Restore<-1>(id, upper_, node.upper, upper);
        return id;
    }

public:
    explicit ConvexLayerHull(std::span<const ConvexLayerPoint> points)
        : points_(points), lower_(points.size()), upper_(points.size()), tree_(points.size()),
          n_(static_cast<Index>(points.size())), root_(Build(0, n_))
    {
    }

    void Boundary(std::vector<std::size_t> &boundary) const
    {
        auto a = First(root_), b = a;
        // 左端と右端は上下で共通なので、2本の鎖を同時に読み終える。
        while (a != kNone)
        {
            const auto point = std::min(a, b);
            boundary.push_back(point);
            if (a == point)
            {
                a = lower_[a].next;
            }
            if (b == point)
            {
                b = upper_[b].next;
            }
        }
    }

    void Erase(std::span<const std::size_t> sorted, std::span<const std::size_t> layers, std::size_t layer)
    {
        root_ = EraseRange(root_, sorted, layers, layer);
    }
};
} // namespace detail

inline std::vector<std::size_t> convex_layers(std::span<const std::pair<std::int64_t, std::int64_t>> points)
{
    if (points.empty())
    {
        return {};
    }

    const auto min_x = std::ranges::min_element(points, {}, &detail::ConvexLayerPoint::first)->first;
    const auto min_y = std::ranges::min_element(points, {}, &detail::ConvexLayerPoint::second)->second;
    constexpr std::uint64_t kMaxSpan = 1'000'000;
    const auto translate = [&](std::int64_t value, std::int64_t minimum)
    {
        const auto difference = static_cast<std::uint64_t>(value) - static_cast<std::uint64_t>(minimum);
        if (difference > kMaxSpan)
        {
            throw std::overflow_error("convex_layers: coordinate range is too wide");
        }
        return static_cast<std::int64_t>(difference);
    };

    // 各座標は平行移動後に20ビットに収まる。下位から10ビットずつ安定に整列する。
    std::vector<std::size_t> order(points.size()), rank(points.size());
    std::vector<detail::ConvexLayerPoint> unique;
    unique.reserve(points.size());
    {
        std::vector<std::uint64_t> keys(points.size());
        std::uint64_t bits = 0;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            keys[i] = (std::uint64_t(translate(points[i].first, min_x)) << 20) | std::uint64_t(translate(points[i].second, min_y));
            bits |= keys[i];
            order[i] = i;
        }
        for (unsigned shift = 0; shift < 40; shift += 10)
        {
            if (((bits >> shift) & 1023) == 0)
            {
                continue;
            }
            std::size_t counts[1024]{};
            for (auto key : keys)
            {
                ++counts[(key >> shift) & 1023];
            }
            std::size_t offset = 0;
            for (auto &count : counts)
            {
                count = std::exchange(offset, offset + count);
            }
            for (auto i : order)
            {
                rank[counts[(keys[i] >> shift) & 1023]++] = i;
            }
            order.swap(rank);
        }
        for (auto i : order)
        {
            const detail::ConvexLayerPoint point{keys[i] >> 20, keys[i] & ((1 << 20) - 1)};
            if (unique.empty() || unique.back() != point)
            {
                unique.push_back(point);
            }
            rank[i] = unique.size() - 1;
        }
    }

    // 最初の境界は整列済みの列から直接求め、木を作る点数を減らす。
    std::vector<std::size_t> layers(unique.size());
    auto &boundary = order;
    for (int sign : {1, -1})
    {
        boundary.clear();
        for (std::size_t i = 0; i < unique.size(); ++i)
        {
            while (boundary.size() >= 2 &&
                   sign * detail::layer_cross(unique[boundary[boundary.size() - 2]], unique[boundary.back()], unique[i]) < 0)
            {
                boundary.pop_back();
            }
            boundary.push_back(i);
        }
        for (auto i : boundary)
        {
            layers[i] = 1;
        }
    }

    // 先頭の層を0に、内点を1から順に番号付けする。
    std::size_t remaining = 0;
    for (std::size_t i = 0; i < unique.size(); ++i)
    {
        if (!layers[i])
        {
            unique[remaining++] = unique[i];
            layers[i] = remaining;
        }
        else
        {
            layers[i] = 0;
        }
    }
    for (auto &i : rank)
    {
        i = layers[i];
    }
    if (remaining)
    {
        unique.resize(remaining);
        auto inner = std::span(layers).subspan(1, remaining);
        std::ranges::fill(inner, 0);
        detail::with_layer_index(remaining, [&]<class Index>()
        {
            detail::ConvexLayerHull<Index> hull(unique);
            for (std::size_t layer = 2; ; ++layer)
            {
                boundary.clear();
                hull.Boundary(boundary);
                for (auto point : boundary)
                {
                    inner[point] = layer;
                }
                remaining -= boundary.size();
                if (!remaining)
                {
                    break;
                }
                hull.Erase(boundary, inner, layer);
            }
        });
    }
    layers[0] = 1;
    for (auto &i : rank)
    {
        i = layers[i];
    }
    return rank;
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
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<std::pair<std::int64_t, std::int64_t>> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    for (const auto layer : sirkit::convex_layers(points))
    {
        verify_out << layer << '\n';
    }
}
