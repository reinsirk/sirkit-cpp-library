#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_MULTIVARIATE_FPS_COMPOSITION_DEFINED
#define SIRKIT_MULTIVARIATE_FPS_COMPOSITION_DEFINED
namespace detail
{
class MultivariateComposer
{
    using Word = std::uint32_t;
    using Buffer = std::vector<Word>;
    using Input = std::span<const Word>;
    using Shape = std::span<const std::size_t>;
    using Rows = std::vector<Buffer>;
    static constexpr Word kMod = NTT<>::modulus();
    static constexpr std::size_t kLimit = std::size_t{1} << 18;

    NTT<> ntt_;
    Buffer inv_fact_;

    static Word Add(Word a, Word b)
    {
        return std::min(a + b, a + b - kMod);
    }

    static Word Mul(Word a, Word b)
    {
        return static_cast<Word>(static_cast<std::uint64_t>(a) * b % kMod);
    }

    // F(c+z) を z^count で打ち切ってから、係数に階乗を掛けると各導関数の値を得る。
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    // Horner 法で F(c+x) の下位 8K 項をまとめて求める。各段で c 倍と1項のシフトを足す。
    template <int K>
    [[gnu::target("avx2")]]
    static void small_degree_shift(Input f, Word c, Buffer &scaled)
    {
        using G = CompositionGrid;
        using V = G::V;
        const auto multiplier = G::pack(G::Twiddle(c));
        V columns[K] = {};
        for (auto it = f.rbegin(); it != f.rend(); ++it)
        {
            V prev = G::fill(*it % kMod);
            for (std::size_t i = 0; i < K; ++i)
            {
                const V cur = columns[i];
                const V shift = _mm256_permute2x128_si256(prev, cur, 0x21);
                const V lower = _mm256_alignr_epi8(cur, shift, 12);
                columns[i] = G::add(G::times(cur, multiplier), lower);
                prev = cur;
            }
        }
        alignas(32) Word tmp[8 * K];
        for (std::size_t i = 0; i < K; ++i)
        {
            G::put(tmp + i * 8, columns[i]);
        }
        std::copy_n(tmp, scaled.size(), scaled.data());
    }
#endif
    Buffer derivatives(Input f, Word c, std::size_t count)
    {
        // 必要な次数が低ければ、外側の次数に比例する変換と階乗表を省ける。
        const bool horner = c != 0 && count <= 32;
        const auto size = horner ? count : std::max(count, f.size());
        Buffer scaled(horner ? count : f.size());
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (horner && f.size() >= 128 && count >= 8 && ntt_avx2_available())
        {
            if (count <= 16)
            {
                small_degree_shift<2>(f, c, scaled);
            }
            else if (count <= 24)
            {
                small_degree_shift<3>(f, c, scaled);
            }
            else
            {
                small_degree_shift<4>(f, c, scaled);
            }
        }
        else
#endif
            if (horner)
        {
            for (auto it = f.rbegin(); it != f.rend(); ++it)
            {
                for (std::size_t j = count - 1; j > 0; --j)
                {
                    scaled[j] = static_cast<Word>((std::uint64_t{c} * scaled[j] + scaled[j - 1]) % kMod);
                }
                scaled[0] = static_cast<Word>((std::uint64_t{c} * scaled[0] + *it) % kMod);
            }
        }
        else
        {
            std::copy(f.begin(), f.end(), scaled.begin());
        }
        inv_fact_.resize(size);
        Word factorial = 1;
        scaled[0] %= kMod;
        for (std::size_t i = 1; i < size; ++i)
        {
            factorial = Mul(factorial, static_cast<Word>(i));
            if (i < scaled.size())
            {
                scaled[i] = Mul(scaled[i], factorial);
            }
        }
        Word inverse = 1;
        for (Word e = kMod - 2; e; e >>= 1)
        {
            if (e & 1)
            {
                inverse = Mul(inverse, factorial);
            }
            factorial = Mul(factorial, factorial);
        }
        for (std::size_t i = size; i > 0; --i)
        {
            inv_fact_[i - 1] = inverse;
            inverse = Mul(inverse, static_cast<Word>(i - 1));
        }
        if (c != 0 && !horner)
        {
            Buffer shift(f.size());
            Word power = 1;
            for (std::size_t i = 0; i < shift.size(); ++i)
            {
                shift[i] = Mul(power, inv_fact_[i]);
                power = Mul(power, c);
            }
            std::reverse(scaled.begin(), scaled.end());
            scaled = ntt_.convolution_normalized(std::move(scaled), std::move(shift));
            scaled.resize(f.size());
            std::reverse(scaled.begin(), scaled.end());
        }
        scaled.resize(count);
        return scaled;
    }

    // 右辺を変えずに積を繰り返す。3軸以下では幅を2d−1に広げても積は元の8倍以内。
    // 右辺は一度だけ変換する。逆変換は幅の下半分だけあればよい。
    class FixedProducts
    {
        using Permutation = std::vector<std::size_t>;
        static Permutation positions(Shape dims, std::size_t n)
        {
            if (dims.size() <= 1)
            {
                return {};
            }
            Permutation index(n);
            std::size_t r = 1, space = 1;
            for (const auto d : dims)
            {
                for (std::size_t j = 1; j < d; ++j)
                {
                    for (std::size_t i = 0; i < r; ++i)
                    {
                        index[j * r + i] = j * space + index[i];
                    }
                }
                r *= d;
                space *= 2 * d - 1;
            }
            return index;
        }
        Permutation index;
        CompositionGrid transform;
        std::span<Word> packed, fixed, work;

        void encode(Input x, std::span<Word> dest)
        {
            if (index.empty())
            {
                std::copy(x.begin(), x.end(), packed.begin());
                std::fill(packed.begin() + x.size(), packed.end(), 0);
            }
            else
            {
                for (std::size_t j = 0; j < x.size(); ++j)
                {
                    packed[index[j]] = x[j];
                }
            }
            transform.half_forward(dest.data(), packed.data(), dest.size());
        }

    public:
        FixedProducts(Shape dims, Input h)
            : index(positions(dims, h.size())), transform(2 * (index.empty() ? h.size() : index.back() + 1))
        {
            const auto len = transform.n;
            transform.allocate_words(2 * len + len / 2);
            fixed = {transform.storage.get(), len};
            work = {fixed.data() + len, len};
            packed = {work.data() + len, len / 2};
            if (!index.empty())
            {
                std::fill(packed.begin(), packed.end(), 0);
            }
            reset(h);
        }
        void reset(Input h)
        {
            encode(h, fixed);
        }
        Buffer multiply(Input x, std::size_t size, bool square = false)
        {
            if (!square)
            {
                encode(x, work);
            }
            transform.inverse_product(work.data(), (square ? fixed : work).data(), fixed.data(), work.size(),
                                      work.data());
            Buffer result(size);
            if (index.empty())
            {
                for (std::size_t j = 0; j < size; ++j)
                {
                    result[j] = CompositionGrid::normalize(work[j]);
                }
            }
            else
            {
                for (std::size_t j = 0; j < size; ++j)
                {
                    result[j] = CompositionGrid::normalize(work[index[j]]);
                }
            }
            return result;
        }
    };

