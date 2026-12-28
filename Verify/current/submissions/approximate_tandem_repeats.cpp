#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 724a8b8f2d3b2ac9165cf7a7c70c17a5ad152193192ec0934713b948588337a3
// Verify: https://atcoder.jp/contests/abc485/tasks/abc485_g
// Submission: https://atcoder.jp/contests/abc485/submissions/81728725

// Library: String/Approximate_Tandem_Repeats.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（隣接区間の不一致数の分割）: https://atcoder.jp/contests/abc485/editorial/29023
// 同梱の接尾辞配列: String/Suffix_Array.cpp。SA-ISの原論文 https://doi.org/10.1109/DCC.2009.42
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/approximate_tandem_repeats.md
//
// API一覧
// adjacent_repeat_counts_by_period(sequence,k=0): 長さdの隣接する2区間で、対応する要素がちょうどkか所異なる出現数をdごとに返す。
// 長さnの添字アクセス可能な列、またはstring_view。n<=INT_MAX-2、k>=0。要素の<は狭義弱順序とし、その同値類を比較する。
// 戻り値は長さn/2+1のvector<int>。添字dは1..n/2、添字0は常に0。重なる出現も開始位置ごとに数える。
// 比較・添字アクセスがO(1)なら、O(1+(k+1)n log(n+1))時間、O(n+1)追加領域。
//
// [同梱の接尾辞配列]
// n は列長、m は検索パターンの長さ。列長と upper は 0 以上 INT_MAX-1 未満。
// build_suffix_array(string/string_view) は空接尾辞を除いた開始位置を符号なしバイト順に返す。
// build_suffix_array(char*/const char*) は終端が必要で nullptr は不可。各 O(n+1) 時間・領域。
// build_suffix_array(vector<int>, upper) は 0..upper の整数列を扱う。O(n+1) 時間・領域。
// build_suffix_array<T>(const vector<T>&) は < の狭義弱順序で整列。負数・uint64_t の最大値も可。
// 整数型は O(n+1) 時間、一般の型は O(n log(n+1)+1) 時間。領域は O(n+1)。返却添字は int。
// build_lcp_array(string, sa) と build_lcp_array<T>(vector<T>, sa) は隣り合う接尾辞の共通接頭辞長を返す。
// build_lcp_array(sequence, sa) は string_view や array にも対応。n < 2 なら空、ほかは n-1 個。O(n+1) 時間・領域。
// SuffixArrayEqualRange(s, sa, pattern) は pattern で始まる接尾辞の sa 内の半開区間を返す。
// string_view は符号なしバイト順、整数 vector は値の順序。空の pattern は全接尾辞と一致。
// 検索は O((m+1) log(n+2)) 時間・追加 O(1)。各比較・添字アクセスを O(1) とする。
// sa は正しい接尾辞配列を渡す。既定ではサイズと参照した添字を検査し、LCP 構築時は重複も検査する。
// SKIP_RUNTIME_CHECKS を定義しても列長と upper の範囲は検査する。
//
// [同梱の静的区間最小値]
// StaticRangeMinimum<T,Compare>(values,compare={}): 更新のない配列を前処理。O(n+1)時間・領域。
// Compare(a,b)がtrueならaを選ぶ。既定はstd::less<>。比較は狭義弱順序で、比較演算をO(1)とする。
// size(): 配列長。argmin(l,r): 半開区間[l,r)の最小値の最初の添字。min(l,r): 最小値への参照（T=boolは値）。
// 0<=l<r<=size()。size、argmin、minはO(1)。コピーは前処理結果を共有する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <bit>
#include <functional>
#include <optional>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUFFIX_ARRAY_DETAIL_DEFINED
#define SIRKIT_SUFFIX_ARRAY_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void suffix_length_check(std::size_t n)
{
    if (n >= static_cast<std::size_t>(std::numeric_limits<int>::max() - 1))
    {
        throw std::length_error("build_suffix_array: sequence too long");
    }
}

