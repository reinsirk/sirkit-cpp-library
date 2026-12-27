// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/LIS_Point_Replacements.cpp
// 参考（変更位置の左右の最長増加部分列）: https://atcoder.jp/contests/abc360/editorial/10433
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/lis_point_replacements.md
//
// API一覧
// lis_point_replacement_lengths<Strict=true>(values,replacements): 置換ごとの最長増加部分列の長さを返す。
// Strict=falseで非減少。各(0始まりの位置,新しい値)は元の列への独立な変更。入力は変更しない。
// 長さnの整数列とq組の置換はサイズを持つランダムアクセス範囲。整数はboolを除く64ビット以下。
// 元の最長増加部分列の長さをLとする。O(1+(n+q)log(L+2))時間、O(1+n+q)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_LIS_POINT_REPLACEMENTS_DEFINED
#define SIRKIT_LIS_POINT_REPLACEMENTS_DEFINED

namespace detail
{
template <class T>
concept LISReplacementInteger = std::integral<T> && !std::same_as<std::remove_cv_t<T>, bool> &&
                                sizeof(T) <= sizeof(std::uint64_t);

template <class Range>
concept LISReplacementRange = std::ranges::random_access_range<const Range> && std::ranges::sized_range<const Range>;

template <class T>
using LISReplacementWide = std::conditional_t<std::is_signed_v<T>, std::int64_t, std::uint64_t>;

template <bool Strict, class A, class B>
bool lis_replacement_precedes(A a, B b)
{
    const auto x = static_cast<LISReplacementWide<A>>(a);
    const auto y = static_cast<LISReplacementWide<B>>(b);
    if constexpr (Strict)
    {
        return std::cmp_less(x, y);
    }
    else
    {
        return std::cmp_less_equal(x, y);
    }
}

template <bool Strict, class Index, class Sequence, class Replacements>
std::vector<std::size_t> lis_replacement_batch(const Sequence &values, const Replacements &replacements,
                                               auto value_count, auto edit_count)
{
    using Value = std::ranges::range_value_t<const Sequence>;
    using Edit = std::ranges::range_value_t<const Replacements>;
    const auto checked_size = [](auto size)
    {
        if (size > std::vector<std::size_t>().max_size())
        {
            throw std::length_error("lis_point_replacement_lengths: input too long");
        }
        return static_cast<std::size_t>(size);
    };
    const auto n = checked_size(value_count);
    const auto q = checked_size(edit_count);
    if (!q)
    {
        return {};
    }
    auto a = std::ranges::begin(values);
    auto edits = std::ranges::begin(replacements);

    const auto before = [](auto x, auto y)
    {
        return detail::lis_replacement_precedes<Strict>(x, y);
    };
    const auto value_at = [&](std::size_t i) -> Value
    {
        return a[i];
    };
    const auto edit_at = [&](std::size_t id) -> Edit
    {
        return edits[id];
    };
    const auto checked_position = [&](auto pos)
    {
#ifndef SKIP_RUNTIME_CHECKS
        // 負の位置は変換後に配列の最大要素数を超える。
        if (static_cast<std::uintmax_t>(pos) >= n)
        {
            throw std::out_of_range("lis_point_replacement_lengths: position out of range");
        }
#endif
        return static_cast<std::size_t>(pos);
    };
    std::vector<std::size_t> answer(q);
    // 隣り合う組がすべて順序を満たせば L=n。一つも満たさなければ L=1。
    // どちらも置換位置の両隣だけで新しい長さが決まる。
    const bool growing = n < 2 || before(value_at(0), value_at(1));
    std::size_t run = 2;
    while (run < n && before(value_at(run - 1), value_at(run)) == growing)
    {
        ++run;
    }
    if (run >= n)
    {
        for (std::size_t id = 0; id < q; ++id)
        {
            const auto [pos, x] = edit_at(id);
            const auto i = checked_position(pos);
            const bool left = i ? before(value_at(i - 1), x) : growing;
            const bool right = i + 1 < n ? before(x, value_at(i + 1)) : growing;
            answer[id] = growing ? n - !(left && right) : 1 + (left || right);
        }
        return answer;
    }
    // 位置順に各 1 件なら、照会番号は位置と一致する。それ以外は位置別にまとめる。
    bool direct = n == q;
    for (std::size_t id = 0; direct && id < q; ++id)
    {
        direct = static_cast<std::uintmax_t>(edit_at(id).first) == id;
    }
    std::vector<Index> offset, order;
    if (!direct)
    {
        offset.resize(n + 1);
        for (std::size_t id = 0; id < q; ++id)
        {
            ++offset[checked_position(edit_at(id).first)];
        }
        // 位置ごとの終端から逆に詰めると、offset[i] は先頭に戻る。
        std::size_t total = 0;
        for (auto &end : offset)
        {
            total += end;
            end = static_cast<Index>(total);
        }
        order.resize(q);
        for (std::size_t id = 0; id < q; ++id)
        {
            const auto i = static_cast<std::size_t>(edit_at(id).first);
            order[--offset[i]] = static_cast<Index>(id);
        }
    }
    const auto interval = [&](std::size_t i) -> std::pair<std::size_t, std::size_t>
    {
        if (direct)
        {
            return {i, i + 1};
        }
        return {offset[i], offset[i + 1]};
    };
    std::vector<Index> left(n);
    std::vector<Value> tails;
    tails.reserve(n);
    // x の前に選べる最大個数を求める。末尾値の表が伸びる場合と最後の値だけが変わる場合を先に調べる。
    const auto place = [&](auto x)
    {
        if (tails.size() < 2)
        {
            return static_cast<std::size_t>(!tails.empty() && before(tails.front(), x));
        }
        if (before(tails.back(), x))
        {
            return tails.size();
        }
        if (before(tails[tails.size() - 2], x))
        {
            return tails.size() - 1;
        }
        // 答えの範囲を右か左へ絞る。奇数なら中央を両方に含め、常に同じ幅を残す。
        std::size_t lo = 0;
        for (auto count = tails.size() - 1; count > 1; count -= count / 2)
        {
            const auto half = count / 2;
            const auto mid = lo + half;
            const Index delta = before(tails[mid - 1], x) ? static_cast<Index>(half) : 0;
            lo += delta;
        }
        return lo;
    };
    // 位置 i の照会をすべて処理してから、元の値で tails を更新する。
    for (std::size_t i = 0; i < n; ++i)
    {
        const Value x = value_at(i);
        const auto k = place(x);
        left[i] = static_cast<Index>(k);
        for (auto [at, end] = interval(i); at < end; ++at)
        {
            const std::size_t id = direct ? at : order[at];
            const auto y = edit_at(id).second;
            if constexpr (Strict && std::is_same_v<Value, typename Edit::second_type>)
            {
                // 狭義で直前の値の次の整数なら、直前の列をちょうど 1 要素延ばせる。
                if (direct && i)
                {
                    const Value previous = value_at(i - 1);
                    if (previous != std::numeric_limits<Value>::max() && previous + 1 == y)
                    {
                        answer[id] = static_cast<std::size_t>(left[i - 1]) + 1;
                        continue;
                    }
                }
            }
            answer[id] = place(y);
        }
        if (k == tails.size())
        {
            tails.push_back(x);
        }
        else
        {
            tails[k] = x;
        }
    }
    const auto length = tails.size();
    // best[k] は右側で長さ L-k を作れる最大の先頭値。先頭 j は left[j] >= k-1 に限る。
    // [first,L) が有効。k=L は空列を表す。
    auto &best = tails;
    auto first = length;
    std::vector<std::uint8_t> candidates(length + 2);
    const auto fits = [&](auto x, std::size_t k)
    {
        return k == length || (k >= first && before(x, best[k]));
    };
    for (auto i = n; i > 0;)
    {
        --i;
        const std::size_t k = left[i];
        const Value x = value_at(i);
        // full は元の i が最長増加部分列の第 k 層（0 始まり）に入れることを表す。
        const bool full = fits(x, k + 1);
        for (auto [at, end] = interval(i); at < end; ++at)
        {
            const std::size_t id = direct ? at : order[at];
            const auto value = edit_at(id).second;
            const auto p = answer[id];
            if (fits(value, p))
            {
                answer[id] = length + 1;
            }
            else if (full && !fits(value, p + 1))
            {
                // 置換値では長さ L に届かない。第 k 層に別の候補があるか後で調べる。
                answer[id] = k;
            }
            else
            {
                answer[id] = length;
            }
        }
        // 先頭が i なら更新し得るのは k, k+1 の 2 か所だけ。
        if (full)
        {
            auto &amount = candidates[k];
            amount += amount < 2;
            best[k] = x;
            first = std::min(first, k);
        }
        else if (fits(x, k + 2))
        {
            best[k + 1] = x;
            first = std::min(first, k + 1);
        }
    }
    // L, L+1 は確定値。k<L はその層で i が唯一の候補なら L-1、そうでなければ L。
    for (auto &status : answer)
    {
        status = length + (status > length) - (candidates[status] == 1);
    }
    return answer;
}

} // namespace detail

template <bool Strict = true, detail::LISReplacementRange Sequence, detail::LISReplacementRange Replacements>
    requires detail::LISReplacementInteger<std::ranges::range_value_t<const Sequence>> &&
             detail::LISReplacementInteger<typename std::ranges::range_value_t<const Replacements>::first_type> &&
             detail::LISReplacementInteger<typename std::ranges::range_value_t<const Replacements>::second_type>
std::vector<std::size_t> lis_point_replacement_lengths(const Sequence &values, const Replacements &replacements)
{
    const auto n = std::ranges::size(values);
    const auto q = std::ranges::size(replacements);
    // 照会番号と層が 32 ビットに収まるときは作業配列を小さくする。
    if (n <= std::numeric_limits<std::uint32_t>::max() && q <= std::numeric_limits<std::uint32_t>::max())
    {
        return detail::lis_replacement_batch<Strict, std::uint32_t>(values, replacements, n, q);
    }
    return detail::lis_replacement_batch<Strict, std::size_t>(values, replacements, n, q);
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