    // 外側の次数が低ければ、内側の冪を16個まで共有したHorner法を使う。
    // 一軸だけを扱うときは、j乗から x^j を外して必要な長さを減らす。
    void blocked(std::span<Word> out, Input a, Input h, std::size_t terms, Shape dims = {})
    {
        const auto width = out.size();
        const std::size_t shift = dims.empty() ? 1 : 0;

        std::size_t group = 2;
        while (group * group < terms)
        {
            ++group;
        }

        FixedProducts product(dims, h);
        Rows powers(group + 1);
        powers[1].assign(h.begin(), h.end());
        for (std::size_t j = 2; j <= group; ++j)
        {
            powers[j] = product.multiply(powers[j - 1], width - shift * j, j == 2);
        }
        if (terms > group + 1)
        {
            product.reset(powers[group]);
        }
        std::vector<std::uint64_t> partial(width);
        Buffer acc;
        std::size_t offset = (terms - 1) / group * group;
        if (offset + 1 == terms)
        {
            const Word scale = Mul(a[offset], inv_fact_[offset]);
            offset -= group;
            for (std::size_t i = shift * group; i < width - shift * offset; ++i)
            {
                partial[i] = Mul(scale, powers[group][i - shift * group]);
            }
        }
        for (;;)
        {
            // 16個未満の積と前の値は uint64_t に収まる。
            const auto size = width - shift * offset;
            partial[0] += Mul(a[offset], inv_fact_[offset]);
            for (std::size_t j = 1; j < std::min(group, terms - offset); ++j)
            {
                const std::uint64_t scale = Mul(a[offset + j], inv_fact_[offset + j]);
                for (std::size_t x = shift * j; x < size; ++x)
                {
                    partial[x] += scale * powers[j][x - shift * j];
                }
            }
            if (offset == 0)
            {
                for (std::size_t x = 0; x < size; ++x)
                {
                    out[x] = static_cast<Word>(partial[x] % kMod);
                }
                return;
            }
            acc.resize(size);
            for (std::size_t x = 0; x < size; ++x)
            {
                acc[x] = static_cast<Word>(partial[x] % kMod);
            }
            acc = product.multiply(acc, size);
            std::fill_n(partial.begin(), shift * group, 0);
            std::copy_n(acc.begin(), size, partial.begin() + shift * group);
            offset -= group;
        }
    }

    // 幅の小さい軸は g=xh として、Horner 法の各積で最低次の x を外へ出す。
    void small(std::span<Word> out, Input a, Input h, Shape tail, std::size_t r, std::size_t terms)
    {
        std::vector<std::size_t> dims(tail.begin(), tail.end());
        dims.push_back(1);
        for (std::size_t j = terms; j-- > 0;)
        {
            if (j + 1 != terms)
            {
                const std::size_t width = out.size() / r - j - 1;
                dims.back() = width;
                const auto part = multivariate_convolution(dims, out.first(width * r), h.first(width * r));
                std::copy(part.begin(), part.end(), out.begin() + r);
            }
            for (std::size_t t = 0; t < r; ++t)
            {
                out[t] = Mul(a[j * r + t], inv_fact_[j]);
            }
        }
    }

    // Q(x,y) = 1 + yB(x,y) から始め、Q(x,y)Q(-x,y) の x² を新しい x とする。
    // P を x の幅、A_j を合成したい多項式の係数として
    // C_j = [y^(P-1-j)] (Σ_i A_i y^(P-1-i))/Q を復元する。求めるのは C_0。
    // x の幅を半減するときの B(-x,y) の変換を復元にも使う。
    class Axis
    {
        // 幅17以上の軸を大きい順に処理する。17^5 が上限を超えるので、処理済みは高々3軸。
        // 通常は高々5色、短縮時もその2倍未満で足りる。
        static_assert(kLimit < 17 * 17 * 17 * 17 * 17);
        static constexpr std::size_t kMaxColors = 9;
        const std::size_t r_, p_, width_;
        CompositionGrid grid_;
        Buffer poly_;

        // y の幅 q=p/d まで折り畳んだ段では ceil(width/q) 桁あればよい。
        // x -> -x が変換の半周期ずれになるよう偶数にそろえる。
        std::size_t active(std::size_t d) const
        {
            return 2 * ((width_ - 1) / (2 * (p_ / d)) + 1);
        }
        std::size_t pitch(std::size_t d) const
        {
            return d == 2 ? 1 : (r_ == 1 ? 2 * d : active(d));
        }

        using View = std::span<Word>;
        using Channels = std::vector<View>;
        std::size_t max_length(Shape tail) const
        {
            std::size_t size = 0;
            for (std::size_t d = p_, q = 1; d > 1; d /= 2, q *= 2)
            {
                size = std::max(size, plan(tail, pitch(d), q).second);
            }
            return size;
        }

        // 各段に B を保存し、その直後を作業領域にする。
        // 縮約時には未使用の次の段、復元時には使い終えた段と重ねられる。
        // 各色の長さは O(p*r)、色数は定数、段数は log₂(p)。
        void reserve(Shape tail)
        {
            std::size_t count = 0, work = 0;
            for (std::size_t d = p_, q = 1; d > 1; d /= 2, q *= 2)
            {
                const auto [groups, length] = plan(tail, pitch(d), q);
                count += groups * length;
                work = std::max(work, count + groups * (length / (d == 2 ? 1 : 2)));
            }
            grid_.allocate_words(work);
        }
        static Channels partition(Word *data, std::size_t n, std::size_t length)
        {
            Channels rows;
            rows.reserve(n);
            std::fill_n(data, n * length, Word{});
            for (std::size_t i = 0; i < n; ++i)
            {
                rows.emplace_back(data + i * length, length);
            }
            return rows;
        }
        struct Level
        {
            Channels b;
            std::vector<std::uint8_t> colors;
        };
        std::vector<Level> levels_;

