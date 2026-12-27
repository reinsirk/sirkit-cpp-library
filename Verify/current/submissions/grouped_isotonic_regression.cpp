#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 3da28ddcf920c7fe85143f75f26127d80178e2970026516fea95b8fa4136abb4
// Verify: https://atcoder.jp/contests/abc490/tasks/abc490_g
// Submission: https://atcoder.jp/contests/abc490/submissions/81725532

// Library: Algorithm/Grouped_Isotonic_Regression.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（複数の観測値に対するPAVA）: https://atcoder.jp/contests/abc490/editorial/30205
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/grouped_isotonic_regression.md
//
// API一覧
// GroupedIsotonicL1(groups={}): 空でないint64_tの列を組ごとに整列し、繰り返し使えるよう保持する。
// size(), empty(): 登録した組数と空判定。O(1)時間。コピーは独立、移動元は空。
// GroupedIsotonicL1::Term{group,shift=0}: 0始まりの組番号と全観測値に加えるint64_tの定数。同じ組を再利用できる。
// fit(terms): 各項に1つの値を割り当て、非減少の制約下で絶対誤差の総和を最小にする。
//   Result{cost,values}は最小費用uint64_tと各位置で最小の最適解int64_t列。空の照会も可。
// minimum_cost(terms): 最小費用だけを返す。平行移動や費用が範囲を超えるとoverflow_error。
// 通常版は空の組をinvalid_argument、組番号の範囲外をout_of_rangeで拒否。
// 照会の観測数がINT64_MAXを超えるとlength_error。構築時も組単独の費用が範囲を超えるとoverflow_error。
// 登録観測数Nで構築O(1+N log(N+1))時間・O(N+1)領域。照会の項数k、最長の組の長さmとして
//   64ビット固定で照会O(1+k log(m+1))時間・O(k+1)追加領域。少数の項は中央値を使うPAVAで処理。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GROUPED_ISOTONIC_L1_DEFINED
#define SIRKIT_GROUPED_ISOTONIC_L1_DEFINED

namespace detail
{
inline std::int64_t grouped_isotonic_size(std::int64_t total, std::size_t n)
{
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() - total))
    {
        throw std::length_error("GroupedIsotonicL1: too many observations");
    }
    return total + static_cast<std::int64_t>(n);
}
} // namespace detail

class GroupedIsotonicL1
{
public:
    struct Term
    {
        std::size_t group;
        std::int64_t shift = 0;
    };

    struct Result
    {
        std::uint64_t cost;
        std::vector<std::int64_t> values;
    };

    explicit GroupedIsotonicL1(std::vector<std::vector<std::int64_t>> groups = {})
    {
        groups_.reserve(groups.size());
        for (auto &samples : groups)
        {
            groups_.emplace_back(std::move(samples));
        }
    }

    GroupedIsotonicL1(const GroupedIsotonicL1 &) = default;

    GroupedIsotonicL1(GroupedIsotonicL1 &&other) noexcept
    {
        groups_.swap(other.groups_);
    }

    GroupedIsotonicL1 &operator=(GroupedIsotonicL1 other) noexcept
    {
        groups_.swap(other.groups_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return groups_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return groups_.empty();
    }

    [[nodiscard]] Result fit(std::span<const Term> terms) const
    {
        Result result{0, std::vector<std::int64_t>(terms.size())};
        result.cost = solve(terms, result.values);
        return result;
    }

    [[nodiscard]] std::uint64_t minimum_cost(std::span<const Term> terms) const
    {
        return solve(terms, {});
    }

private:
    using Value = std::int64_t;
    using Cost = std::uint64_t;
    static constexpr std::size_t kSmall = 16;

    static Cost add(Cost a, Cost b)
    {
        if (b > std::numeric_limits<Cost>::max() - a)
        {
            throw std::overflow_error("GroupedIsotonicL1: cost overflow");
        }
        return a + b;
    }

    struct Group
    {
        std::vector<Value> x;
        std::vector<Cost> prefix;
        Cost base = 0;

        explicit Group(std::vector<Value> samples) : x(std::move(samples)), prefix(x.size() + 1)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (x.empty())
            {
                throw std::invalid_argument("GroupedIsotonicL1: empty group");
            }
#endif
            if (!std::is_sorted(x.begin(), x.end()))
            {
                std::sort(x.begin(), x.end());
            }
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                prefix[i + 1] = prefix[i] + static_cast<Cost>(x[i]);
            }
            // 両端から対にする。各対は2点の間ならどこでも差が最小費用となる。
            for (std::size_t i = 0; i < x.size() / 2; ++i)
            {
                base = add(base, static_cast<Cost>(x[x.size() - 1 - i]) - static_cast<Cost>(x[i]));
            }
        }