// 正の整数列に一意な終端0を付けた列を扱う。再帰先にも終端0を残す。
template <class Symbol>
std::vector<int> suffix_induced(std::span<const Symbol> symbols, int alphabet)
{
    const int n = static_cast<int>(symbols.size());
    std::vector<int> suffixes(n);
    const auto less = [&](int a, int b)
    {
        // LMS が少なくても、一致部分が長いと文字ごとの比較を繰り返す。等しい範囲をまとめて進める。
        constexpr int kChunk = 64;
        while (n - std::max(a, b) >= kChunk && std::equal(symbols.begin() + a, symbols.begin() + a + kChunk, symbols.begin() + b))
        {
            a += kChunk;
            b += kChunk;
        }
        return std::lexicographical_compare(symbols.begin() + a, symbols.end(), symbols.begin() + b, symbols.end());
    };
    constexpr int kDirectSortLimit = 16;
    if (n <= kDirectSortLimit)
    {
        std::iota(suffixes.begin(), suffixes.end(), 0);
        std::sort(suffixes.begin(), suffixes.end(), less);
        return suffixes;
    }
    // 先頭 12 記号が次に現れる位置を周期の候補とし、列全体での一致を確かめる。
    // さらに短い周期があれば接頭辞がもっと手前に現れるため、一致すれば最小周期が分かる。
    constexpr int kProbe = 12;
    static_assert(kDirectSortLimit / 4 + kProbe <= kDirectSortLimit);
    const auto limit = symbols.begin() + (n - 1) / 4 + kProbe;
    const auto hit = std::search(symbols.begin() + 1, limit, symbols.begin(), symbols.begin() + kProbe);
    const int period = static_cast<int>(hit - symbols.begin());
    if (hit != limit && std::equal(symbols.begin(), symbols.end() - 1 - period, hit))
    {
        // 長さ period 以上で同じ位相の接尾辞は短い順に連続する。
        const auto tail = suffix_induced(symbols.last(2 * period), alphabet);
        int written = 0;
        for (int i : tail)
        {
            int p = n - 2 * period + i;
            suffixes[written++] = p;
            if (i < period)
            {
                for (p -= period; p >= 0; p -= period)
                {
                    suffixes[written++] = p;
                }
            }
        }
        return suffixes;
    }

    // type[i+1] のビット 0 が S 型、ビット 1 が LMS。type[0] は左端の番兵。
    auto type = std::make_unique_for_overwrite<std::uint8_t[]>(static_cast<std::size_t>(n) + 1);
    // 右から LMS 位置を詰める。仮の書き込み用に先頭を 1 要素余分に確保する。
    auto storage = std::make_unique_for_overwrite<int[]>(static_cast<std::size_t>(n / 2) + 1);
    int *const end = storage.get() + n / 2 + 1;
    int *selected = end;
    std::vector<int> boundary(static_cast<std::size_t>(alphabet) + 2);
    int next = 1;
    type[0] = 0;
    ++boundary[1]; // 終端の 0
    for (int i = n - 2; i >= 0; --i)
    {
        ++boundary[symbols[i] + 1];
        // 等しいときだけ右隣の型を引き継ぐ。最大記号は INT_MAX-1 以下。
        const int current = symbols[i] < symbols[i + 1] + next;
        const int lms = next & (1 - current);
        type[i + 2] = static_cast<std::uint8_t>(next + 2 * lms);
        selected[-1] = i + 1;
        selected -= lms;
        next = current;
    }
    type[1] = static_cast<std::uint8_t>(next);
    const int count = static_cast<int>(end - selected);
    if (count == 1)
    {
        // 終端以外に LMS がなければ、S 型の昇順列と L 型の降順列を両端から併合できる。
        int left = 0, right = n - 1;
        for (int &p : suffixes)
        {
            p = symbols[left] < symbols[right] ? left++ : right--;
        }
        return suffixes;
    }
    int distinct = 0;
    for (std::size_t i = 1; i < boundary.size(); ++i)
    {
        distinct += boundary[i] != 0;
        boundary[i] += boundary[i - 1];
    }
    if (distinct == n)
    {
        for (int i = 0; i < n; ++i)
        {
            suffixes[boundary[symbols[i]]] = i;
        }
        return suffixes;
    }
    std::vector<int> cursor(boundary.size() - 1);
    const auto induce = [&](const int *order)
    {
        std::copy_n(boundary.data() + 1, cursor.size(), cursor.data());
        for (int i = count - 1; i >= 0; --i)
        {
            const int p = order[i];
            suffixes[--cursor[symbols[p]]] = p;
        }
        // 直前が L 型なら正の位置、S 型ならビット反転した負値。0 は空欄か先頭位置。
        std::copy_n(boundary.data(), cursor.size(), cursor.data());
        for (int slot = 0; slot < n; ++slot)
        {
            if (suffixes[slot] > 0)
            {
                const int p = suffixes[slot] - 1;
                suffixes[cursor[symbols[p]]++] = p ^ -(type[p] & 1);
            }
        }
        std::copy_n(boundary.data() + 1, cursor.size(), cursor.data());
        for (int slot = n - 1; slot >= 0; --slot)
        {
            if (suffixes[slot] < 0)
            {
                suffixes[slot] = ~suffixes[slot];
                const int p = suffixes[slot] - 1;
                suffixes[--cursor[symbols[p]]] = p ^ -(type[p] & 1);
            }
        }
    };
    if (count <= kDirectSortLimit)
    {
        std::sort(selected, selected + count, less);
        induce(selected);
        return suffixes;
    }

    // 短い LMS 部分列を記号の組として直接符号化できるか判定する。
    int gap = 0;
    for (int i = 0; i + 1 < count; ++i)
    {
        gap = std::max(gap, selected[i + 1] - selected[i]);
    }
    // 間隔が一定なら終点は次の組の先頭に任せ、可変長のときは終点まで比較する。
    const int include_end = static_cast<std::int64_t>(gap) * (count - 1) != n - 1 - selected[0];
    std::array<int, std::numeric_limits<int>::digits + 1> power;
    power[0] = 1;
    int digits = 0;
    while (digits < gap + include_end && power[digits] <= count / distinct)
    {
        power[digits + 1] = power[digits] * distinct;
        ++digits;
    }
    int name; // 縮約した列の最大記号。再帰が不要なときは -1。
    if (digits == gap + include_end)
    {
        name = 0;
        cursor[0] = 0;
        int rank = 0;
        for (int symbol = 1; symbol <= alphabet; ++symbol)
        {
            rank += boundary[symbol + 1] != boundary[symbol];
            cursor[symbol] = rank;
        }
        for (int i = 0; i + 1 < count; ++i)
        {
            const int left = selected[i], right = selected[i + 1];
            int code = 0;
            for (int p = left; p < right + include_end; ++p)
            {
                code = code * distinct + cursor[symbols[p]];
            }
            // 一方だけが次の LMS に達したら、短い方が S 型なので大きい。残り桁を最大値で埋める。
            suffixes[i] = (code + 1) * power[gap - (right - left)] - 1;
            name = std::max(name, suffixes[i]);
        }
        suffixes[count - 1] = 0;
    }
    else
    {
        induce(selected);
        // LMS は隣り合わない。前半に整列済みの位置、後半に位置 / 2 を添字とする番号を置く。
        int written = 0;
        for (int p : suffixes)
        {
            suffixes[written] = p;
            written += type[p + 1] >> 1;
        }
        // 番号の前に長さを格納する。両端まで記号が一致すれば、終点の S 型から逆に型も一致する。
        int *names = suffixes.data() + n / 2;
        name = 0;
        for (int i = 0; i + 1 < count; ++i)
        {
            names[selected[i] / 2] = selected[i + 1] - selected[i] + 1;
        }
        names[(n - 1) / 2] = 0;
        int previous_length = 1;
        for (int i = 1; i < count; ++i)
        {
            const int p = suffixes[i], previous = suffixes[i - 1], length = names[p / 2];
            if (length != previous_length || !std::equal(symbols.begin() + p, symbols.begin() + p + length, symbols.begin() + previous))
            {
                ++name;
            }
            names[p / 2] = name;
            previous_length = length;
        }
        if (name + 1 != count)
        {
            for (int i = 0; i < count; ++i)
            {
                suffixes[i] = names[selected[i] / 2];
            }
        }
        else
        {
            name = -1;
        }
    }
    // 再帰で得た添字をその場で元の位置に直し、最後の誘導に使う。
    std::vector<int> order;
    if (name >= 0)
    {
        order = suffix_induced(std::span<const int>(suffixes.data(), count), name);
        for (int &p : order)
        {
            p = selected[p];
        }
    }
    else
    {
        std::copy_n(suffixes.data(), count, selected);
    }
    std::fill(suffixes.begin(), suffixes.end(), 0);
    induce(order.empty() ? selected : order.data());
    return suffixes;
}

