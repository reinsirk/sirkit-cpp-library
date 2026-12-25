// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_FPS_COMPOSITION_DEFINED
#define SIRKIT_FPS_COMPOSITION_DEFINED
namespace detail
{
inline constexpr auto kCompositionCapacity = std::size_t{1} << 18;

inline void CheckCompositionPrecision(std::size_t precision)
{
    if (precision > kCompositionCapacity)
    {
        throw std::length_error("FPS composition: precision exceeds NTT budget");
    }
}

// 非零項の次数が offset (mod s) にそろう最大の s を求める。
inline std::size_t ExponentStep(std::span<const std::uint32_t> source, std::size_t start, std::size_t offset)
{
    auto step = start - offset;
    for (auto i = start + 1; i < source.size() && step > 1; ++i)
    {
        if (source[i] != 0)
        {
            step = std::gcd(step, i - offset);
        }
    }
    return step;
}
inline FormalPowerSeries PickExponents(std::span<const std::uint32_t> source, std::size_t step,
                                       std::size_t offset)
{
    std::vector<std::uint32_t> packed;
    packed.reserve((source.size() + step - 1) / step);
    for (auto i = offset; i < source.size(); i += step)
    {
        packed.push_back(source[i]);
    }
    return FormalPowerSeries(std::move(packed));
}

inline FormalPowerSeries ProjectFpsPowers(const FormalPowerSeries &value, const FormalPowerSeries &weight,
                                          std::size_t degree, std::size_t count)
{
    if (count == 0)
    {
        return {};
    }
    if (degree >= kCompositionCapacity || count > kCompositionCapacity)
    {
        throw std::length_error("fps_power_projection: degree or count exceeds NTT budget");
    }
    if (count == 1)
    {
        return FormalPowerSeries{weight.get(degree)};
    }
    if (weight.size() == 0 ||
        std::none_of(weight.coefficients().begin(),
                     weight.coefficients().begin() + std::min(degree + 1, weight.size()),
                     [](auto x)
                     {
                         return x != 0;
                     }))
    {
        return FormalPowerSeries(count);
    }
    if (count == 2)
    {
        std::uint32_t ans = 0;
        const std::size_t start = weight.size() > degree ? 0 : degree - weight.size() + 1;
        for (std::size_t j = start; j < std::min(value.size(), degree + 1); ++j)
        {
            ans = (ans + fps_multiply(value[j], weight[degree - j])) % fps_modulus;
        }
        return FormalPowerSeries{weight.get(degree), ans};
    }
    const auto m = std::min(degree + 1, value.size());
    std::size_t leading = 1;
    while (leading < m && value.coefficients()[leading] == 0)
    {
        ++leading;
    }
    if (leading >= m)
    {
        const auto c = value.get(0);
        if (c == 0)
        {
            FormalPowerSeries z(count);
            z.set(0, weight.get(degree));
            return z;
        }
        std::vector<std::uint32_t> z(count);
        z[0] = weight.get(degree);
        for (std::size_t i = 1; i < count; ++i)
        {
            z[i] = fps_multiply(z[i - 1], c);
        }
        return FormalPowerSeries(std::move(z));
    }
    const auto used = std::min(count, 1 + degree / leading);
    std::vector<std::uint32_t> r;
    if (std::none_of(value.coefficients().begin() + leading + 1, value.coefficients().begin() + m,
                     [](auto x)
                     {
                         return x != 0;
                     }))
    {
        r.resize(used);
        std::uint32_t power = 1;
        for (std::size_t j = 0; j < used; ++j)
        {
            r[j] = fps_multiply(weight.get(degree - leading * j), power);
            power = fps_multiply(power, value[leading]);
        }
    }
    else if (used <= 5)
    {
        // r_j=[x^(D-jl)] W H^j, H=(V-c)/x^l。最後の積は1係数だけ必要。
        r.resize(used);
        r[0] = weight.get(degree);
        const auto &w = weight.coefficients();
        const auto h = value.coefficients().begin() + leading;
        std::vector<std::uint32_t> wh(w.begin(), w.begin() + std::min(w.size(), degree + 1 - leading));
        for (std::size_t j = 1; j < used; ++j)
        {
            const auto width = degree + 1 - j * leading;
            const auto n = std::min(m - leading, width);
            if (j + 1 < used)
            {
                wh = fps_engine().convolution_normalized(std::move(wh), {h, h + n});
                if (wh.size() >= width)
                {
                    r[j] = wh[width - 1];
                }
                wh.resize(std::min(wh.size(), width - leading));
            }
            else
            {
                for (auto i = width - wh.size(); i < n; ++i)
                {
                    r[j] = fps_add(r[j], fps_multiply(wh[width - 1 - i], h[i]));
                }
            }
        }
    }
    else if (const auto step = ExponentStep(std::span(value.coefficients()).first(m), leading, 0); step > 1)
    {
        // [X^D] W(X)H(X^s)^k では W の D mod s 次の項だけが寄与する。
        return ProjectFpsPowers(
            PickExponents(std::span(value.coefficients()).first(m), step, 0),
            PickExponents(std::span(weight.coefficients()).first(std::min(weight.size(), degree + 1)), step,
                          degree % step),
            degree / step, count);
    }
    else if (degree + 1 - std::bit_floor(degree) <= leading)
    {
        // V=V(0)+x^r H 。定数シフト前の k>=1 は [x^(D-r)](W H)(V-V(0))^(k-1)。
        // 最初の一項を分けると、必要な格子幅が 2 の冪を一つまたいで小さくなる。
        const auto width = degree + 1 - leading;
        auto wh = fps_engine().convolution_normalized(
            {value.coefficients().begin() + leading, value.coefficients().begin() + m},
            {weight.coefficients().begin(), weight.coefficients().begin() + std::min(weight.size(), width)});
        const auto tail =
            CompositionGrid(width).project(value.coefficients(), wh, width - 1, used - 1, leading);
        r.resize(used);
        r[0] = weight.get(degree);
        std::copy_n(tail.data(), std::min(tail.size(), used - 1), r.data() + 1);
    }
    else
    {
        r = CompositionGrid(degree + 1)
                .project(value.coefficients(), weight.coefficients(), degree, used, leading);
        r.resize(used);
    }

    if (const auto c = value.get(0); c != 0)
    {
        if (count >= 64 && used <= 32)
        {
            // r_j=[x^D] W (V/c)^k (V/c-1)^j。c^k r_0 を出力し、k を1進める。
            std::vector<std::uint32_t> z(count);
            auto inv = fps_power(c, fps_modulus - 2), pw = inv;
            for (std::size_t j = 1; j < used; ++j)
            {
                r[j] = fps_multiply(r[j], pw);
                pw = fps_multiply(pw, inv);
            }
            pw = 1;
            for (auto &x : z)
            {
                x = fps_multiply(r[0], pw);
                pw = fps_multiply(pw, c);
                for (std::size_t j = 0; j + 1 < used; ++j)
                {
                    r[j] = fps_add(r[j], r[j + 1]);
                }
            }
            return FormalPowerSeries(std::move(z));
        }
        fps_prepare_inverses(count - 1);
        const auto &inv = fps_integer_inverses();
        std::vector<std::uint32_t> f(count, 1);
        std::uint32_t s = 1;
        for (std::size_t k = 1; k < count; ++k)
        {
            s = fps_multiply(s, inv[k]);
            f[k] = fps_multiply(f[k - 1], fps_multiply(c, inv[k]));
            if (k < r.size())
            {
                r[k] = fps_multiply(r[k], s);
            }
        }
        r = fps_engine().convolution_normalized(std::move(r), std::move(f));
        s = 1;
        for (std::size_t k = 1; k < count; ++k)
        {
            s = fps_multiply(s, static_cast<std::uint32_t>(k));
            r[k] = fps_multiply(r[k], s);
        }
        r.resize(count);
    }
    FormalPowerSeries result(std::move(r));
    result.resize(count);
    return result;
}

inline FormalPowerSeries InvertComposition(const FormalPowerSeries &value, std::size_t precision)
{
    const auto d = std::bit_ceil(static_cast<std::uint32_t>(precision - 1));
    CompositionGrid grid(d);
    const auto inv_a = fps_power(value[1], fps_modulus - 2);
    fps_prepare_inverses(d);
    auto result = grid.inverse_diagonal(value.coefficients(), inv_a, fps_integer_inverses());
    result.resize(precision);
    return FormalPowerSeries(std::move(result));
}

}
inline FormalPowerSeries fps_compose(const FormalPowerSeries &outer, const FormalPowerSeries &inner,
                                     std::size_t precision)
{
    if (precision == 0)
    {
        return {};
    }
    detail::CheckCompositionPrecision(precision);
    if (inner.get(0) != 0)
    {
        throw std::invalid_argument("fps_compose: inner constant must be zero");
    }
    auto inner_size = std::min(inner.size(), precision);
    const auto first = inner.coefficients().begin();
    const auto leading = static_cast<std::size_t>(std::find_if(first, first + inner_size,
                                                               [](auto x)
                                                               {
                                                                   return x != 0;
                                                               }) -
                                                  first);
    if (leading >= inner_size || outer.size() <= 1)
    {
        FormalPowerSeries answer(precision);
        answer.set(0, outer.get(0));
        return answer;
    }
    auto outer_size = std::min(outer.size(), 1 + (precision - 1) / leading);
    while (outer_size > 1 && outer.coefficients()[outer_size - 1] == 0)
    {
        --outer_size;
    }
    while (inner_size > leading && inner.coefficients()[inner_size - 1] == 0)
    {
        --inner_size;
    }
    if (outer_size <= 2 || inner_size == leading + 1)
    {
        std::vector<std::uint32_t> answer(precision);
        answer[0] = outer[0];
        if (outer_size == 2)
        {
            for (std::size_t j = leading; j < inner_size; ++j)
            {
                answer[j] = detail::fps_multiply(outer[1], inner[j]);
            }
        }
        else
        {
            std::uint32_t power = 1;
            for (std::size_t j = 1; j < outer_size; ++j)
            {
                power = detail::fps_multiply(power, inner[leading]);
                answer[j * leading] = detail::fps_multiply(power, outer[j]);
            }
        }
        return FormalPowerSeries(std::move(answer));
    }
    const auto prefix = std::span(inner.coefficients()).first(inner_size);
    if (const auto step = detail::ExponentStep(prefix, leading, 0); step > 1)
    {
        // G(X)=H(X^s) なら F(H) に X^s を代入する。圧縮後の非零次数の最大公約数は 1。
        const auto len = (precision - 1) / step + 1;
        const auto h = fps_compose(outer, detail::PickExponents(prefix, step, 0), len);
        std::vector<std::uint32_t> answer(precision);
        for (std::size_t j = 0; j < len; ++j)
        {
            answer[j * step] = h[j];
        }
        return FormalPowerSeries(std::move(answer));
    }
    const auto degree = outer_size - 1;
    const auto half = std::bit_ceil(precision - leading) / 2;
    // 内側も、最高次項のために残る幅も、変換幅を下げられないときだけ共有する。
    const bool cache = precision >= 256 && degree >= 3 && degree <= 16 && inner_size - leading > half &&
                       precision - leading * degree > half;
    if (degree <= 8 && !cache)
    {
        // G=x^l A. Horner の各段では残りの x^l で消える高次項を計算しない。
        std::vector<std::uint32_t> a(inner.coefficients().begin() + leading,
                                     inner.coefficients().begin() + inner_size);
        std::vector<std::uint32_t> v{outer[degree]};
        for (std::size_t j = degree; j > 0; --j)
        {
            const auto len = precision - j * leading;
            auto r = detail::fps_engine().convolution_normalized(
                std::move(v), {a.begin(), a.begin() + std::min(a.size(), len)});
            v.assign(len + leading, 0);
            v[0] = outer[j - 1];
            std::copy_n(r.data(), std::min(r.size(), len), v.data() + leading);
        }
        return FormalPowerSeries(std::move(v));
    }
    if (degree > 8 && std::none_of(outer.coefficients().begin() + 1, outer.coefficients().begin() + degree,
                                   [](auto x)
                                   {
                                       return x != 0;
                                   }))
    {
        // F=c+b x^k なら必要なのは G^k の上位部分一つ。
        std::vector<std::uint32_t> answer(precision);
        answer[0] = outer[0];
        const auto off = degree * leading;
        const auto len = precision - off;
        const auto z = detail::fps_power(inner[leading], detail::fps_modulus - 2);
        const auto s = detail::fps_multiply(outer[degree], detail::fps_power(inner[leading], degree));
        std::vector<std::uint32_t> v(len);
        for (std::size_t i = 0; i < len; ++i)
        {
            v[i] = detail::fps_multiply(inner.get(i + leading), z);
        }
        detail::fps_prepare_inverses(std::bit_ceil(len) - 1);
        const auto p =
            detail::CompositionGrid(len).power_unit(std::move(v), degree, detail::fps_integer_inverses());
        for (std::size_t i = 0; i < len; ++i)
        {
            answer[i + off] = detail::fps_multiply(p[i], s);
        }
        return FormalPowerSeries(std::move(answer));
    }
    const auto m = std::bit_floor(precision - 1);
    const auto excess = precision - m;
    if (excess > leading)
    {
        const auto side = excess - leading;
        const auto k = 1 + (excess - 1) / leading;
        // k <= log2(m), side^2 <= m。先頭項を外しても合成全体の計算量を保つ。
        if (m >= 16 && degree > 8 && k <= degree && k <= static_cast<std::size_t>(std::countr_zero(m)) &&
            side <= m / side)
        {
            // 残りが短ければ高次側も同じ変換を使う。初回の幅 precision-degree*leading は m 以下。
            std::vector<std::uint32_t> tail;
            const bool direct = degree - k <= 20;
            if (!direct)
            {
                tail = detail::CompositionGrid(precision - k * leading)
                           .compose(outer.coefficients(), inner.coefficients(), outer_size - k, leading, k);
            }
            auto answer = detail::CompositionGrid(precision).finish_prefix(
                std::move(tail), outer.coefficients(), inner.coefficients(), precision, leading,
                direct ? degree : k);
            return FormalPowerSeries(std::move(answer));
        }
    }
    else if (degree > 8)
    {
        // F(G)=F(0)+x^r (G/x^r) ((F-F(0))/x)(G)。一段だけ外し格子幅を半分にする。
        const auto width = precision - leading;
        auto tail = detail::CompositionGrid(width).compose(outer.coefficients(), inner.coefficients(),
                                                           outer_size - 1, leading, 1);
        tail.resize(width);
        auto product = detail::fps_engine().convolution_normalized(
            std::move(tail),
            {inner.coefficients().begin() + leading, inner.coefficients().begin() + inner_size});
        std::vector<std::uint32_t> answer(precision);
        answer[0] = outer[0];
        std::copy_n(product.data(), width, answer.data() + leading);
        return FormalPowerSeries(std::move(answer));
    }
    if (cache)
    {
        auto result =
            detail::CompositionGrid(2 * (precision - leading))
                .finish_prefix({}, outer.coefficients(), inner.coefficients(), precision, leading, degree);
        return FormalPowerSeries(std::move(result));
    }
    auto res = detail::CompositionGrid(precision).compose(outer.coefficients(), inner.coefficients(),
                                                          outer_size, leading);
    res.resize(precision);
    return FormalPowerSeries(std::move(res));
}