        // 長さを半分にした循環積で、上から回り込む項も色で排除できるか判定する。
        // 使う y の範囲では、回り込む項の y 次数の和は必ず目的より 2q-2 大きい。
        std::pair<std::size_t, std::size_t> plan(Shape tail, std::size_t step, std::size_t q) const
        {
            const auto full = std::bit_ceil(2 * q * r_ * step);
            if (tail.empty())
            {
                return {1, full};
            }
            // step=1 なら x が、q=1 なら最上位の y が繰り上がらない。
            const auto count = tail.size() + 2 - (step == 1) - (q == 1);
            const auto boundaries = tail.size() - (step == 1);
            const auto length = full / 2;
            if ((2 * q - 1) * r_ * step <= length)
            {
                std::size_t delta = 2 * q - 2, gaps = 0;
                for (auto dim : tail)
                {
                    delta += length / step;
                    gaps += length % step != 0;
                    step *= dim;
                }
                // 下位の各境界で、繰り上がりがあれば差は1減る。
                // 周期が桁幅の倍数でなければ、商がさらに1大きいこともある。
                for (auto g = count; g < 2 * count; ++g)
                {
                    const auto offset = delta % g;
                    if (offset > boundaries && offset + gaps < g)
                    {
                        return {g, length};
                    }
                }
            }
            return {count, full};
        }

        using G = CompositionGrid;
        // 蝶演算がブロックをまたがない段は、同じブロック内で続けて処理する。
        static constexpr std::size_t kSlice = 4096;
        void forward(View a, std::size_t groups) const
        {
            const auto len = a.size(), slice = std::min(len, kSlice);
            for (std::size_t h = len / 2; h >= slice; h /= 2)
            {
                G::step<false>(a.data(), len / (2 * h), h, grid_.roots.data(), false);
            }
            for (std::size_t off = 0; off < len; off += slice)
            {
                Word *data = a.data() + off;
                for (std::size_t h = slice / 2; h; h /= 2)
                {
                    G::step<false>(data, slice / (2 * h), h, grid_.roots.data() + off / (2 * h), h == 1);
                }
                // 4色までは値を 2p 未満、5～9色では p 未満に保つ。
                // それぞれ 4(2p)^2, 9p^2 < 4p*2^32 < 2^64 なので積和と上位語が収まる。
                if (groups > 4)
                {
                    for (std::size_t i = 0; i < slice; ++i)
                    {
                        data[i] = G::normalize(data[i]);
                    }
                }
            }
        }
        G::Twiddle inverse(View a, Word radix) const
        {
            const auto len = a.size(), slice = std::min(len, kSlice);
            for (std::size_t off = 0; off < len; off += slice)
            {
                Word *data = a.data() + off;
                for (std::size_t h = 1; h < slice; h *= 2)
                {
                    G::step<true>(data, slice / (2 * h), h, grid_.inv.data() + off / (2 * h));
                }
            }
            for (std::size_t h = slice; h < len; h *= 2)
            {
                G::step<true>(a.data(), len / (2 * h), h, grid_.inv.data());
            }
            // 必要な係数だけを取り出す時に、変換長と積のスケールを補正する。
            return G::Twiddle(G::mul(radix, G::invlength(len)));
        }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        template <bool Reduce, bool Last>
        [[gnu::target("avx2")]]
        static void products8(Word *dst, std::size_t len, const Channels &b, const Channels &a, std::size_t c,
                              std::size_t off)
        {
            using V = G::V;
            const auto groups = b.size();
            const Word *left[kMaxColors], *right[kMaxColors];
            for (std::size_t i = 0; i < groups; ++i)
            {
                left[i] = b[i].data() + (Reduce ? 2 * off : off);
                right[i] = a[(c + groups - i) % groups].data() + (Reduce ? 2 * off : (Last ? off : off / 2));
            }
            for (std::size_t j = 0; j < len; j += 8)
            {
                V acc0 = _mm256_setzero_si256(), acc1 = acc0;
                for (std::size_t i = 0; i < groups; ++i)
                {
                    V x0, x1, y0, y1;
                    if constexpr (Reduce)
                    {
                        x0 = G::load(left[i] + 2 * j);
                        x1 = G::load(left[i] + 2 * j + 8);
                        y0 = _mm256_srli_epi64(G::load(right[i] + 2 * j), 32);
                        y1 = _mm256_srli_epi64(G::load(right[i] + 2 * j + 8), 32);
                    }
                    else
                    {
                        x0 = G::load(left[i] + j);
                        x1 = _mm256_srli_epi64(x0, 32);
                        if constexpr (Last)
                        {
                            y0 = G::load(right[i] + j);
                            y1 = _mm256_srli_epi64(y0, 32);
                        }
                        else
                        {
                            const auto src = reinterpret_cast<const __m128i *>(right[i] + j / 2);
                            y0 = y1 = _mm256_cvtepu32_epi64(_mm_loadu_si128(src));
                        }
                    }
                    acc0 = _mm256_add_epi64(acc0, _mm256_mul_epu32(x0, y0));
                    acc1 = _mm256_add_epi64(acc1, _mm256_mul_epu32(x1, y1));
                }
                // 法の逆元を掛けて下位32ビットが等しい法の倍数を引く。
                // 積和の上位語を [0,p) に直しておくと、差に p を足した結果は 2p 未満。
                const V q0 = _mm256_mul_epu32(acc0, G::fill(G::kInverse));
                const V q1 = _mm256_mul_epu32(acc1, G::fill(G::kInverse));
                const V t0 = _mm256_mul_epu32(q0, G::fill(kMod));
                const V t1 = _mm256_mul_epu32(q1, G::fill(kMod));
                const V v = G::red(_mm256_blend_epi32(_mm256_srli_epi64(acc0, 32), acc1, 0xaa));
                const V high = _mm256_min_epu32(v, G::minus(v, G::fill(kMod)));
                const V sub = _mm256_blend_epi32(_mm256_srli_epi64(t0, 32), t1, 0xaa);
                V z = G::minus(G::plus(high, G::fill(kMod)), sub);
                if constexpr (Reduce)
                {
                    z = _mm256_permutevar8x32_epi32(z, _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7));
                }
                G::put(dst + j, z);
            }
        }
#endif

        // ビット反転順では x と -x の値が隣り合う。x²の値はその2点で等しい。
        template <bool Reduce, bool Last = false>
        Word product(View out, const Channels &b, const Channels &a, std::size_t c, std::size_t off) const
        {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            if (G::vectorized())
            {
                products8<Reduce, Last>(out.data(), out.size(), b, a, c, off);
                return G::kRadix;
            }
#endif
            const auto groups = b.size();
            constexpr std::size_t kChunk = 256;
            for (std::size_t base = 0; base < out.size(); base += kChunk)
            {
                const auto part = std::min(kChunk, out.size() - base);
                std::uint64_t sum[kChunk] = {};
                for (std::size_t i = 0; i < groups; ++i)
                {
                    const auto start = base + off;
                    const Word *x = b[i].data() + (Reduce ? 2 * start : start);
                    const Word *y = a[(c + groups - i) % groups].data() +
                                    (Reduce ? 2 * start + 1 : (Last ? start : start / 2));
                    for (std::size_t j = 0; j < part; ++j)
                    {
                        sum[j] +=
                            std::uint64_t{x[Reduce ? 2 * j : j]} * y[Reduce ? 2 * j : (Last ? j : j / 2)];
                    }
                }
                for (std::size_t j = 0; j < part; ++j)
                {
                    out[base + j] = static_cast<Word>(sum[j] % kMod);
                }
            }
            return 1;
        }