template <class Symbol>
std::vector<int> suffix_result(std::span<const Symbol> encoded, int alphabet)
{
    auto result = suffix_induced(encoded, alphabet);
    result.erase(result.begin());
    return result;
}

template <class T>
std::vector<int> suffix_by_rank(const std::vector<T> &s, std::vector<int> &encoded, std::vector<int> positions)
{
    const int n = static_cast<int>(s.size());
    if (positions.empty())
    {
        positions.resize(n);
        std::iota(positions.begin(), positions.end(), 0);
        std::sort(positions.begin(), positions.end(), [&](int a, int b)
                  {
                      return s[a] < s[b];
                  });
    }
    int alphabet = 0;
    for (int i = 0; i < n; ++i)
    {
        if (i == 0 || s[positions[i - 1]] < s[positions[i]])
        {
            ++alphabet;
        }
        encoded[positions[i]] = alphabet;
    }
    if (alphabet == n)
    {
        return positions;
    }
    std::vector<int>().swap(positions); // 接尾辞配列の構築前に添字の作業領域を返す。
    return suffix_result(std::span<const int>(encoded), alphabet);
}

template <class T>
    requires(!std::integral<T>)
std::vector<int> suffix_vector(const std::vector<T> &s, int)
{
    suffix_length_check(s.size());
    std::vector<int> encoded(s.size() + 1);
    return suffix_by_rank(s, encoded, {});
}

