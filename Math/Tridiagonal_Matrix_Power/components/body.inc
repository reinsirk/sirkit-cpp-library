#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_TRIDIAGONAL_MATRIX_POWER_DEFINED
#define SIRKIT_TRIDIAGONAL_MATRIX_POWER_DEFINED

namespace detail
{
inline constexpr std::uint32_t kTridiagonalPowerMod = kConsecutiveRecurrenceMod;
inline constexpr std::size_t kTridiagonalLimit = std::size_t{1} << 20;

inline std::uint32_t TridiagonalResidue(std::int64_t value)
{
    const auto residue = value % kTridiagonalPowerMod;
    return static_cast<std::uint32_t>(residue < 0 ? residue + kTridiagonalPowerMod : residue);
}

inline std::uint32_t TridiagonalMultiply(std::uint32_t a, std::uint32_t b)
{
    return static_cast<std::uint32_t>(std::uint64_t{a} * b % kTridiagonalPowerMod);
}

inline std::uint32_t TridiagonalAdd(std::uint32_t a, std::uint32_t b)
{
    const auto value = a + b;
    return value >= kTridiagonalPowerMod ? value - kTridiagonalPowerMod : value;
}

class TridiagonalContinuants
{
    using Word = std::uint32_t;
    using Polynomial = std::vector<Word>;
    using Coefficients = std::span<const Word>;
    using Column = std::span<Word>;
    static constexpr std::size_t kBlock = 64;
    static constexpr std::size_t kTiny = 8;

    // 下対角を 1 にそろえた後の主対角が -d、上対角が -p。
    // I-zT の右下の小行列式 Q_i と z Q_{i+1} を組にすると、各行の遷移は [[1+d z,p z],[z,0]]。
    struct Factor
    {
        Word d, p;
    };
    // 2 行 2 列を行優先で格納する。transformed なら各成分は NTT で得た評価値。
    struct Matrix
    {
        std::array<Polynomial, 4> terms;
        bool transformed{};
    };

    std::vector<Factor> factors_;
    std::vector<Matrix> right_; // 係数を左へ伝えるときに使う右半分の積だけを残す。
    NTT<> ntt_;
    std::array<Polynomial, std::bit_width(kTridiagonalLimit) + 1> phases_;

    static Word Sum(Word a, Factor f, Word x, Word y)
    {
        return static_cast<Word>((a + std::uint64_t{f.d} * x + std::uint64_t{f.p} * y) % kTridiagonalPowerMod);
    }

    static void Trim(Polynomial &a)
    {
        while (!a.empty() && a.back() == 0)
        {
            a.pop_back();
        }
    }

    void Transform(Polynomial &a, std::size_t length)
    {
        if (!a.empty())
        {
            a.resize(length);
            ntt_.transform(a);
        }
    }

    // z^n=1 として変換した次数 n 以下の多項式を復元する。定数項が既知なので n 次の項も戻せる。
    void Unwrap(Polynomial &a, Word constant)
    {
        ntt_.transform(a, true);
        a.push_back(ConsecutiveSubtract(a.front(), constant));
        a.front() = constant;
        Trim(a);
    }

    const Polynomial &Phases(std::size_t length)
    {
        auto &z = phases_[std::countr_zero(length)];
        if (z.empty())
        {
            z.resize(length);
            z[1] = 1;
            ntt_.transform(z);
        }
        return z;
    }

    // 長さ n の変換値は長さ 2n での偶数番目に当たる。奇数番目は変数に原始 2n 乗根を掛けて求める。
    // 次数 n の項は定数項に加算済みなので、奇数番目の点ではその符号を反転する。
    Polynomial OddSamples(Polynomial a, Word constant, Coefficients z)
    {
        ntt_.transform(a, true);
        a.front() = ConsecutiveSubtract(2 * constant, a.front());
        for (std::size_t i = 1; i < a.size(); ++i)
        {
            a[i] = TridiagonalMultiply(a[i], z[i]);
        }
        ntt_.transform(a);
        return a;
    }