        // Q(x,y)Q(-x,y) の偶数次だけを取り出し、x² を次の x にする。
        void reduce(const Level &layer, Buffer &poly, std::size_t d, std::size_t q) const
        {
            const auto &[b, colors] = layer;
            for (std::size_t i = 0; i < poly.size() / 2; ++i)
            {
                const Word z = poly[2 * i];
                poly[i] = Add(z, z);
            }
            std::fill_n(poly.data() + poly.size() / 2, poly.size() / 2, Word{});
            const View result(b.back().data() + b.back().size(), b.front().size() / 2);
            for (std::size_t c = 0; c < b.size(); ++c)
            {
                const auto scale = inverse(result, product<true>(result, b, b, c, 0));
                for (std::size_t i = 0; i < (2 * q - 1) * r_; ++i)
                {
                    if (colors[i] != c)
                    {
                        continue;
                    }
                    const Word *src = result.data() + i * (pitch(d) / 2);
                    Word *dst = poly.data() + (i + r_) * (d / 2);
                    for (std::size_t x = 0; x < active(d) / 2; ++x)
                    {
                        dst[x] = Add(dst[x], G::normalize(G::times(src[x], scale)));
                    }
                }
            }
        }

        // C_j(x) = C′_j(x²) + Σ_i B_i(-x) C′_{j+1+i}(x²)。子の列を逆順にして畳み込む。
        void restore(const Level &layer, Buffer &poly, std::size_t d, std::size_t q) const
        {
            // 子の x を x^2 に置き換えるため、ビット反転順で隣り合う周波数の値が等しい。
            // d=2 なら B(0,y)=0 なので x の係数だけを掛ける。
            const std::size_t step = d == 2 ? 1 : pitch(d) / 2;
            const auto &[b, colors] = layer;
            const auto length = b.front().size();
            auto a = partition(b.back().data() + length, b.size(), length / (d == 2 ? 1 : 2));
            for (std::size_t j = 1; j < 2 * q; ++j)
            {
                for (std::size_t t = 0; t < r_; ++t)
                {
                    const auto row = (2 * q - 1 - j) * r_ + t;
                    std::copy_n(poly.data() + (j * r_ + t) * (d / 2), active(d) / 2,
                                a[colors[row]].data() + row * step);
                }
            }
            for (auto &channel : a)
            {
                forward(channel, b.size());
            }
            // 各色の更新で後から読む別の色を壊さないよう、先に C'(x²) を展開する。
            for (std::size_t i = poly.size() / 2; i-- > 0;)
            {
                poly[2 * i] = poly[i];
                poly[2 * i + 1] = 0;
            }
            // 各周波数で全色を掛け終えたら B は不要。短い区間ずつ上書きして逆変換する。
            // length は2冪なので全区間が同じ長さになり、積のスケールも共通。
            constexpr std::size_t kBatch = 256;
            alignas(64) Word tmp[kMaxColors][kBatch];
            Word radix = 1;
            for (std::size_t off = 0; off < length; off += kBatch)
            {
                const auto part = std::min(kBatch, length - off);
                for (std::size_t c = 0; c < b.size(); ++c)
                {
                    const View dst(tmp[c], part);
                    radix =
                        d == 2 ? product<false, true>(dst, b, a, c, off) : product<false>(dst, b, a, c, off);
                }
                for (std::size_t c = 0; c < b.size(); ++c)
                {
                    std::copy_n(tmp[c], part, b[c].data() + off);
                }
            }
            for (std::size_t c = 0; c < b.size(); ++c)
            {
                const View result = b[c];
                const auto scale = inverse(result, radix);
                for (std::size_t j = q; j-- > 0;)
                {
                    for (std::size_t t = 0; t < r_; ++t)
                    {
                        const auto row_id = (2 * q - 2 - j) * r_ + t;
                        if (colors[row_id] != c)
                        {
                            continue;
                        }
                        if (d == 2)
                        {
                            poly[(j * r_ + t) * 2 + 1] = G::normalize(G::times(result[row_id], scale));
                            continue;
                        }
                        const Word *row = result.data() + row_id * pitch(d);
                        for (std::size_t x = 0; x < active(d); ++x)
                        {
                            Word &v = poly[(j * r_ + t) * d + x];
                            v = Add(v, G::normalize(G::times(row[x], scale)));
                        }
                    }
                }
            }
        }

    public:
        Axis(Input h, Shape tail, std::size_t r, std::size_t width)
            : r_(r), p_(std::bit_ceil(width)), width_(width), grid_(max_length(tail)), poly_(p_ * r_)
        {
            reserve(tail);
            Word *data = grid_.storage.get();
            Buffer &poly = poly_;
            for (std::size_t i = 0; i < h.size(); ++i)
            {
                poly[(i % r_) * p_ + i / r_ + 1] = Add(0, kMod - h[i]);
            }
            for (std::size_t d = p_, q = 1; d > 1; d /= 2, q *= 2)
            {
                const auto [groups, length] = plan(tail, pitch(d), q);
                auto &[b, colors] = levels_.emplace_back();
                b = partition(data, groups, length);
                data += groups * length;
                colors.resize((2 * q - 1) * r_);
                if (groups > 1)
                {
                    // 色は i に各桁までの積で割った商を全て足した剰余。
                    // 1桁進む差分だけ更新し、各行での除算を避ける。
                    std::size_t block = 1, shift = 1;
                    for (auto dim : tail)
                    {
                        for (std::size_t j = 1; j < dim; ++j)
                        {
                            for (std::size_t i = 0; i < block; ++i)
                            {
                                auto v = colors[(j - 1) * block + i] + shift;
                                colors[j * block + i] =
                                    static_cast<std::uint8_t>(v < groups ? v : v - groups);
                            }
                        }
                        block *= dim;
                        shift = (shift * dim + 1) % groups;
                    }
                    for (std::size_t i = r_; i < colors.size(); ++i)
                    {
                        auto v = colors[i - r_] + shift;
                        colors[i] = static_cast<std::uint8_t>(v < groups ? v : v - groups);
                    }
                }
                for (std::size_t i = 0; i < q * r_; ++i)
                {
                    Word *row = b[colors[i]].data() + i * pitch(d);
                    if (d == 2)
                    {
                        row[0] = Add(0, kMod - poly[i * 2 + 1]);
                        continue;
                    }
                    for (std::size_t x = 0; x < active(d); ++x)
                    {
                        Word v = poly[i * d + x];
                        row[x] = (x & 1) ? Add(0, kMod - v) : v;
                    }
                }
                for (auto &channel : b)
                {
                    forward(channel, b.size());
                }
                if (d > 2)
                {
                    reduce(levels_.back(), poly, d, q);
                }
            }
        }