template <std::integral T>
std::vector<int> suffix_vector(const std::vector<T> &s, [[maybe_unused]] int upper)
{
    suffix_length_check(s.size());
    if (s.empty())
    {
        return {};
    }
    const int n = static_cast<int>(s.size());
    std::vector<int> positions, encoded(s.size() + 1);
    T lo = s[0], hi = s[0];
    for (T x : s)
    {
        lo = std::min(lo, x);
        hi = std::max(hi, x);
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (upper >= 0 && (lo < T{0} || hi > static_cast<T>(upper))) // 上限なしは -1。
    {
        throw std::out_of_range("build_suffix_array: symbol");
    }
#endif
    using U = std::make_unsigned_t<std::conditional_t<std::same_as<T, bool>, unsigned char, T>>; // 両端にまたがる差も符号なしで計算。
    const auto offset = [lo](T x)
    {
        return static_cast<U>(static_cast<U>(x) - static_cast<U>(lo));
    };
    const U width = offset(hi);
    if (width == static_cast<unsigned>(n - 1))
    {
        int i = 0; // 連続値の順列なら、先頭要素の順に添字を並べる。
        for (; i < n; ++i)
        {
            int &slot = encoded[static_cast<std::size_t>(offset(s[i]))];
            if (slot != 0)
            {
                break;
            }
            slot = i + 1;
        }
        if (i == n)
        {
            encoded.pop_back();
            for (int &slot : encoded)
            {
                --slot;
            }
            return encoded;
        }
    }
    if (width <= static_cast<unsigned>(std::max(n - 1, 255)))
    {
        int alphabet = static_cast<int>(width) + 1;
        if (alphabet > std::max(n / 2, 256))
        {
            // 離れた値が少数だけ混じっても、大きなバケットを再帰中に保持しない。
            std::vector<int> rank(alphabet);
            for (T x : s)
            {
                rank[static_cast<std::size_t>(offset(x))] = 1;
            }
            alphabet = 0;
            for (int &v : rank)
            {
                alphabet += v;
                v = alphabet;
            }
            for (int i = 0; i < n; ++i)
            {
                encoded[i] = rank[static_cast<std::size_t>(offset(s[i]))];
            }
        }
        else
        {
            for (int i = 0; i < n; ++i)
            {
                encoded[i] = static_cast<int>(offset(s[i])) + 1;
            }
        }
        return suffix_result(std::span<const int>(encoded), alphabet);
    }
    constexpr int kBits = 11; // 疎な整数列では添字を下位桁から安定に並べる。
    constexpr int kBuckets = 1 << kBits;
    if (n >= kBuckets)
    {
        positions.resize(n);
        std::iota(positions.begin(), positions.end(), 0);
        int *src = positions.data();
        int *dst = encoded.data();
        U remaining = width;
        for (int shift = 0; remaining; shift += kBits)
        {
            std::array<int, kBuckets> cursor{};
            const auto digit = [&](T x)
            {
                return (offset(x) >> shift) & (kBuckets - 1);
            };
            for (T x : s)
            {
                ++cursor[digit(x)];
            }
            int sum = 0;
            for (int &bucket : cursor)
            {
                const int count = bucket;
                bucket = sum;
                sum += count;
            }
            for (int i = 0; i < n; ++i)
            {
                const int p = src[i];
                dst[cursor[digit(s[p])]++] = p;
            }
            std::swap(src, dst);
            remaining = static_cast<U>(remaining >> kBits);
        }
        if (src != positions.data())
        {
            std::copy_n(src, n, positions.begin());
        }
    }
    return suffix_by_rank(s, encoded, std::move(positions));
}

inline std::vector<int> suffix_string(std::string_view s)
{
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_length_check(s.size());
    auto encoded = std::make_unique_for_overwrite<std::uint16_t[]>(s.size() + 1);
    encoded[s.size()] = 0;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        encoded[i] = static_cast<std::uint16_t>(static_cast<unsigned char>(s[i]) + 1);
    }
    return suffix_result(std::span<const std::uint16_t>(encoded.get(), s.size() + 1), 256);
}

template <class Sequence>
std::pair<int, int> suffix_search(const Sequence &s, const std::vector<int> &sa, const Sequence &pattern)
{
    suffix_length_check(s.size());
#ifndef SKIP_RUNTIME_CHECKS
    if (sa.size() != s.size())
    {
        throw std::invalid_argument("SuffixArrayEqualRange: size");
    }
#endif
    // 接尾辞をパターンの長さで打ち切る。一致を見つけたら、その左右で両端を探す。
    const auto compare = [&](int slot)
    {
        const int position = sa[slot];
#ifndef SKIP_RUNTIME_CHECKS
        if (position < 0 || static_cast<std::size_t>(position) >= s.size())
        {
            throw std::out_of_range("SuffixArrayEqualRange: suffix index");
        }
#endif
        if constexpr (std::same_as<Sequence, std::string_view>)
        {
            return s.substr(position, pattern.size()).compare(pattern);
        }
        else
        {
            const std::size_t limit = std::min(s.size() - static_cast<std::size_t>(position), pattern.size());
            const auto first = s.begin() + position;
            if (limit <= 16 || !std::equal(first, first + limit, pattern.begin()))
            {
                const auto [a, b] = std::mismatch(first, first + limit, pattern.begin());
                if (a != first + limit)
                {
                    return *a < *b ? -1 : 1;
                }
            }
            return limit == pattern.size() ? 0 : -1;
        }
    };
    int first = 0, last = static_cast<int>(sa.size());
    if (pattern.empty())
    {
        return {first, last};
    }
    while (first < last)
    {
        const int middle = first + (last - first) / 2;
        const int cmp = compare(middle);
        if (cmp < 0)
        {
            first = middle + 1;
        }
        else if (cmp > 0)
        {
            last = middle;
        }
        else
        {
            int left = middle, right = middle + 1;
            while (first < left)
            {
                const int mid = first + (left - first) / 2;
                if (compare(mid) < 0)
                {
                    first = mid + 1;
                }
                else
                {
                    left = mid;
                }
            }
            while (right < last)
            {
                const int mid = right + (last - right) / 2;
                if (compare(mid) <= 0)
                {
                    right = mid + 1;
                }
                else
                {
                    last = mid;
                }
            }
            return {first, last};
        }
    }
    return {first, first};
}
}
#endif