    // q は Q の長さ n の変換値。1/Q の k-n+1 次から k 次までの n 項も変換値で返す。
    Polynomial Half(Polynomial q, std::uint64_t k, Coefficients z)
    {
        const auto n = q.size(), h = n / 2;
        if (k < 2 * n)
        {
            Unwrap(q, 1);
            auto v = ConsecutiveReciprocalSlice(std::move(q), k - (n - 1), n, ntt_);
            ntt_.transform(v);
            return v;
        }

        auto odd = OddSamples(q, 1, z);
        Polynomial norm(n);
        // R(x²)=Q(x)Q(-x)。符号の異なる2点での評価値を組にする。
        for (std::size_t i = 0; i < h; ++i)
        {
            norm[2 * i] = TridiagonalMultiply(q[i], q[i + h]);
            norm[2 * i + 1] = TridiagonalMultiply(odd[i], odd[i + h]);
        }
        auto v = Half(std::move(norm), k / 2, z);
        // v の元の多項式を V とし、G(x)=x^s Q(-x)V(x²) を 2n 点で評価する。
        // s は k が偶数なら 1、奇数なら 0。G の n 次から 2n-1 次までを取り出す。
        const bool shift = (k & 1) == 0;
        for (std::size_t i = 0; i < h; ++i)
        {
            auto a = v[2 * i], b = v[2 * i + 1];
            if (shift)
            {
                a = TridiagonalMultiply(a, z[2 * i]);
                b = TridiagonalMultiply(b, z[2 * i + 1]);
            }
            const auto x = q[i], y = odd[i];
            q[i] = TridiagonalMultiply(q[i + h], a);
            odd[i] = TridiagonalMultiply(odd[i + h], b);
            q[i + h] = TridiagonalMultiply(x, shift ? ConsecutiveSubtract(0, a) : a);
            odd[i + h] = TridiagonalMultiply(y, shift ? ConsecutiveSubtract(0, b) : b);
        }
        // G の次数は 3n 未満。x^n=1 と x^n=-1 での余りの差は、中央の n 項の 2 倍になる。
        ntt_.transform(odd, true);
        for (std::size_t i = 1; i < n; ++i)
        {
            odd[i] = TridiagonalMultiply(odd[i], z[2 * n - i]);
        }
        ntt_.transform(odd);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto w = ConsecutiveSubtract(q[i], odd[i]);
            q[i] = (w + ((w & 1) ? kTridiagonalPowerMod : 0)) >> 1;
        }
        return q;
    }

    // 小さい行列では x^exponent を x^n Q(1/x) で割る。
    // 余りの x^(n-1) の係数を読みながら x を掛けると、1/Q の必要な n 項が順に得られる。
    static Polynomial Small(Polynomial q, std::uint64_t exponent, std::size_t n)
    {
        q.resize(n + 1);
        for (std::size_t i = 1; i <= n; ++i)
        {
            q[i] = ConsecutiveSubtract(0, q[i]);
        }
        std::array<Word, kTiny + 1> coef{};
        coef[1] = 1; // x^i の係数を coef[i+1] に置き、coef[0] は常に 0。
        for (auto bit = std::bit_floor(exponent); bit; bit >>= 1)
        {
            // 1係数に寄与する積は高々 2n 個。2*8*(mod-1)^2 は 64 ビットに収まる。
            std::array<std::uint64_t, 2 * kTiny> square{};
            const auto shift = (exponent & bit) != 0;
            for (std::size_t i = 0; i < n; ++i)
            {
                for (std::size_t j = 0; j < n; ++j)
                {
                    square[i + j + shift] += std::uint64_t{coef[i + 1]} * coef[j + 1];
                }
            }
            for (auto i = 2 * n; i-- > n;)
            {
                const auto high = square[i] % kTridiagonalPowerMod;
                for (std::size_t j = 1; j <= n; ++j)
                {
                    square[i - j] += high * q[j];
                }
            }
            for (std::size_t i = 0; i < n; ++i)
            {
                coef[i + 1] = static_cast<Word>(square[i] % kTridiagonalPowerMod);
            }
        }
        Polynomial v(n);
        for (auto &x : v)
        {
            x = coef[n];
            for (auto j = n; j > 0; --j)
            {
                coef[j] = TridiagonalAdd(coef[j - 1], TridiagonalMultiply(x, q[n + 1 - j]));
            }
        }
        return v;
    }