        // 復元で B を上書きするので各 Axis の使用は1回だけ。
        void compose(std::span<Word> out, Input a, Input inv_fact) &&
        {
            Buffer &poly = poly_;
            std::fill_n(poly.data() + out.size(), poly.size() - out.size(), Word{});
            for (std::size_t j = 0; j < out.size() / r_; ++j)
            {
                for (std::size_t t = 0; t < r_; ++t)
                {
                    poly[j * r_ + t] = Mul(a[j * r_ + t], inv_fact[j]);
                }
            }
            std::size_t d = 2;
            for (auto it = levels_.rbegin(); it != levels_.rend(); ++it)
            {
                restore(*it, poly, d, p_ / d);
                d *= 2;
            }
            for (std::size_t i = 0; i < out.size(); ++i)
            {
                out[i] = poly[(i % r_) * p_ + i / r_];
            }
        }
    };

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    template <bool Subtract>
    [[gnu::target("avx2")]]
    static void rank_zeta(Word *to, const Word *from, std::size_t step)
    {
        const auto p = _mm256_set1_epi32(kMod);
        std::size_t i = 0;
        for (; i + 8 <= step; i += 8)
        {
            auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(to + i));
            auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(from + i));
            if constexpr (Subtract)
            {
                const auto v = _mm256_sub_epi32(a, b);
                a = _mm256_min_epu32(v, _mm256_add_epi32(v, p));
            }
            else
            {
                const auto v = _mm256_add_epi32(a, b);
                a = _mm256_min_epu32(v, _mm256_sub_epi32(v, p));
            }
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(to + i), a);
        }
        for (; i < step; ++i)
        {
            to[i] = Add(to[i], Subtract ? kMod - from[i] : from[i]);
        }
    }
    // 18(p−1)^2 < 2^64。18項以内の積和を1回の Montgomery 除算で戻す。
    [[gnu::target("avx2")]]
    static __m256i rank_finish(__m256i lo, __m256i hi, __m256i sum)
    {
        constexpr Word p = kMod;
        const auto modulus = _mm256_set1_epi32(p);
        const auto multiple = _mm256_set1_epi32(2 * p);
        const auto factor = _mm256_set1_epi32(static_cast<int>(Word(2) - p));
        auto q0 = _mm256_mul_epu32(_mm256_mul_epu32(lo, factor), modulus);
        auto q1 = _mm256_mul_epu32(_mm256_mul_epu32(hi, factor), modulus);
        const auto upper = _mm256_blend_epi32(_mm256_srli_epi64(lo, 32), hi, 0xaa);
        const auto correction = _mm256_blend_epi32(_mm256_srli_epi64(q0, 32), q1, 0xaa);
        const auto h = _mm256_min_epu32(upper, _mm256_sub_epi32(upper, multiple));
        auto t = _mm256_add_epi32(_mm256_sub_epi32(h, correction), modulus);
        t = _mm256_min_epu32(t, _mm256_sub_epi32(t, multiple));
        t = _mm256_add_epi32(t, sum);
        t = _mm256_min_epu32(t, _mm256_sub_epi32(t, multiple));
        return _mm256_min_epu32(t, _mm256_sub_epi32(t, modulus));
    }
    // 階数 k と k+1 の畳み込みを同時に計算する。第2式は直前の x を再利用できる。
    // 右側の列がもう1項あるときだけ、最後に x[0] との積を第2式に加える。
    [[gnu::target("avx2")]]
    static void rank_pair(Word *dst, const Word *src, std::size_t pitch, std::size_t width, std::size_t count,
                          bool extend, const Word *x, std::size_t tx, const Word *y, std::size_t ty)
    {
        using V = __m256i;
        for (std::size_t i = 0; i < width; i += 8)
        {
            i = std::min(i, width - 8);
            V lo = _mm256_setzero_si256(), hi = lo, nextlo = lo, nexthi = lo;
            V prev = _mm256_loadu_si256(reinterpret_cast<const V *>(x + i + tx));
            for (std::size_t j = 0; j < count; ++j)
            {
                const auto a = _mm256_loadu_si256(reinterpret_cast<const V *>(x + i - j * tx));
                const auto b = _mm256_loadu_si256(reinterpret_cast<const V *>(y + i + j * ty));
                const auto bh = _mm256_srli_epi64(b, 32);
                lo = _mm256_add_epi64(lo, _mm256_mul_epu32(a, b));
                hi = _mm256_add_epi64(hi, _mm256_mul_epu32(_mm256_srli_epi64(a, 32), bh));
                nextlo = _mm256_add_epi64(nextlo, _mm256_mul_epu32(prev, b));
                nexthi = _mm256_add_epi64(nexthi, _mm256_mul_epu32(_mm256_srli_epi64(prev, 32), bh));
                prev = a;
            }
            if (extend)
            {
                const auto b = _mm256_loadu_si256(reinterpret_cast<const V *>(y + i + count * ty));
                nextlo = _mm256_add_epi64(nextlo, _mm256_mul_epu32(prev, b));
                nexthi = _mm256_add_epi64(
                    nexthi, _mm256_mul_epu32(_mm256_srli_epi64(prev, 32), _mm256_srli_epi64(b, 32)));
            }
            const auto val = _mm256_loadu_si256(reinterpret_cast<const V *>(src + i));
            const auto next = _mm256_loadu_si256(reinterpret_cast<const V *>(src + i + pitch));
            _mm256_storeu_si256(reinterpret_cast<V *>(dst + i), rank_finish(lo, hi, val));
            _mm256_storeu_si256(reinterpret_cast<V *>(dst + i + pitch), rank_finish(nextlo, nexthi, next));
        }
    }
    [[gnu::target("avx2")]]
    static void rank_product(Word *dst, const Word *src, std::size_t width, std::size_t count, const Word *x,
                             std::size_t tx, const Word *y, std::size_t ty)
    {
        using V = __m256i;
        for (std::size_t i = 0; i < width; i += 8)
        {
            i = std::min(i, width - 8);
            auto sum = _mm256_loadu_si256(reinterpret_cast<const V *>(src + i));
            for (std::size_t off = 0; off < count; off += 18)
            {
                V lo = _mm256_setzero_si256(), hi = lo;
                for (std::size_t j = off; j < std::min(count, off + 18); ++j)
                {
                    const auto a = _mm256_loadu_si256(reinterpret_cast<const V *>(x + i - j * tx));
                    const auto b = _mm256_loadu_si256(reinterpret_cast<const V *>(y + i + j * ty));
                    lo = _mm256_add_epi64(lo, _mm256_mul_epu32(a, b));
                    hi = _mm256_add_epi64(
                        hi, _mm256_mul_epu32(_mm256_srli_epi64(a, 32), _mm256_srli_epi64(b, 32)));
                }
                sum = rank_finish(lo, hi, sum);
            }
            _mm256_storeu_si256(reinterpret_cast<V *>(dst + i), sum);
        }
    }