#ifndef SIRKIT_SUFFIX_ARRAY_DEFINED
#define SIRKIT_SUFFIX_ARRAY_DEFINED
inline std::vector<int> build_suffix_array(const std::string &s)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_string(s);
}
template <class View>
    requires std::same_as<View, std::string_view>
std::vector<int> build_suffix_array(View s)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_string(s);
}
template <class Char>
    requires(std::same_as<Char, char> || std::same_as<Char, const char>)
std::vector<int> build_suffix_array(Char *s)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (s == nullptr)
    {
        throw std::invalid_argument("build_suffix_array: null text");
    }
#endif
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_string(std::string_view(s));
}

inline std::vector<int> build_suffix_array(const std::vector<int> &s, int upper)
{
    if (upper < 0 || upper >= std::numeric_limits<int>::max() - 1)
    {
        throw std::length_error("build_suffix_array: alphabet too large");
    }
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_vector(s, upper);
}

template <class T>
std::vector<int> build_suffix_array(const std::vector<T> &s)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_vector(s, -1);
}
#endif

#ifndef SIRKIT_LCP_ARRAY_IMPL_DEFINED
#define SIRKIT_LCP_ARRAY_IMPL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
template <bool Bulk, class Sequence>
std::vector<int> suffix_lcp(const Sequence &s, const std::vector<int> &sa)
{
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_length_check(s.size());
#ifndef SKIP_RUNTIME_CHECKS
    if (sa.size() != s.size())
    {
        throw std::invalid_argument("build_lcp_array: size");
    }
#endif
    const int n = static_cast<int>(s.size());
    if (n == 0)
    {
        return {};
    }
    auto prev = std::make_unique_for_overwrite<int[]>(s.size());
#ifndef SKIP_RUNTIME_CHECKS
    std::fill_n(prev.get(), n, -1);
#endif
    // prev[i] を辞書順で直前の位置にし、参照が済んだところから一致長に置き換える。
    int previous = n;
    for (int i = 0; i < n; ++i)
    {
        const int p = sa[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (p < 0 || p >= n || prev[p] != -1)
        {
            throw std::invalid_argument("build_lcp_array: suffix permutation");
        }
#endif
        prev[p] = previous;
        previous = p;
    }
    int start = 0, length = 0;
    const int p = prev[0];
    if constexpr (Bulk)
    {
        // 列全体の辞書順直前が真の接頭辞なら、その開始位置 p は最小周期。
        // 長さ 2p 以上の接尾辞では、直前はちょうど p 要素右の接尾辞になる。
        if (p <= n / 2 && std::equal(s.begin() + p, s.end(), s.begin()))
        {
            start = n - 2 * p + 1;
            length = p - 1; // 直前に一致した p 要素から先頭を除く。
        }
    }
    for (int i = start; i < n; ++i)
    {
        const int j = prev[i];
        // 辞書順の先頭では j == n。引き継ぐ一致長も上限も 0 になる。
        const int limit = n - std::max(i, j);
        while (length < limit && s[i + length] == s[j + length])
        {
            ++length;
        }
        prev[i] = length;
        length -= length != 0;
    }
    std::vector<int> lcp(static_cast<std::size_t>(n - 1));
    for (int i = 0; i + 1 < n; ++i)
    {
        const int pos = sa[i + 1];
        lcp[i] = pos < start ? n - p - pos : prev[pos];
    }
    return lcp;
}
}
#endif

#ifndef SIRKIT_LCP_ARRAY_DEFINED
#define SIRKIT_LCP_ARRAY_DEFINED
template <class T>
std::vector<int> build_lcp_array(const std::vector<T> &s, const std::vector<int> &sa)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_lcp<std::integral<T>>(s, sa);
}
inline std::vector<int> build_lcp_array(const std::string &s, const std::vector<int> &sa)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_lcp<true>(s, sa);
}
template <class Sequence>
    requires requires(const Sequence &s) { s.size(); s[0] == s[0]; }
std::vector<int> build_lcp_array(const Sequence &s, const std::vector<int> &sa)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_lcp<std::same_as<Sequence, std::string_view>>(s, sa);
}
#endif

#ifndef SIRKIT_SUFFIX_ARRAY_EQUAL_RANGE_DEFINED
#define SIRKIT_SUFFIX_ARRAY_EQUAL_RANGE_DEFINED
inline std::pair<int, int> SuffixArrayEqualRange(std::string_view s, const std::vector<int> &sa,
                                                 std::string_view pattern)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_search(s, sa, pattern);
}
template <std::integral T>
std::pair<int, int> SuffixArrayEqualRange(const std::vector<T> &s, const std::vector<int> &sa,
                                          const std::vector<T> &pattern)
{
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::suffix_search(s, sa, pattern);
}
#endif

#ifndef SIRKIT_STATIC_RANGE_MINIMUM_DEFINED
#define SIRKIT_STATIC_RANGE_MINIMUM_DEFINED