    Polynomial Reciprocal(Polynomial q, std::uint64_t exponent)
    {
        const auto side = factors_.size(), n = std::bit_ceil(side);
        if (side <= kTiny)
        {
            return Small(std::move(q), exponent, side);
        }
        // 先頭に近い範囲や低次の分母には、途中で変換長を短くできる共通の処理を使う。
        if (exponent < 8 * n || q.size() <= n / 2 + 1)
        {
            return ConsecutiveReciprocalSlice(std::move(q), exponent - (side - 1), side, ntt_);
        }
        if (q.size() > n)
        {
            q.front() = TridiagonalAdd(q.front(), q.back());
        }
        q.resize(n);
        ntt_.transform(q);
        auto result = Half(std::move(q), exponent, Phases(2 * n));
        ntt_.transform(result, true);
        result.erase(result.begin(), result.begin() + (n - side));
        return result;
    }

    // 小区間では各行の遷移を直接掛ける。境界の p が 0 なら、
    // 左端で不要な第 2 行または右端で 0 になる第 2 列を空にする。
    Matrix Leaf(std::size_t first, std::size_t last) const
    {
        Matrix matrix;
        for (std::size_t j = 0; j < 2; ++j)
        {
            if (j && !factors_[last - 1].p)
            {
                break;
            }
            auto &a = matrix.terms[j], &b = matrix.terms[j + 2];
            a.resize(last - first + 1);
            b.resize(last - first + 1);
            a[0] = j == 0;
            b[0] = static_cast<Word>(j);
            for (auto i = last; i > first; --i)
            {
                for (auto k = last - i + 1; k > 0; --k)
                {
                    a[k] = Sum(a[k], factors_[i - 1], a[k - 1], b[k - 1]);
                    b[k] = a[k - 1];
                }
                b[0] = 0;
            }
            Trim(a);
            if (!first || !factors_[first - 1].p)
            {
                b.clear();
            }
            else
            {
                Trim(b);
            }
        }
        return matrix;
    }

    void Expand(Matrix &matrix, std::size_t n)
    {
        for (std::size_t j = 0; j < 4; ++j)
        {
            auto &a = matrix.terms[j];
            if (a.empty())
            {
                continue;
            }
            const auto h = a.size();
            if (matrix.transformed && 2 * h == n)
            {
                const auto odd = OddSamples(a, j == 0, Phases(n));
                a.resize(n);
                for (auto i = h; i-- > 0;)
                {
                    a[2 * i + 1] = odd[i];
                    a[2 * i] = a[i];
                }
            }
            else
            {
                if (matrix.transformed)
                {
                    Unwrap(a, j == 0);
                }
                Transform(a, n);
            }
        }
        matrix.transformed = true;
    }