inline FormalPowerSeries fps_compositional_inverse(const FormalPowerSeries &value, std::size_t precision)
{
    if (precision == 0)
    {
        return {};
    }
    detail::CheckCompositionPrecision(precision);
    if (value.get(0) != 0 || value.get(1) == 0)
    {
        throw std::invalid_argument(
            "fps_compositional_inverse: expected zero constant and nonzero linear term");
    }
    if (precision == 1)
    {
        return FormalPowerSeries(precision);
    }
    const auto size = std::min(precision, value.size());
    std::size_t r = 2;
    while (r < size && value.coefficients()[r] == 0)
    {
        ++r;
    }
    if (r == size || std::none_of(value.coefficients().begin() + r + 1, value.coefficients().begin() + size,
                                  [](auto x)
                                  {
                                      return x != 0;
                                  }))
    {
        // f=ax+b x^r の逆級数で非零になり得る次数は k=1+(r-1)j に限られる。
        // [x^k] h = (1/a)*(-b/a^r)^j C(rj,j)/k。
        std::vector<std::uint32_t> answer(precision);
        const auto ia = detail::fps_power(value[1], detail::fps_modulus - 2);
        answer[1] = ia;
        if (r < size)
        {
            const auto step = detail::fps_multiply(detail::fps_modulus - value[r], detail::fps_power(ia, r));
            detail::fps_prepare_inverses(precision - 1);
            const auto &inv = detail::fps_integer_inverses();
            std::uint32_t factor = ia;
            for (std::size_t j = 1, k = r; k < precision; ++j, k += r - 1)
            {
                factor = detail::fps_multiply(detail::fps_multiply(factor, step), inv[j]);
                for (std::size_t i = 0; i < r; ++i)
                {
                    factor = detail::fps_multiply(factor, r * j - i);
                }
                for (std::size_t i = 1; i < r; ++i)
                {
                    factor = detail::fps_multiply(factor, inv[k - i]);
                }
                answer[k] = detail::fps_multiply(factor, inv[k]);
            }
        }
        return FormalPowerSeries(std::move(answer));
    }
    const auto source = std::span(value.coefficients()).first(size);
    if (const auto step = detail::ExponentStep(source, r, 1); step > 1)
    {
        // V(X)=a X H(X^s), H(0)=1。B(T)=T H(T)^s の逆合成を T L(T) と置く。
        // V の逆合成は X/a * L((X/a)^s)^(1/s)。定数項 1 の s 乗根を取る。
        const auto length = (precision - 2) / step + 1;
        const auto scale = detail::fps_power(value[1], detail::fps_modulus - 2);
        const auto unit = detail::fps_power(scale, static_cast<std::uint32_t>(step));
        std::vector<std::uint32_t> h(length);
        for (std::size_t i = 0; i < length; ++i)
        {
            h[i] = detail::fps_multiply(value.get(1 + i * step), scale);
        }
        detail::fps_prepare_inverses(std::bit_ceil(length));
        detail::CompositionGrid grid(length);
        auto z =
            grid.power_unit(std::move(h), static_cast<std::uint32_t>(step), detail::fps_integer_inverses());
        z.resize(length);
        z.insert(z.begin(), 0);
        const auto y = detail::InvertComposition(FormalPowerSeries(std::move(z)), length + 1);
        const auto exponent = detail::fps_power(static_cast<std::uint32_t>(step), detail::fps_modulus - 2);
        const auto v = grid.power_unit({y.coefficients().begin() + 1, y.coefficients().end()}, exponent,
                                       detail::fps_integer_inverses());
        std::vector<std::uint32_t> answer(precision);
        auto factor = scale;
        for (std::size_t i = 0; i < length; ++i)
        {
            answer[1 + step * i] = detail::fps_multiply(v[i], factor);
            factor = detail::fps_multiply(factor, unit);
        }
        return FormalPowerSeries(std::move(answer));
    }
    return detail::InvertComposition(value, precision);
}

inline FormalPowerSeries fps_power_projection(const FormalPowerSeries &value, const FormalPowerSeries &weight,
                                              std::size_t degree, std::size_t count)
{
    return detail::ProjectFpsPowers(value, weight, degree, count);
}

#endif