        Value median(Value shift) const
        {
            if ((shift > 0 && x.back() > std::numeric_limits<Value>::max() - shift) ||
                (shift < 0 && x.front() < std::numeric_limits<Value>::min() - shift))
            {
                throw std::overflow_error("GroupedIsotonicL1: shifted sample overflow");
            }
            return x[(x.size() - 1) / 2] + shift;
        }

        Cost loss(Value shift, Value center, Value fitted) const
        {
            if (center == fitted)
            {
                return base;
            }
            const bool right = center < fitted;
            const Cost gap = right ? static_cast<Cost>(fitted) - static_cast<Cost>(center)
                                   : static_cast<Cost>(center) - static_cast<Cost>(fitted);
            const std::size_t half = x.size() / 2;
            const auto middle = x.end() - half;
            const auto less = [shift](Value value, Value query) { return value + shift < query; };
            // fitted が各対の区間からはみ出した長さを足す。該当部分は片方の半分の中で連続する。
            const std::size_t first = right ? x.size() - half
                                            : std::lower_bound(x.begin(), x.begin() + half, fitted, less) - x.begin();
            const std::size_t last = right ? std::lower_bound(middle, x.end(), fitted, less) - x.begin() : half;
            const auto count = last - first;
            // 反対側の半分だけでも count * gap の費用がかかる。以下の差はこの積以下。
            if (count != 0 && gap > std::numeric_limits<Cost>::max() / count)
            {
                throw std::overflow_error("GroupedIsotonicL1: cost overflow");
            }
            const Cost target = (static_cast<Cost>(fitted) - static_cast<Cost>(shift)) * count;
            const Cost observed = prefix[last] - prefix[first];
            const Cost excess = right ? target - observed : observed - target;
            return add(add(base, (x.size() % 2) * gap), add(excess, excess));
        }
    };
    std::vector<Group> groups_;

    struct View
    {
        const Group *group;
        Value shift, center;
    };

    // 2列なら、先頭 rank 個に左の列を何個含めるかだけを二分探索する。
    static Value select_pair(const View &left, const View &right, std::size_t rank)
    {
        const auto &x = left.group->x;
        const auto &y = right.group->x;
        std::size_t lo = rank - std::min(rank, y.size());
        std::size_t hi = std::min(rank, x.size());
        while (lo < hi)
        {
            const auto i = std::midpoint(lo, hi);
            if (x[i] + left.shift < y[rank - i - 1] + right.shift)
            {
                lo = i + 1;
            }
            else
            {
                hi = i;
            }
        }
        // 左の中央値が右より大きいときだけ呼ぶ。先頭 rank 個に右の最小値が必ず入る。
        const auto last = y[rank - lo - 1] + right.shift;
        return lo == 0 ? last : std::max(x[lo - 1] + left.shift, last);
    }

    // 併合する列は2本以上。rank > 1 なら、捨てる最後の値も厳密に rank 番目より前に置ける。
    static Value select(std::span<const View> views, std::int64_t total)
    {
        auto rank = static_cast<Cost>(total / 2 + total % 2);
        if (views.size() == 2)
        {
            return select_pair(views[0], views[1], static_cast<std::size_t>(rank));
        }
        std::array<std::size_t, kSmall> start{};
        // ほかの列を全て前に置いても順位に届かない部分は、最初にまとめて除く。
        const auto keep = static_cast<Cost>(total) - rank + 1;
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            const auto size = views[i].group->x.size();
            if (size > keep)
            {
                start[i] = static_cast<std::size_t>(size - keep);
                rank -= start[i];
                break;
            }
        }
        for (;;)
        {
            const auto step = std::max<Cost>(1, rank / views.size());
            Value best = std::numeric_limits<Value>::max();
            std::size_t chosen = 0;
            for (std::size_t i = 0; i < views.size(); ++i)
            {
                const auto &x = views[i].group->x;
                if (step <= x.size() - start[i])
                {
                    const auto value = x[start[i] + step - 1] + views[i].shift;
                    if (value <= best)
                    {
                        best = value;
                        chosen = i;
                    }
                }
            }
            if (step == rank)
            {
                return best;
            }
            start[chosen] += static_cast<std::size_t>(step);
            rank -= step;
        }
    }

    static Cost pava(std::span<const View> views, std::span<Value> values)
    {
        struct Block
        {
            std::size_t first;
            std::int64_t count;
            Value center;
        };
        std::array<Block, kSmall> blocks;
        std::size_t top = 0;
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            Block cur{i, static_cast<std::int64_t>(views[i].group->x.size()), views[i].center};
            // 中央値が連続して下がる間は、まとめて1回だけ併合後の中央値を求める。
            while (i + 1 < views.size() && views[i].center > views[i + 1].center)
            {
                cur.count += static_cast<std::int64_t>(views[++i].group->x.size());
            }
            if (i != cur.first)
            {
                cur.center = select(views.subspan(cur.first, i + 1 - cur.first), cur.count);
            }
            while (top && blocks[top - 1].center > cur.center)
            {
                const auto &left = blocks[--top];
                cur.first = left.first;
                cur.count += left.count;
                cur.center = select(views.subspan(cur.first, i + 1 - cur.first), cur.count);
            }
            blocks[top++] = cur;
        }
        Cost cost = 0;
        std::size_t end = views.size();
        while (top)
        {
            const auto &block = blocks[--top];
            while (end > block.first)
            {
                const auto &view = views[--end];
                cost = add(cost, view.group->loss(view.shift, view.center, block.center));
                if (!values.empty())
                {
                    values[end] = block.center;
                }
            }
        }
        return cost;
    }

    struct Window
    {
        std::size_t first, last, pivot;
    };

    static Cost constant_fit(std::span<const View> views, std::span<Value> values, Value center)
    {
        std::fill(values.begin(), values.end(), center);
        Cost cost = 0;
        for (const auto &view : views)
        {
            cost = add(cost, view.group->loss(view.shift, view.center, center));
        }
        return cost;
    }

    // 値が mid 以下になる接頭辞のうち、傾きの和が最大となる最長のものを選ぶ。
    static Cost divide(std::span<const View> views, std::span<Value> values, Value lo, Value hi,
                       std::span<Window> windows, bool try_shrink = true)
    {
        if (lo == hi)
        {
            return constant_fit(views, values, lo);
        }
        if (views.size() <= kSmall)
        {
            return pava(views, values);
        }
        auto mid = std::midpoint(lo, hi);
        Value slope = 0, best = 0;
        std::size_t split = 0;
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            const auto &[group, shift, center] = views[i];
            if (windows.empty())
            {
                slope += center <= mid ? 1 : -1;
            }
            else
            {
                const auto &x = group->x;
                auto &w = windows[i];
                const auto at = std::upper_bound(x.begin() + w.first, x.begin() + w.last, mid,
                                                 [shift](Value query, Value value) { return query < value + shift; });
                slope += static_cast<Value>(at - x.begin()) - static_cast<Value>(x.end() - at);
                w.pivot = static_cast<std::size_t>(at - x.begin());
            }
            if (slope >= best)
            {
                best = slope;
                split = i + 1;
            }
        }
        // 各項は片側だけへ進む。中央値を絞るたびに、次に二分探索する範囲も狭くなる。
        for (std::size_t i = 0; i < windows.size(); ++i)
        {
            (i < split ? windows[i].last : windows[i].first) = windows[i].pivot;
        }
        // 項が全て片側に残ったら、次の観測値まで境界を進めても答えは変わらない。
        // 幅の広い部分だけで試し、項を分けられるまでは再び走査しない。
        const bool divided = split != 0 && split != views.size();
        if (!windows.empty() && try_shrink && !divided && static_cast<Cost>(hi) - static_cast<Cost>(lo) > (Cost{1} << 31))
        {
            const bool left = split != 0;
            Value bound = left ? lo : hi;
            for (std::size_t i = 0; i < views.size(); ++i)
            {
                if (const auto &w = windows[i]; w.first != w.last)
                {
                    const auto &view = views[i];
                    const auto value = view.group->x[left ? w.last - 1 : w.first] + view.shift;
                    bound = left ? std::max(bound, value) : std::min(bound, value);
                }
            }
            mid = left ? bound : bound - 1;
        }
        const auto pivot = windows.empty() ? 0 : split;
        const auto offset = values.empty() ? 0 : split;
        Cost cost = 0;
        if (split != 0)
        {
            cost = divide(views.first(split), values.first(offset), lo, mid, windows.first(pivot), divided);
        }
        if (split != views.size())
        {
            cost = add(cost, divide(views.subspan(split), values.subspan(offset), mid + 1, hi, windows.subspan(pivot), divided));
        }
        return cost;
    }

    Cost solve(std::span<const Term> terms, std::span<Value> values) const
    {
        std::array<View, kSmall> small;
        std::vector<View> large;
        if (terms.size() > kSmall)
        {
            large.resize(terms.size());
        }
        std::span<View> views = large.empty() ? std::span<View>(small).first(terms.size()) : std::span<View>(large);
        Value total = 0;
        bool sorted = true;
        Value lo = std::numeric_limits<Value>::max(), hi = std::numeric_limits<Value>::min();
        for (std::size_t i = 0; i < terms.size(); ++i)
        {
            const auto [id, shift] = terms[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (id >= size())
            {
                throw std::out_of_range("GroupedIsotonicL1: group out of range");
            }
#endif
            const auto &group = groups_[id];
            total = detail::grouped_isotonic_size(total, group.x.size());
            const Value center = group.median(shift);
            views[i] = {&group, shift, center};
            sorted = sorted && hi <= center;
            lo = std::min(lo, center);
            hi = std::max(hi, center);
        }
        if (sorted)
        {
            Cost cost = 0;
            for (std::size_t i = 0; i < views.size(); ++i)
            {
                cost = add(cost, views[i].group->base);
                if (!values.empty())
                {
                    values[i] = views[i].center;
                }
            }
            return cost;
        }
        // 端の組だけで全体の下側中央値を決められ、残りの観測値が全て逆側にある場合。
        const auto &first = views.front(), &last = views.back();
        const auto half = static_cast<Cost>(total) / 2;
        const auto rank = (static_cast<Cost>(total) - 1) / 2;
        if (first.group->x.size() > half)
        {
            const auto lower = first.group->x[first.group->x.size() - half - 1] + first.shift;
            if (std::all_of(views.begin() + 1, views.end(), [lower](const View &v) {
                    return v.group->x.back() + v.shift <= lower;
                }))
            {
                return constant_fit(views, values, lower);
            }
        }
        else if (last.group->x.size() > rank)
        {
            const auto upper = last.group->x[rank] + last.shift;
            if (std::all_of(views.begin(), views.end() - 1, [upper](const View &v) {
                    return v.group->x.front() + v.shift >= upper;
                }))
            {
                return constant_fit(views, values, upper);
            }
        }
        if (large.empty())
        {
            return pava(views, values);
        }
        std::vector<Window> windows;
        if (static_cast<Cost>(total) > terms.size())
        {
            windows.reserve(views.size());
            for (const auto &view : views)
            {
                windows.push_back({0, view.group->x.size(), 0});
            }
        }
        return divide(views, values, lo, hi, windows);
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

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::array<std::vector<std::int64_t>, 8> by_color;
    for (int i = 0; i < n; ++i)
    {
        int x{}, color{};
        verify_in >> x >> color;
        by_color[color - 1].push_back(x);
    }
    std::vector<std::vector<std::int64_t>> groups;
    std::vector<int> sizes;
    for (auto &x : by_color)
    {
        if (!x.empty())
        {
            std::sort(x.begin(), x.end());
            for (int i = 0; i < static_cast<int>(x.size()); ++i)
            {
                x[i] -= i;
            }
            sizes.push_back(static_cast<int>(x.size()));
            groups.push_back(std::move(x));
        }
    }
    const sirkit::GroupedIsotonicL1 model(std::move(groups));
    std::vector<std::size_t> order(model.size());
    std::iota(order.begin(), order.end(), 0);
    std::vector<sirkit::GroupedIsotonicL1::Term> terms(order.size());
    auto answer = std::numeric_limits<std::uint64_t>::max();
    do
    {
        int offset = 0;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            terms[i] = {order[i], -offset};
            offset += sizes[order[i]];
        }
        answer = std::min(answer, model.minimum_cost(terms));
    } while (std::next_permutation(order.begin(), order.end()));
    verify_out << answer << '\n';
}