#endif
    static void ranked(std::span<Word> result, Input g, Input dp, Shape dims, Shape order)
    {
        const std::size_t degree = dp.size() - 1, n = g.size();
        struct Column
        {
            std::size_t width, block, lower;
        };
        std::vector<Column> columns;
        // 同じ変数の d-1 個のコピーを用意する。実際に持つのはそのうち p 個を選ぶ状態だけ。
        // 各幅 d は2〜5で d−1≤2log₂ d。積が 2^18 以下なので階数は36以下。
        std::vector<std::uint8_t> rank(n);
        std::vector<std::size_t> pitch(degree + 1);
        Buffer fact(n), inv(n);
        rank[0] = 0;
        fact[0] = inv[0] = 1;
        std::size_t r = 1, left = degree;
        pitch[left] = 1;
        auto inverse = [](Word x)
        {
            Word y = 1;
            for (auto k = kMod - 2; k; k /= 2)
            {
                if (k & 1)
                {
                    y = Mul(y, x);
                }
                x = Mul(x, x);
            }
            return y;
        };
        for (auto d : dims)
        {
            columns.push_back({d, r, degree - left});
            for (std::size_t p = 1; p < d; ++p)
            {
                pitch[--left] = (p + 1) * r;
                const Word scale = inverse(static_cast<Word>(p));
                for (std::size_t i = p * r; i < (p + 1) * r; ++i)
                {
                    rank[i] = static_cast<std::uint8_t>(rank[i - r] + 1);
                    fact[i] = Mul(fact[i - r], static_cast<Word>(p));
                    inv[i] = Mul(inv[i - r], scale);
                }
            }
            r *= d;
        }
        auto padding = [](std::size_t stride)
        {
            return stride % 128 ? stride : stride + 16;
        };
        const auto zeta = [&]<bool subtract>(Word *a, std::size_t size, std::size_t axes)
        {
            for (std::size_t i = 0; i < axes; ++i)
            {
                auto [d, step, below] = columns[subtract ? axes - 1 - i : i];
                if (!subtract && i + 1 == axes)
                {
                    --d;
                }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                const bool simd = step >= 8 && ntt_avx2_available();
#endif
                for (std::size_t block = 0; block < size; block += d * step)
                {
                    for (std::size_t t = 1; t < d; ++t)
                    {
                        const auto phase = subtract ? d - t : t;
                        for (std::size_t u = phase; u < d; ++u)
                        {
                            const auto p = subtract ? u : d - 1 - u + t;
                            const auto low = rank[block] + (subtract ? p : p - phase);
                            const auto high = rank[block] + below + (subtract ? d - 1 : p - 1);
                            for (std::size_t k = low; k <= high; ++k)
                            {
                                auto to = a + padding(size) * k + block + p * step;
                                auto from = to - step;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                                if (simd)
                                {
                                    rank_zeta<subtract>(to, from, step);
                                    continue;
                                }
#endif
                                for (std::size_t j = 0; j < step; ++j)
                                {
                                    to[j] = Add(subtract ? kMod - from[j] : from[j], to[j]);
                                }
                            }
                        }
                    }
                }
            }
        };
        // 高階の導関数から順に不要になるので、その領域を次の軸の h に割り当てる。
        std::size_t count = 0;
        for (std::size_t i = 0; i <= degree; ++i)
        {
            pitch[i] = padding(pitch[i]);
            count += pitch[i] * (degree + 1 - i);
        }
        std::size_t capacity = count;
        for (auto [d, step, below] : columns)
        {
            const auto added = padding((d - 1) * step) * (below + d - 1);
            capacity = std::max(capacity, count + added);
            for (std::size_t i = 0; i + 1 < d; ++i)
            {
                count -= pitch[degree - below - i] * (below + i + 1);
            }
        }
        auto storage = CompositionGrid::make_storage(capacity, false);
        std::vector<Word *> values(degree + 1);
        Word *next = storage.get();
        for (std::size_t i = 0; i <= degree; ++i)
        {
            values[i] = next;
            next += pitch[i] * (degree + 1 - i);
            for (std::size_t j = 1; j <= degree - i; ++j)
            {
                values[i][pitch[i] * j] = 0;
            }
            values[i][0] = dp[i];
        }
        for (std::size_t axis = 0; axis < columns.size(); ++axis)
        {
            auto [d, step, below] = columns[axis];
            const auto size = (d - 1) * step;
            bool vector = false;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            vector = step >= 8 && ntt_avx2_available();
#endif
            const auto scale = vector ? Word((std::uint64_t{1} << 32) % kMod) : Word(1);
            const auto jump = padding(size);
            std::span<Word> h(next, jump * (below + d - 1));
            std::fill(h.begin(), h.end(), Word{});
            for (std::size_t i = 0; i < size; ++i)
            {
                h[jump * rank[i] + i] = Mul(Mul(g[order[i + step]], fact[i + step]), scale);
            }
            zeta.template operator()<false>(h.data(), size, axis + 1);
            for (std::size_t p = 1; p < d; ++p)
            {
                const auto offset = (p - 1) * step;
                for (std::size_t u = 0; u <= degree - below - p; ++u)
                {
                    auto a = values[u] + offset;
                    std::copy_n(a, step, a + step);
                    const auto lhs = values[u + 1] + offset;

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                    if (vector)
                    {
                        constexpr std::size_t kBatch = 32;
                        for (std::size_t off = 0; off < step; off += kBatch)
                        {
                            const auto width = std::min(kBatch, step - off);
                            const auto i = (width < 8 ? step - 8 : off);
                            auto block = rank.data() + i;
                            std::uint8_t mn = block[0], mx = mn;
                            for (std::size_t j = 0; j < std::max<std::size_t>(8, width); ++j)
                            {
                                mn = std::min(mn, block[j]);
                                mx = std::max(mx, block[j]);
                            }
                            const auto hi = mx + p - 1;
                            const auto lo = u == 0 ? mn + p - 1 : 0;
                            for (std::size_t k = 0; k < degree - u; ++k)
                            {
                                auto low = a + pitch[u] * (k + 1) + i;
                                if (k < lo)
                                {
                                    std::fill_n(low + step, std::max<std::size_t>(8, width), 0);
                                    continue;
                                }
                                const auto top = std::min(k, hi);
                                // 共通の積を17項以内にすると、追加の1項を含めても18項以内。
                                if (k + 1 < degree - u && top < 17)
                                {
                                    rank_pair(low + step, low, pitch[u], std::max<std::size_t>(8, width),
                                              top + 1, k < hi, lhs + pitch[u + 1] * k + i, pitch[u + 1],
                                              h.data() + offset + i, jump);
                                    ++k;
                                    continue;
                                }
                                rank_product(low + step, low, std::max<std::size_t>(8, width), top + 1,
                                             lhs + pitch[u + 1] * k + i, pitch[u + 1], h.data() + offset + i,
                                             jump);
                            }
                        }
                        continue;
                    }
#endif
                    constexpr std::size_t group = 32;
                    for (std::size_t i = 0; i < step; i += group)
                    {
                        const auto chunk = std::min(step - i, group);
                        std::uint8_t mn = rank[i], mx = mn;
                        for (std::size_t j = 0; j < chunk; ++j)
                        {
                            mn = std::min(mn, rank[i + j]);
                            mx = std::max(mx, rank[i + j]);
                        }
                        const auto hi = mx + p - 1;
                        const auto lo = u == 0 ? mn + p - 1 : 0;
                        for (std::size_t k = 0; k < degree - u; ++k)
                        {
                            auto low = a + pitch[u] * (k + 1);
                            if (k < lo)
                            {
                                std::fill_n(low + step + i, chunk, 0);
                                continue;
                            }
                            const auto top = std::min(k, hi);
                            std::uint64_t tmp[group];
                            for (std::size_t t = 0; t < chunk; ++t)
                            {
                                tmp[t] = low[i + t];
                            }
                            for (std::size_t j = 0; j <= top; ++j)
                            {
                                if (j == 18)
                                {
                                    for (std::size_t t = 0; t < chunk; ++t)
                                    {
                                        tmp[t] %= kMod;
                                    }
                                }
                                const auto x = lhs + pitch[u + 1] * (k - j) + i,
                                           y = h.data() + jump * j + offset + i;
                                for (std::size_t t = 0; t < chunk; ++t)
                                {
                                    tmp[t] += std::uint64_t(x[t]) * y[t];
                                }
                            }
                            for (std::size_t t = 0; t < chunk; ++t)
                            {
                                low[step + i + t] = static_cast<Word>(tmp[t] % kMod);
                            }
                        }
                    }
                }
                next = values.back();
                values.pop_back();
            }
        }
        auto &all = values.front();
        zeta.template operator()<true>(all, n, columns.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            result[order[i]] = Mul(all[pitch[0] * rank[i] + i], inv[i]);
        }
    }