template<class T, class Compare = std::less<>>
class StaticRangeMinimum
{
    struct Data
    {
        std::vector<T> values;
        [[no_unique_address]] Compare compare;
        std::size_t block_width;
        std::vector<std::size_t> masks;
        std::vector<std::vector<std::size_t>> block_table;

        Data(std::vector<T> input, Compare order)
            : values(std::move(input)),
              compare(std::move(order)),
              block_width(std::max(std::size_t{1}, static_cast<std::size_t>(std::bit_width(values.size())))),
              masks(values.size())
        {
            std::vector<std::size_t> blocks;
            for (std::size_t first = 0; first < values.size();)
            {
                const auto end = first + std::min(block_width, values.size() - first);
                std::size_t stack = 0;
                for (std::size_t i = first; i < end; ++i)
                {
                    // 単調スタックに残った位置をビットで保存する。同値の位置は残す。
                    while (stack != 0)
                    {
                        const auto top = std::bit_width(stack) - 1;
                        if (!compare(values[i], values[first + top]))
                        {
                            break;
                        }
                        stack ^= std::size_t{1} << top;
                    }
                    stack |= std::size_t{1} << (i - first);
                    masks[i] = stack;
                }
                blocks.push_back(first + std::countr_zero(stack));
                first = end;
            }

            const auto count = blocks.size();
            block_table.push_back(std::move(blocks));
            for (std::size_t width = 2; width <= count; width *= 2)
            {
                const auto &previous = block_table.back();
                std::vector<std::size_t> row(count - width + 1);
                for (std::size_t i = 0; i < row.size(); ++i)
                {
                    row[i] = earlier_min(previous[i], previous[i + width / 2]);
                }
                block_table.push_back(std::move(row));
            }
        }

        std::size_t earlier_min(std::size_t left, std::size_t right) const
        {
            return compare(values[right], values[left]) ? right : left;
        }

        std::size_t within_block(std::size_t first, std::size_t left, std::size_t right) const
        {
            const auto masked = masks[right - 1] & (~std::size_t{0} << (left - first));
            return first + std::countr_zero(masked);
        }

        std::size_t argmin(std::size_t left, std::size_t right) const
        {
            const auto begin_block = left / block_width;
            const auto end_block = (right - 1) / block_width;
            const auto begin_pos = begin_block * block_width;
            if (begin_block == end_block)
            {
                return within_block(begin_pos, left, right);
            }
            const auto end_pos = end_block * block_width;
            auto answer = within_block(begin_pos, left, begin_pos + block_width);
            if (begin_block + 1 < end_block)
            {
                const auto count = end_block - (begin_block + 1);
                const auto level = std::bit_width(count) - 1;
                const auto &row = block_table[level];
                const auto middle = earlier_min(row[begin_block + 1], row[end_block - (std::size_t{1} << level)]);
                answer = earlier_min(answer, middle);
            }
            return earlier_min(answer, within_block(end_pos, end_pos, right));
        }
    };

    std::shared_ptr<const Data> data_;

public:
    using const_reference = typename std::vector<T>::const_reference;

    explicit StaticRangeMinimum(std::vector<T> values, Compare compare = Compare{})
        : data_(std::make_shared<const Data>(std::move(values), std::move(compare)))
    {
    }

    StaticRangeMinimum(const StaticRangeMinimum &) noexcept = default;
    StaticRangeMinimum &operator=(const StaticRangeMinimum &) noexcept = default;

    [[nodiscard]] std::size_t size() const noexcept
    {
        return data_->values.size();
    }

    [[nodiscard]] std::size_t argmin(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left >= right || right > size())
        {
            throw std::out_of_range("StaticRangeMinimum: invalid interval");
        }
#endif
        return data_->argmin(left, right);
    }

    [[nodiscard]] const_reference min(std::size_t left, std::size_t right) const
    {
        return data_->values[argmin(left, right)];
    }
};

#endif

#ifndef SIRKIT_APPROXIMATE_TANDEM_REPEATS_DEFINED
#define SIRKIT_APPROXIMATE_TANDEM_REPEATS_DEFINED

namespace detail
{
// 2接尾辞の間に並ぶ隣接LCPの最小値が、求める共通接頭辞長になる。
class TandemLcp
{
    std::vector<int> ranks_;
    StaticRangeMinimum<int> lcp_;

    static std::vector<int> prepare(const std::vector<int> &symbols, int upper, std::vector<int> &ranks)
    {
        const auto suffixes = build_suffix_array(symbols, upper);
        for (int i = 0; i < static_cast<int>(symbols.size()); ++i)
        {
            ranks[suffixes[i]] = i;
        }
        return build_lcp_array(symbols, suffixes);
    }

  public:
    TandemLcp(const std::vector<int> &symbols, int upper) : ranks_(symbols.size()), lcp_(prepare(symbols, upper, ranks_))
    {
    }

    int common(int a, int b) const
    {
        const int left = std::min(ranks_[a], ranks_[b]);
        const int right = std::max(ranks_[a], ranks_[b]);
        return lcp_.min(left, right);
    }
};

template <class Sequence>
class TandemQueries
{
    const Sequence &values_;
    int n_;
    int budget_;
    int step_ = 0;
    std::vector<int> before_, after_;
    std::optional<TandemLcp> forward_, backward_;