    // a*b+c*d を求める。a または b が空なら、その行または列は丸ごと不要。
    // 残りの行と列では、共有する境界の p が 0 のときだけ第 2 項を省く。
    Polynomial Dot(Coefficients a, Coefficients b, Coefficients c, Coefficients d, bool transformed)
    {
        if (a.empty() || b.empty())
        {
            return {};
        }
        if (!transformed)
        {
            auto sum = ntt_.convolution_normalized({a.begin(), a.end()}, {b.begin(), b.end()});
            if (!c.empty())
            {
                auto right = ntt_.convolution_normalized({c.begin(), c.end()}, {d.begin(), d.end()});
                sum.resize(std::max(sum.size(), right.size()));
                for (std::size_t i = 0; i < right.size(); ++i)
                {
                    sum[i] = TridiagonalAdd(sum[i], right[i]);
                }
            }
            Trim(sum);
            return sum;
        }
        Polynomial x(a.size());
        if (c.empty())
        {
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                x[i] = TridiagonalMultiply(a[i], b[i]);
            }
        }
        else
        {
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                x[i] = Sum(0, {a[i], c[i]}, b[i], d[i]);
            }
        }
        return x;
    }

    Matrix Build(std::size_t node, std::size_t first, std::size_t last)
    {
        if (last - first <= kBlock)
        {
            return Leaf(first, last);
        }
        const auto middle = first + (last - first) / 2;
        auto left = Build(2 * node + 1, first, middle);
        auto &right = right_[node];
        right = Build(2 * node + 2, middle, last);
        const auto &a = left.terms, &b = right.terms;
        if (left.transformed || right.transformed || 4 * std::max(a[0].size(), b[0].size()) >= last - first)
        {
            const auto n = std::bit_ceil(last - first);
            Expand(left, n);
            Expand(right, n);
        }
        Matrix result;
        result.transformed = right.transformed;
        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto row = i & 2, col = i & 1;
            result.terms[i] = Dot(a[row], b[col], a[row + 1], b[col + 2], result.transformed);
        }
        return result;
    }

    // [first,last) では Q_last/Q_0 と z Q_{last+1}/Q_0 の
    // exponent-last+1 次から exponent-first 次までがあればよい。
    void WriteRange(std::size_t node, std::size_t first, std::size_t last, Coefficients tail, Coefficients next, Column output)
    {
        const auto size = last - first;
        if (size <= kBlock)
        {
            std::array<Word, kBlock> a{}, b{};
            std::copy(tail.begin(), tail.end(), a.begin());
            std::copy(next.begin(), next.end(), b.begin());
            for (auto i = last; i > first; --i)
            {
                output[i - 1] = TridiagonalMultiply(output[i - 1], a[0]);
                for (std::size_t k = 0; k < i - first - 1; ++k)
                {
                    const auto x = a[k];
                    a[k] = Sum(a[k + 1], factors_[i - 1], x, b[k]);
                    b[k] = x;
                }
            }
            return;
        }
        const auto middle = first + size / 2, offset = last - middle;
        WriteRange(2 * node + 2, middle, last, tail.first(offset), next.empty() ? next : next.first(offset), output);

        // 右の行列を掛け、左で使う高位の係数を切り出す。低位への回り込みは影響しない。
        const auto &matrix = right_[node];
        const auto &m = matrix.terms;
        Polynomial a, b;
        if (matrix.transformed)
        {
            a.assign(tail.begin(), tail.end());
            b.assign(next.begin(), next.end());
            Transform(a, m[0].size());
            Transform(b, m[0].size());
            tail = a;
            next = b;
        }
        auto left = Dot(m[0], tail, m[1], next, matrix.transformed);
        auto other = Dot(m[2], tail, m[3], next, matrix.transformed);
        if (matrix.transformed)
        {
            ntt_.transform(left, true);
            ntt_.transform(other, true);
        }
        left.resize(size);
        Coefficients second;
        if (!m[2].empty())
        {
            other.resize(size);
            second = Coefficients(other).subspan(offset);
        }
        WriteRange(2 * node + 1, first, middle, Coefficients(left).subspan(offset), second, output);
    }

    static Word Power(Word x, std::uint64_t k)
    {
        Word value = 1;
        for (; k; k >>= 1)
        {
            if (k & 1)
            {
                value = TridiagonalMultiply(value, x);
            }
            x = TridiagonalMultiply(x, x);
        }
        return value;
    }

    // T=dI+L では経路の重みに二項係数と d のべきを掛ける。
    static void Shift(std::uint64_t exponent, Word diagonal, Column output)
    {
        const auto n = output.size();
        if (!diagonal)
        {
            const auto x = output.back();
            std::fill(output.begin(), output.end(), 0);
            if (exponent == n - 1)
            {
                output.back() = x;
            }
            return;
        }
        Word falling = 1, factorial = 1;
        for (std::size_t i = 1; i < n; ++i)
        {
            falling = TridiagonalMultiply(falling, static_cast<Word>((exponent - (i - 1)) % kTridiagonalPowerMod));
            factorial = TridiagonalMultiply(factorial, static_cast<Word>(i));
            output[i] = TridiagonalMultiply(output[i], falling);
        }
        auto scale = TridiagonalMultiply(Power(factorial, kTridiagonalPowerMod - 2), Power(diagonal, exponent - (n - 1)));
        for (auto i = n; i-- > 0;)
        {
            output[i] = TridiagonalMultiply(output[i], scale);
            scale = TridiagonalMultiply(scale, TridiagonalMultiply(diagonal, static_cast<Word>(i)));
        }
    }

    void Evaluate(std::uint64_t exponent, Column output)
    {
        const auto side = factors_.size();
        right_.resize(std::bit_ceil(side) / kBlock);
        auto root = Build(0, 0, side);
        auto &q = root.terms[0];
        if (root.transformed)
        {
            Unwrap(q, 1);
        }
        auto reciprocal = Reciprocal(std::move(q), exponent);
        WriteRange(0, 0, side, reciprocal, {}, output);
    }