public:
    Buffer run(Shape dims, Input f, Input g)
    {
        if (f.size() > kLimit)
        {
            throw std::length_error("multivariate_fps_compose: outer exceeds 2^18");
        }
        std::vector<std::pair<std::size_t, std::size_t>> axes;
        std::size_t n = 1, count = 1;
        for (auto width : dims)
        {
            if (width == 0)
            {
                throw std::invalid_argument("multivariate_fps_compose: zero dimension");
            }
            if (width > kLimit / n)
            {
                throw std::length_error("multivariate_fps_compose: product exceeds 2^18");
            }
            if (width > 1)
            {
                axes.emplace_back(width, n);
            }
            n *= width;
            count += width - 1;
        }
        if (g.size() != n)
        {
            throw std::invalid_argument("multivariate_fps_compose: inner size mismatch");
        }
        Buffer result(n);
        const Word c = g.front() % kMod;
        if (c == 0)
        {
            f = f.first(std::min(count, f.size()));
        }
        while (!f.empty() && f.back() % kMod == 0)
        {
            f = f.first(f.size() - 1);
        }
        if (f.empty())
        {
            return result;
        }
        if (f.size() <= 2)
        {
            if (f.size() == 2)
            {
                for (std::size_t i = 0; i < n; ++i)
                {
                    result[i] = Mul(f[1], g[i]);
                }
            }
            result[0] = Add(result[0], f.front() % kMod);
            return result;
        }
        const auto nonzero = [](Word value)
        {
            return value % kMod != 0;
        };
        const auto term = std::find_if(g.begin() + 1, g.end(), nonzero);
        if (term == g.end())
        {
            for (std::size_t i = f.size(); i-- > 0;)
            {
                result[0] = static_cast<Word>((std::uint64_t{c} * result[0] + f[i]) % kMod);
            }
            return result;
        }
        // G-c が単項式なら、各変数で最初に消える冪までを直接計算する。
        const auto other = std::find_if(term + 1, g.end(), nonzero);
        if (other == g.end())
        {
            const auto stride = static_cast<std::size_t>(term - g.begin());
            auto terms = f.size();
            for (auto [width, step] : axes)
            {
                if (auto j = (stride / step) % width)
                {
                    terms = std::min(terms, 1 + (width - 1) / j);
                }
            }
            // c = 0 ならテイラーシフトも階乗表も不要。
            const auto dp = c == 0 ? Buffer{} : derivatives(f, c, terms);
            Word power = 1;
            for (std::size_t i = 0; i < terms; ++i)
            {
                const auto coeff = c == 0 ? f[i] : Mul(dp[i], inv_fact_[i]);
                result[i * stride] = Mul(coeff, power);
                power = Mul(power, *term);
            }
            return result;
        }
        // 全ての非定数項の総次数が上限の半分を超えれば (G-c)^2=0。
        const auto high = [&](std::size_t j)
        {
            std::size_t degree = 0;
            for (auto [width, step] : axes)
            {
                degree += j / step % width;
            }
            return 2 * degree >= count;
        };
        auto cursor = term;
        while (cursor != g.end() && high(static_cast<std::size_t>(cursor - g.begin())))
        {
            cursor = std::find_if(cursor + 1, g.end(), nonzero);
        }
        if (cursor == g.end())
        {
            const auto dp = derivatives(c == 0 ? f.first(2) : f, c, 2);
            result[0] = dp[0];
            for (std::size_t j = 1; j < n; ++j)
            {
                result[j] = Mul(dp[1], g[j]);
            }
            return result;
        }
        Buffer dp = derivatives(f, c, count);
        if (std::none_of(dp.begin() + 1, dp.end(),
                         [](Word v)
                         {
                             return v != 0;
                         }))
        {
            result[0] = dp.front();
            return result;
        }
        std::sort(axes.begin(), axes.end(),
                  [](const auto &a, const auto &b)
                  {
                      return a.first > b.first;
                  });
        // 軸の幅が十分に広く F が短いときは、全変数の冪をまとめて計算する。
        if (axes.size() >= 2 && axes.size() <= 3 && axes.back().first >= 16 &&
            f.size() <= (axes.size() == 2 && axes.back().first >= 64 ? 96 : 48))
        {
            Buffer h(n);
            for (std::size_t i = 1; i < n; ++i)
            {
                h[i] = g[i] % kMod;
            }
            blocked(result, dp, h, std::min(count, f.size()), dims);
            return result;
        }
        // 先に処理した軸を下位桁に集める。order は元の配列への添字。
        std::vector<std::size_t> order(n), shape;
        std::size_t r = 1;
        for (auto [width, step] : axes)
        {
            for (std::size_t j = 1; j < width; ++j)
            {
                for (std::size_t i = 0; i < r; ++i)
                {
                    order[j * r + i] = order[i] + step * j;
                }
            }
            r *= width;
        }

        if (n >= 81 && (axes.front().first <= 4 || (axes.front().first == 5 && f.size() > 8)))
        {
            for (auto axis : axes)
            {
                shape.push_back(axis.first);
            }
            ranked(result, g, dp, shape, order);
            return result;
        }
        r = 1;
        for (const auto &axis : axes)
        {
            const auto width = axis.first;
            // dp[u*r+i] は、未処理の変数を 0 とした F^(u)(G) の係数 i。
            // 今回の変数 x を戻すとき、G の増分を x*h と書く。
            count -= width - 1;
            const auto block = r * width;
            Buffer h(block - r), next(count * block);
            for (std::size_t i = r; i < block; ++i)
            {
                h[i - r] = g[order[i]] % kMod;
            }
            if (std::none_of(h.begin() + 1, h.end(),
                             [](Word v)
                             {
                                 return v != 0;
                             }))
            {
                Word power = 1;
                for (std::size_t m = 0; m < width; ++m)
                {
                    const Word scale = Mul(power, inv_fact_[m]);
                    for (std::size_t u = 0; u < count; ++u)
                    {
                        for (std::size_t i = 0; i < r; ++i)
                        {
                            next[(u * width + m) * r + i] = Mul(dp[(u + m) * r + i], scale);
                        }
                    }
                    power = Mul(power, h.front());
                }
            }
            else
            {
                const auto u = std::min(f.size(), count) - 1;
                auto out = std::span(next).subspan(u * block, block);
                auto a = Input(dp).subspan(u * r, block);
                const auto terms = std::min(width, f.size() - u);
                if (u + 1 == f.size())
                {
                    std::copy_n(a.data(), r, out.data());
                }
                else if (r == 1 && width >= 32 && terms <= 20)
                {
                    blocked(out, a, h, terms);
                }
                else if (r == 1 && width >= 32)
                {
                    const auto leading =
                        1 + static_cast<std::size_t>(std::find_if(h.begin(), h.end(), nonzero) - h.begin());
                    const auto m = std::min(terms, 1 + (width - 1) / leading);
                    Buffer outer(m), inner(width);
                    for (std::size_t j = 0; j < m; ++j)
                    {
                        outer[j] = Mul(a[j], inv_fact_[j]);
                    }
                    std::copy_n(h.data(), width - 1, inner.data() + 1);
                    if (m == 2)
                    {
                        out[0] = outer[0];
                        for (std::size_t j = leading; j < width; ++j)
                        {
                            out[j] = Mul(outer[1], inner[j]);
                        }
                    }
                    else if (width - std::bit_floor(width - 1) <= leading)
                    {
                        const auto reduced = width - leading;
                        auto tail = CompositionGrid(reduced).compose(outer, inner, m - 1, leading, 1);
                        tail.resize(reduced);
                        auto product = ntt_.convolution_normalized(std::move(tail),
                                                                   {inner.begin() + leading, inner.end()});
                        out[0] = outer[0];
                        std::copy_n(product.data(), reduced, out.data() + leading);
                    }
                    else
                    {
                        const auto poly = CompositionGrid(width).compose(outer, inner, m, leading);
                        std::copy_n(poly.data(), width, out.data());
                    }
                }
                else if (width <= 16 || terms <= 8 || (terms <= 16 && r == 1))
                {
                    small(out, a, h, shape, r, terms);
                }
                else
                {
                    Axis(h, shape, r, width).compose(out, a, inv_fact_);
                }
                if (u > 0)
                {
                    // 合成は最も高い階数で1回だけ。残りは連鎖律で各1回の積に帰着する。
                    shape.push_back(width - 1);
                    Buffer inverse(width);
                    Word fac = 1;
                    for (std::size_t j = 1; j < width; ++j)
                    {
                        inverse[j] = Mul(inv_fact_[j], fac);
                        fac = Mul(fac, static_cast<Word>(j));
                        for (std::size_t i = 0; i < r; ++i)
                        {
                            Word &v = h[(j - 1) * r + i];
                            v = Mul(v, static_cast<Word>(j));
                        }
                    }
                    auto descend = [&](auto &&apply)
                    {
                        for (std::size_t k = u; k-- > 0;)
                        {
                            auto cur = std::span(next).subspan(k * block, block);
                            std::copy_n(dp.data() + k * r, r, cur.data());
                            const auto part = apply(Input(next).subspan((k + 1) * block, block - r));
                            for (std::size_t j = 1; j < width; ++j)
                            {
                                for (std::size_t i = 0; i < r; ++i)
                                {
                                    cur[j * r + i] = Mul(part[(j - 1) * r + i], inverse[j]);
                                }
                            }
                        }
                    };
                    if (shape.size() <= 3 && block >= 256)
                    {
                        FixedProducts plan(shape, h);
                        descend(
                            [&](Input input)
                            {
                                return plan.multiply(input, input.size());
                            });
                    }
                    else
                    {
                        descend(
                            [&](Input input)
                            {
                                return multivariate_convolution(shape, h, input);
                            });
                    }
                    shape.pop_back();
                }
            }
            shape.push_back(width);
            r = block;
            dp = std::move(next);
        }
        for (std::size_t i = 0; i < n; ++i)
        {
            result[order[i]] = dp[i];
        }
        return result;
    }
};
} // namespace detail

inline std::vector<std::uint32_t> multivariate_fps_compose(std::span<const std::size_t> dimensions,
                                                           std::span<const std::uint32_t> outer,
                                                           std::span<const std::uint32_t> inner)
{
    return detail::MultivariateComposer{}.run(dimensions, outer, inner);
}
#endif