    // < の同値類で整数に圧縮し、正順と逆順の索引を同じ番号で作る。
    void build()
    {
        std::vector<int> symbols(n_);
        int upper = 0;
        {
            std::vector<int> order(n_);
            std::iota(order.begin(), order.end(), 0);
            const auto less = [&](int a, int b) -> bool { return values_[a] < values_[b]; };
            std::sort(order.begin(), order.end(), less);
            for (int i = 1; i < n_; ++i)
            {
                upper += less(order[i - 1], order[i]);
                symbols[order[i]] = upper;
            }
        }
        forward_.emplace(symbols, upper);
        std::reverse(symbols.begin(), symbols.end());
        backward_.emplace(symbols, upper);
    }

  public:
    TandemQueries(const Sequence &values, int n) : values_(values), n_(n), budget_(n / 2) {}

    bool different(int a, int b) const
    {
        const auto &x = values_[a];
        const auto &y = values_[b];
        return bool(x < y) || bool(y < x);
    }

    // 間隔stepで比べたとき、各位置から前後に何回一致が続くかを記録する。
    void runs(int step)
    {
        step_ = step;
        before_.resize(n_);
        after_.resize(n_);
        for (int i = 0; i < n_ - step; ++i)
        {
            if (!different(i, i + step))
            {
                before_[i + step] = before_[i + step - 1] + 1;
            }
        }
        for (int i = n_ - step - 1; i >= 0; --i)
        {
            if (!different(i, i + step))
            {
                after_[i] = after_[i + 1] + 1;
            }
        }
    }

    // start と start+period から direction の向きに比較し、limit 個までの一致長を返す。
    int common(int direction, int start, int period, int limit)
    {
        if (limit == 0 || different(start, start + period))
        {
            return 0;
        }
        if (!forward_)
        {
            if (after_.empty())
            {
                // 32個を超える直接比較の合計を列長の半分までに抑える。
                const int cap = std::min(limit, 32 + budget_);
                int len = 1;
                while (len < cap && !different(start + direction * len, start + period + direction * len))
                {
                    ++len;
                }
                budget_ -= std::max(0, len - 32);
                if (len < cap || cap == limit)
                {
                    return len;
                }
            }
            else
            {
                // 最初のstep_個が一致すれば、両区間で同じ周期が続く間も一致する。
                // 先に一方だけ周期が崩れると、そこで不一致になる。
                const auto &lengths = direction == 1 ? after_ : before_;
                int len = 0;
                for (int i = 0; i < 32; ++i)
                {
                    const int pos = start + direction * len;
                    for (int j = 0; j < step_; ++j)
                    {
                        if (len == limit || different(start + direction * len, start + period + direction * len))
                        {
                            return len;
                        }
                        ++len;
                    }
                    const int a = lengths[pos], b = lengths[pos + period];
                    len += std::min(a, b);
                    if (a != b || len >= limit)
                    {
                        return std::min(len, limit);
                    }
                }
            }
            // 直接求める上限に達したら、以後はすべての照会に索引を使う。
            build();
        }
        if (direction == 1)
        {
            return std::min(limit, forward_->common(start, start + period));
        }
        else
        {
            return std::min(limit, backward_->common(n_ - 1 - start - period, n_ - 1 - start));
        }
    }

    // 先頭からの正確な一致長が安く分かるときだけ使う。分からなければ0を返す。
    int same_prefix(int start, int d) const
    {
        if (forward_)
        {
            return forward_->common(start, start + d);
        }
        if (after_.empty())
        {
            return 0;
        }
        const int x = after_[start], y = after_[start + d];
        if (x == y)
        {
            return 0;
        }
        for (int i = 0; i < step_; ++i)
        {
            if (different(start + i, start + d + i))
            {
                return 0;
            }
        }
        return step_ + std::min(x, y);
    }

    // out[j] は不一致が j 個に達する最小の長さ。k+1 個未満で終われば番兵を置く。
    int cuts(int direction, int start, int period, int limit, int k, std::vector<int> &out)
    {
        out[0] = 0;
        int count = 0;
        int length = 0;
        while (length < limit)
        {
            const int same = common(direction, start + length * direction, period, limit - length);
            if (same == limit - length)
            {
                break;
            }
            length += same + 1;
            out[++count] = length;
            if (count > k)
            {
                return k;
            }
        }
        out[count + 1] = limit + 1;
        return count;
    }
};
} // namespace detail

template <class Sequence>
    requires requires(const Sequence &s, std::size_t i) {
        { s.size() } -> std::convertible_to<std::size_t>;
        { s[i] < s[i] } -> std::convertible_to<bool>;
    }
