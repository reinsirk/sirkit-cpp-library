// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Bounded_Linear_Equation.cpp
// 参考（2 変数の整数解）: https://atcoder.jp/contests/abc315/editorial/7003
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/bounded_linear_equation.md
//
// API一覧
// BoundedLinearVariable{coefficient,count}: 係数と選択肢の数（ともに uint32_t）。値は 0 以上 count 未満。
// count_bounded_linear_solutions(x,y,target) / count_bounded_linear_solutions(x,y,z,target):
//   各変数に係数を掛けた総和が target になる整数の組数を返す。target と戻り値は uint64_t。
//   係数 0 も可。選択肢が 0 個の変数があれば答えは 0。答えが uint64_t を超えれば overflow_error。
//   最大係数を A として O(log(A+2)) 時間、O(1) 追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_BOUNDED_LINEAR_EQUATION_DEFINED
#define SIRKIT_BOUNDED_LINEAR_EQUATION_DEFINED

struct BoundedLinearVariable
{
    std::uint32_t coefficient;
    std::uint32_t count;
};

namespace detail::bounded_linear
{
using Word = std::uint64_t;
using Term = BoundedLinearVariable;

// 互いに素な正の 32 ビット整数。拡張 Euclid の係数の絶対値は m 以下。
// 1..m の代表を使うことで、m == 1 のときにも結果が正になる。
inline Word inverse(Word a, Word m)
{
    std::int64_t x = 1, y = 0;
    Word b = m;
    while (b)
    {
        const std::int64_t q = static_cast<std::int64_t>(a / b);
        a %= b;
        std::swap(a, b);
        x -= q * y;
        std::swap(x, y);
    }
    return static_cast<Word>(x > 0 ? x : x + static_cast<std::int64_t>(m));
}

// 0 <= i < n で floor((a*i+b)/m) を加算。和だけは 2^64 を法に計算する。
// 正規化した後は a,b < m かつ n,m は 32 ビット以内なので a*n+b は収まる。
inline Word floor_sum(Word n, Word m, Word a, Word b)
{
    Word result = 0;
    for (;;)
    {
        if (a >= m)
        {
            result += n * (n - 1) / 2 * (a / m);
            a %= m;
        }
        if (b >= m)
        {
            result += n * (b / m);
            b %= m;
        }
        const Word limit = a * n + b;
        if (limit < m)
        {
            return result;
        }
        n = limit / m;
        b = limit % m;
        std::swap(a, m);
    }
}

// D, D-step, ... の非負の項だけを対象に、px+qy=D の非負解を数える。
// p*u-q*k=1 より 1+floor(uD/q)-ceil(kD/p)。積を作る前に D を商と余りに分ける。
inline Word unbounded(Word p, Word q, Word u, Word k, Word d, Word step, Word last)
{
    last = std::min(last, d / step);
    d -= last * step;
    const Word n = last + 1;
    return n * (1 + u * (d / q) - k * (d / p)) + floor_sum(n, q, u * step, u * (d % q)) - floor_sum(n, p, k * step, k * (d % p) + (p - 1));
}

// 2 変数版と候補の少ない場合には床関数の和を作らず、解の整数パラメータの範囲を直接求める。

inline Word few(Term x, Term y, Term z, Word target)
{
    const Word a = x.coefficient, b = y.coefficient, c = z.coefficient;
    const Word g = std::gcd(a, b);
    const Word p = a / g, q = b / g, u = inverse(p, q);
    Word total = 0;
    for (Word i = 0; i < z.count && c * i <= target; ++i)
    {
        const Word remaining = target - c * i;
        if (remaining % g)
        {
            continue;
        }
        const Word n = remaining / g;
        // 0 <= left < q。x を q ずつ増やし、y を p ずつ減らす。
        const Word left = u * (n % q) % q;
        if (left >= x.count || p * left > n)
        {
            continue;
        }
        const Word right = (n - p * left) / q;
        const Word lo = right < y.count ? 0 : (right - y.count) / p + 1;
        const Word hi = std::min((x.count - 1 - left) / q, right / p);
        if (lo <= hi)
        {
            total += hi - lo + 1;
        }
    }
    return total;
}

inline Word positive(Term x, Term y, Term z, Word target)
{
    const Word a = x.coefficient, b = y.coefficient, c = z.coefficient;
    if (z.count <= 8 || target < c)
    {
        return few(x, y, z, target);
    }
    const Word g = std::gcd(a, b), common = std::gcd(g, c);
    if (target % common)
    {
        return 0;
    }
    const Word stride = g / common, step = c / common;
    // c*z == target (mod g) の最小の非負解。積は 32 ビット整数どうし。
    const Word first = stride == 1 ? 0 : inverse(step, stride) * ((target / common) % stride) % stride;
    if (first >= z.count || c * first > target)
    {
        return 0;
    }
    const Word last = (z.count - 1 - first) / stride;
    const Word d = (target - c * first) / g;
    const Word p = a / g, q = b / g, u = inverse(p, q), k = (u * p - 1) / q;
    const Word dx = p * x.count, dy = q * y.count;
    auto sum = [&](Word value)
    {
        return unbounded(p, q, u, k, value, step, last);
    };
    // 包除。dx+dy は 64 ビットを超え得るので逐次引く。
    Word answer = sum(d);
    if (d >= dy)
    {
        answer -= sum(d - dy);
    }
    if (d >= dx)
    {
        answer -= sum(d - dx);
        if (d - dx >= dy)
        {
            answer += sum(d - dx - dy);
        }
    }
    return answer;
}

} // namespace detail::bounded_linear

[[nodiscard]] inline std::uint64_t count_bounded_linear_solutions(BoundedLinearVariable x, BoundedLinearVariable y, BoundedLinearVariable z, std::uint64_t target)
{
    using detail::bounded_linear::Word;
    if (!x.count || !y.count || !z.count)
    {
        return 0;
    }
    Word factor = 1;
    // 係数 0 の変数は独立に選べる。3 個とも 0 の場合だけ積が 64 ビットを超え得る。
    if (!x.coefficient && !y.coefficient && !z.coefficient)
    {
        if (target)
        {
            return 0;
        }
        Word pairs = Word(x.count) * y.count;
        if (pairs > std::numeric_limits<Word>::max() / z.count)
        {
            throw std::overflow_error("count_bounded_linear_solutions");
        }
        return pairs * z.count;
    }
    for (auto *v : {&x, &y, &z})
    {
        if (!v->coefficient)
        {
            factor *= v->count;
            *v = {1, 1};
        }
    }
    // 正の係数の変数を 1 つ残せば、他の 2 変数から値が一意に決まる。
    // 照会ごとに 3 変数目の候補数を小さくする。
    if (x.count < z.count)
    {
        std::swap(x, z);
    }
    if (y.count < z.count)
    {
        std::swap(y, z);
    }
    return factor * detail::bounded_linear::positive(x, y, z, target);
}

[[nodiscard]] inline std::uint64_t count_bounded_linear_solutions(BoundedLinearVariable x, BoundedLinearVariable y, std::uint64_t target)
{
    return count_bounded_linear_solutions(x, y, {1, 1}, target);
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