public:
    TridiagonalContinuants(std::span<const std::int64_t> diagonal, std::span<const std::int64_t> lower,
                           std::span<const std::int64_t> upper)
        : factors_(diagonal.size())
    {
        for (std::size_t i = 0; i < diagonal.size(); ++i)
        {
            factors_[i].d = ConsecutiveSubtract(0, TridiagonalResidue(diagonal[i]));
            if (i < upper.size())
            {
                factors_[i].p = ConsecutiveSubtract(0, TridiagonalMultiply(TridiagonalResidue(lower[i]), TridiagonalResidue(upper[i])));
            }
        }
    }

    void WriteColumn(std::uint64_t exponent, Column output)
    {
        const auto n = output.size();
        const auto diagonal = factors_.front().d;
        if (std::all_of(factors_.begin(), factors_.end(), [&](Factor f)
                        {
                            return !f.p && f.d == diagonal;
                        }))
        {
            Shift(exponent, ConsecutiveSubtract(0, diagonal), output);
            return;
        }
        if (!std::all_of(factors_.begin(), factors_.end(), [](Factor f)
                         {
                             return f.d == 0;
                         }))
        {
            Evaluate(exponent, output);
            return;
        }

        // 主対角がすべて 0 なら、2歩ごとの偶数行に絞る。奇数乗なら最後の1歩を足す。
        auto original = std::move(factors_);
        factors_.resize((n + 1) / 2);
        for (std::size_t j = 0; j < factors_.size(); ++j)
        {
            const auto left = j ? original[2 * j - 1].p : 0;
            const auto right = original[2 * j].p;
            factors_[j].d = TridiagonalAdd(left, right);
            factors_[j].p = j + 1 < factors_.size() ? ConsecutiveSubtract(0, TridiagonalMultiply(right, original[2 * j + 1].p)) : 0;
        }
        Polynomial even(factors_.size(), 1);
        Evaluate(exponent / 2, even);
        for (std::size_t i = 0; i < n; ++i)
        {
            if ((i ^ exponent) & 1)
            {
                output[i] = 0;
            }
            else
            {
                auto weight = even[i / 2];
                if ((i & 1) && i + 1 < n)
                {
                    weight = ConsecutiveSubtract(weight, TridiagonalMultiply(original[i].p, even[i / 2 + 1]));
                }
                output[i] = TridiagonalMultiply(output[i], weight);
            }
        }
    }
};
} // namespace detail

[[nodiscard]] inline std::vector<std::uint32_t> tridiagonal_power_first_column(
    std::uint64_t exponent, std::span<const std::int64_t> lower, std::span<const std::int64_t> diagonal,
    std::span<const std::int64_t> upper)
{
    const auto side = diagonal.size();
    const auto off_diagonal = side == 0 ? 0 : side - 1;
    if (lower.size() != off_diagonal || upper.size() != off_diagonal)
    {
        throw std::invalid_argument("tridiagonal_power_first_column: diagonal sizes differ");
    }
    if (side == 0)
    {
        return {};
    }
    auto active = exponent < side ? static_cast<std::size_t>(exponent) + 1 : side;
    if (active > detail::kTridiagonalLimit)
    {
        throw std::length_error("tridiagonal_power_first_column: too many active rows");
    }
    std::vector<std::uint32_t> result(side);
    result[0] = 1;
    if (exponent == 0)
    {
        return result;
    }
    // 下対角を 1 にそろえる。各行の倍率を出力先に置き、最後にその行の係数を掛ける。
    for (std::size_t i = 1; i < active; ++i)
    {
        const auto edge = detail::TridiagonalResidue(lower[i - 1]);
        if (edge == 0)
        {
            active = i; // 第 0 行からここを越えて先へ進めない。
            break;
        }
        result[i] = detail::TridiagonalMultiply(result[i - 1], edge);
    }
    detail::TridiagonalContinuants system(diagonal.first(active), lower.first(active - 1), upper.first(active - 1));
    system.WriteColumn(exponent, std::span(result).first(active));
    return result;
}

#endif