[[nodiscard]] std::vector<int> adjacent_repeat_counts_by_period(const Sequence &sequence, int k = 0)
{
    const std::size_t size = sequence.size();
    detail::suffix_length_check(size);
#ifndef SKIP_RUNTIME_CHECKS
    if (k < 0)
    {
        throw std::invalid_argument("adjacent_repeat_counts_by_period: negative mismatch count");
    }
#endif
    const int n = static_cast<int>(size);
    std::vector<int> answer(n / 2 + 1);
    if (n < 2 || static_cast<unsigned>(k) > static_cast<unsigned>(n / 2))
    {
        return answer;
    }

    detail::TandemQueries<Sequence> queries(sequence, n);
    // 短い周期から外れる位置が少なければ、その周期を一致長の計算に使う。
    int step = 0;
    if (n > 64)
    {
        for (int p = 1; p <= 8; ++p)
        {
            int changes = 0;
            for (int i = p; i < n && changes <= n / 16; ++i)
            {
                changes += queries.different(i - p, i);
            }
            if (p == 1 && changes == 0)
            {
                if (k == 0)
                {
                    for (int d = 1; d <= n / 2; ++d)
                    {
                        answer[d] = n - 2 * d + 1;
                    }
                }
                return answer;
            }
            if (changes <= n / 16)
            {
                step = p;
                break;
            }
        }
    }
    // 短い区間や、列長に比べてkが大きいときは、窓を1つずつ動かす。
    const int direct = n <= 64 || (step == 0 && k >= n / 32) ? n / 2 : std::max(8, k);
    for (int d = std::max(1, k); d <= direct; ++d)
    {
        int distance = 0;
        for (int i = 0; i < d; ++i)
        {
            distance += queries.different(i, i + d);
        }
        int count = distance == k;
        for (int i = 0; i < n - 2 * d; ++i)
        {
            distance += queries.different(i + d, i + 2 * d) - queries.different(i, i + d);
            count += distance == k;
        }
        answer[d] = count;
    }
    if (direct == n / 2)
    {
        return answer;
    }
    if (step != 0)
    {
        queries.runs(step);
    }
    // 2つ先との大小関係を64個までまとめる。1か所の不一致で変わるビットは高々2個。
    std::vector<std::uint64_t> trend;
    if (k < 16 && step == 0)
    {
        trend.resize(n);
        for (int i = n - 3; i >= 0; --i)
        {
            trend[i] = (trend[i + 1] << 1) | bool(sequence[i] < sequence[i + 2]);
        }
    }
    const auto too_many = [k](std::uint64_t diff)
    {
        if (k == 1)
        {
            diff &= diff - 1;
            diff &= diff - 1;
            return diff != 0;
        }
        return k == 0 ? diff != 0 : std::popcount(diff) > 2 * k;
    };
    std::vector<int> left(k + 2), right(k + 2);
    for (int d = direct + 1; d <= n / 2; ++d)
    {
        const int width = std::min(64, (d - 1) / 2 - 1);
        const auto mask = ~std::uint64_t{0} >> (64 - width);
        int start = 0;
        while (start <= n - 2 * d)
        {
            // [start,border) から始まる全候補が、位置 border-1 の比較を含む。
            const int border = start + d;
            if (!trend.empty())
            {
                // 左右のどちらかの幅 width+2 の区間が必ず候補に収まる。
                const int center = border - 1;
                const auto a = (trend[center - width - 1] ^ trend[center + d - width - 1]) & mask;
                const auto b = (trend[center] ^ trend[center + d]) & mask;
                if (too_many(a) && too_many(b))
                {
                    start = border;
                    continue;
                }
            }
            const int need = k - queries.different(border - 1, border - 1 + d);
            if (need == k)
            {
                const int run = queries.same_prefix(start, d);
                if (run >= d)
                {
                    if (k == 0)
                    {
                        answer[d] += run - d + 1;
                    }
                    // 次の候補の border-1 は不一致になるので、次回は通常どおりd進む。
                    start += run - d + 1;
                    continue;
                }
            }
            start = border;
            if (need < 0)
            {
                continue;
            }
            // 中央の1か所を除き、左にx個、右にd-1-x個を選ぶ。
            const int limit = std::min(d - 1, n - d - border);
            if (need == 0)
            {
                const int a = queries.common(-1, border - 2, d, d - 1);
                const int b = queries.common(1, border, d, limit);
                answer[d] += std::max(0, a + b - d + 2);
                continue;
            }
            const int a = queries.cuts(-1, border - 2, d, d - 1, need, left);
            const int b = queries.cuts(1, border, d, limit, need, right);
            // 左にj個、右にneed-j個の不一致があるxの範囲を交差させる。
            for (int j = std::max(0, need - b); j <= a; ++j)
            {
                const int first = std::max(left[j], d - right[need - j + 1]);
                const int last = std::min(left[j + 1], d - right[need - j]);
                answer[d] += std::max(0, last - first);
            }
        }
    }
    return answer;
}

[[nodiscard]] inline std::vector<int> adjacent_repeat_counts_by_period(std::string_view text, int k = 0)
{
    return adjacent_repeat_counts_by_period<std::string_view>(text, k);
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
#include <numeric>
#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<int> values(n);
    for (int &value : values)
    {
        verify_in >> value;
    }
    const auto counts = sirkit::adjacent_repeat_counts_by_period(values, 1);
    verify_out << std::accumulate(counts.begin(), counts.end(), std::int64_t{0}) << '\n';
}
