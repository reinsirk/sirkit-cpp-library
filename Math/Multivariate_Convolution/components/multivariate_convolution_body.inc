#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_MULTIVARIATE_CONVOLUTION_DEFINED
#define SIRKIT_MULTIVARIATE_CONVOLUTION_DEFINED
namespace detail
{
class MultivariateProduct
{
    using Word = std::uint32_t;
    using Wide = std::uint64_t;
    using Input = std::span<const Word>;
    using Shape = std::span<const int>;
    using Buffer = std::vector<Word>;
    static constexpr Word kMod = NTT<>::modulus();
    static constexpr int kMaxAxes = 18;

    // 各軸の幅を 2d-1 に広げれば、次数を足しても繰り上がらない。
    static Buffer Packed(Shape dims, Input a, Input b)
    {
        std::vector<int> index(a.size());
        int stride = 1, space = 1;
        for (const int d : dims)
        {
            for (int j = 1; j < d; ++j)
            {
                for (int i = 0; i < stride; ++i)
                {
                    index[j * stride + i] = j * space + index[i];
                }
            }
            stride *= d;
            space *= 2 * d - 1;
        }
        Buffer x(index.back() + 1), y(x.size());
        for (int i = 0; i < stride; ++i)
        {
            x[index[i]] = a[i] % kMod;
            y[index[i]] = b[i] % kMod;
        }
        auto product = NTT<>{}.convolution_normalized(std::move(x), std::move(y));
        Buffer result(a.size());
        for (int i = 0; i < stride; ++i)
        {
            result[i] = product[index[i]];
        }
        return result;
    }

    template <bool Subtract>
    static void Combine(Word *to, const Word *from, int count)
    {
        const auto combine = [](Word x, Word y)
        {
            const Word value = Subtract ? x - y : x + y;
            return std::min(value, Subtract ? value + kMod : value - kMod);
        };
        int i = 0;
        // 行同士の演算を8個ずつまとめ、自動ベクトル化できる形にする。
        for (; i + 8 <= count; i += 8)
        {
            Word lane[8];
            for (int j = 0; j < 8; ++j)
            {
                lane[j] = combine(to[i + j], from[i + j]);
            }
            std::copy_n(lane, 8, to + i);
        }
        for (; i < count; ++i)
        {
            to[i] = combine(to[i], from[i]);
        }
    }

    // 二項変換。各軸で隣り合う行の加算を繰り返し、逆変換では逆順に引く。
    // 軸同士は可換。stride を渡すと同じ更新を受ける連続部分をまとめて扱える。
    template <bool Inverse, class Step>
    static void Pascal(Shape dims, int size, int stride, Step step)
    {
        for (const int d : dims)
        {
            for (int base = 0; base < size; base += stride * d)
            {
                for (int turn = 1; turn < d; ++turn)
                {
                    const int first = Inverse ? d - turn : turn;
                    for (int j = first; j < d; ++j)
                    {
                        const int digit = Inverse ? j : d - 1 - (j - first);
                        step(base + digit * stride, stride);
                    }
                }
            }
            stride *= d;
        }
    }

    // 総次数 r 未満は逆変換に不要。高次側から上書きすれば入力が残る。
    static void MultiplyRanks(Word *x, const Word *y, int r, int total)
    {
        for (int k = std::min(2 * r, total); k >= r; --k)
        {
            Wide sum = 0;
            int j = 0;
            // (mod-1) + 18*(mod-1)^2 は uint64_t に収まる。
            for (; j + 18 <= 2 * r - k; j += 18)
            {
                for (int z = 0; z < 18; ++z)
                {
                    sum += Wide{x[r - j - z]} * y[k - r + j + z];
                }
                sum %= kMod;
            }
            for (; j <= 2 * r - k; ++j)
            {
                sum += Wide{x[r - j]} * y[k - r + j];
            }
            x[k] = static_cast<Word>(sum % kMod);
        }
    }

    static Buffer Ranked(Shape dims, Input a, Input b, int total)
    {
        const int n = static_cast<int>(a.size());
        Buffer factorial(total + 1), inverse_factorial(total + 1), inverse(total + 1);
        factorial[0] = inverse_factorial[0] = inverse[1] = 1;
        for (Word i = 1; i <= static_cast<Word>(total); ++i)
        {
            if (i > 1)
            {
                inverse[i] = kMod - Wide{kMod / i} * inverse[kMod % i] % kMod;
            }
            factorial[i] = Wide{factorial[i - 1]} * i % kMod;
            inverse_factorial[i] = Wide{inverse_factorial[i - 1]} * inverse[i] % kMod;
        }

        // 多重指数 s の総次数と各桁の階乗の積 s!、1/s! を求める。
        Buffer scale(n), normalization(n);
        std::vector<int> degree(n);
        scale[0] = normalization[0] = 1;
        int stride = 1;
        for (const int d : dims)
        {
            for (int j = 1; j < d; ++j)
            {
                for (int k = 0; k < stride; ++k)
                {
                    scale[j * stride + k] = Wide{scale[k]} * factorial[j] % kMod;
                    normalization[j * stride + k] = Wide{normalization[k]} * inverse_factorial[j] % kMod;
                    degree[j * stride + k] = degree[k] + j;
                }
            }
            stride *= d;
        }

        // 下位軸は小さい作業領域で処理する。上位の添字の総次数が h なら
        // 順変換で保持するのは上位次数 h,h-1,...,0 の h+1 段だけ。
        int block = 1, split = 0, low_degree = 0;
        while (split < static_cast<int>(dims.size()) && block * dims[split] <= 128)
        {
            block *= dims[split];
            low_degree += dims[split] - 1;
            ++split;
        }
        const auto upper = dims.subspan(split);
        const auto lower = dims.first(split);
        const int rows = n / block;
        std::vector<int> offset(rows + 1);
        for (int i = 0; i < rows; ++i)
        {
            offset[i + 1] = offset[i] + (degree[i * block] + 1) * block;
        }
        Buffer x(offset[rows]), y(offset[rows]);
        for (int i = 0; i < rows; ++i)
        {
            for (int j = 0; j < block; ++j)
            {
                const int t = i * block + j;
                x[offset[i] + j] = Wide{a[t]} * scale[t] % kMod;
                y[offset[i] + j] = Wide{b[t]} * scale[t] % kMod;
            }
        }
        Pascal<false>(upper, rows, 1, [&](int start, int step)
        {
            for (int i = start; i < start + step; ++i)
            {
                const int count = offset[i + 1] - offset[i] - block;
                Combine<false>(x.data() + offset[i] + block, x.data() + offset[i - step], count);
                Combine<false>(y.data() + offset[i] + block, y.data() + offset[i - step], count);
            }
        });

        const int width = (total + 8) & ~7;
        Buffer left(width * block), right(left.size()), output(x.size());
        for (int row = 0; row < rows; ++row)
        {
            const int h = degree[row * block];
            // ここでは上下を合わせた総次数が同じ項をそろえて変換する。
            std::fill(left.begin(), left.end(), 0);
            std::fill(right.begin(), right.end(), 0);
            for (int i = 0; i < block; ++i)
            {
                const int last = i * width + h + degree[i];
                for (int j = 0; j <= h; ++j)
                {
                    left[last - j] = x[offset[row] + i + j * block];
                    right[last - j] = y[offset[row] + i + j * block];
                }
            }
            Pascal<false>(lower, width * block, width, [&](int i, int step)
            {
                Combine<false>(left.data() + i, left.data() + i - step, step);
                Combine<false>(right.data() + i, right.data() + i - step, step);
            });
            for (int i = 0; i < block; ++i)
            {
                MultiplyRanks(left.data() + i * width, right.data() + i * width, h + degree[i], total);
            }
            Pascal<true>(lower, width * block, width, [&](int i, int step)
            {
                Combine<true>(left.data() + i, left.data() + i - step, step);
            });
            // 逆変換で必要な上位次数は h 以上。各桁を反転した行の長さに一致する。
            for (int i = 0; i < block; ++i)
            {
                for (int j = 0; j <= total - low_degree - h; ++j)
                {
                    output[offset[rows - 1 - row] + i + j * block] = left[i * width + h + degree[i] + j];
                }
            }
        }
        Pascal<true>(upper, rows, 1, [&](int start, int step)
        {
            for (int i = start; i < start + step; ++i)
            {
                const int rev = rows - 1 - i;
                Combine<true>(output.data() + offset[rev], output.data() + offset[rev + step] + block,
                              offset[rev + 1] - offset[rev]);
            }
        });
        for (int i = 0; i < rows; ++i)
        {
            for (int j = 0; j < block; ++j)
            {
                const int t = i * block + j;
                scale[t] = Wide{output[offset[rows - 1 - i] + j]} * normalization[t] % kMod;
            }
        }
        return scale;
    }

    static constexpr int kChunk = 64;

    struct Plan
    {
        int mask = 0, length = 0, rows = 0;
        Wide cost = ~Wide{0};
    };

    // NTT を行う軸を高々3個選ぶ。幅が近くても変換長の切り上げにより
    // 費用が変わるため、幅の順に固定せず全候補を比較する。
    static Plan Choose(Shape dims)
    {
        const int axes = static_cast<int>(dims.size());
        Plan best;
        const auto consider = [&](int mask, int space)
        {
            const int length = std::bit_ceil(static_cast<unsigned>(space));
            if (length < kChunk)
            {
                return;
            }
            int rows = 1;
            Wide products = 1;
            for (int i = 0; i < axes; ++i)
            {
                if ((mask >> i & 1) == 0)
                {
                    const int d = dims[i];
                    rows *= d;
                    // 2つの次数の和が d 未満になる組数。
                    products *= static_cast<Wide>(d) * (d + 1) / 2;
                }
            }
            // 周波数ごとの積の個数に、行の変換と配置の負担を加えた目安。
            const int row_cost = 16 + 4 * std::bit_width(static_cast<unsigned>(length));
            const Wide cost = length * (products + row_cost * rows);
            if (cost < best.cost)
            {
                best = {mask, length, rows, cost};
            }
        };
        for (int i = 0; i < axes; ++i)
        {
            const int space = 2 * dims[i] - 1;
            consider(1 << i, space);
            for (int j = 0; j < i; ++j)
            {
                const int mask = (1 << i) | (1 << j);
                const int pair = space * (2 * dims[j] - 1);
                consider(mask, pair);
                for (int k = 0; k < j; ++k)
                {
                    consider(mask | (1 << k), pair * (2 * dims[k] - 1));
                }
            }
        }
        return best;
    }

    // i は外側の桁で指定する行番号。各桁で j <= i なら、もう一方の
    // 行番号は繰り下がりなしの i-j になる。行を降順に処理し、x に上書きする。
    static void MultiplyRows(Word *x, const Word *y, const std::vector<std::vector<int>> &pairs)
    {
        for (int i = static_cast<int>(pairs.size()) - 1; i >= 0; --i)
        {
            Wide sum[kChunk]{};
            int used = 0;
            for (const int j : pairs[i])
            {
                if (used == 17)
                {
                    // 上位32ビットだけ剰余に換算する。
                    // 2^32 mod p = 301989884 なので、さらに17積を足しても64ビットに収まる。
                    for (auto &v : sum)
                    {
                        v = (v >> 32) * ((Wide{1} << 32) % kMod) + static_cast<Word>(v);
                    }
                    used = 0;
                }
                const Word *left = x + j * kChunk;
                const Word *right = y + (i - j) * kChunk;
                for (int k = 0; k < kChunk; ++k)
                {
                    sum[k] += Wide{left[k]} * right[k];
                }
                ++used;
            }
            for (int k = 0; k < kChunk; ++k)
            {
                x[i * kChunk + k] = sum[k] % kMod;
            }
        }
    }

    static Buffer Split(Shape dims, Plan plan, Input a, Input b)
    {
        const int rows = plan.rows, length = plan.length;
        // 元配列での添字は index[行] + offset[列]。code は桁を広げた後の列番号。
        std::vector<int> index(rows), offset(a.size() / rows), code(offset.size());
        std::vector<std::vector<int>> pairs(rows);
        pairs[0] = {0};
        int stride = 1, columns = 1, space = 1, row_stride = 1;
        for (int i = 0; i < static_cast<int>(dims.size()); ++i)
        {
            const int d = dims[i];
            if (plan.mask >> i & 1)
            {
                for (int j = 1; j < d; ++j)
                {
                    for (int k = 0; k < columns; ++k)
                    {
                        offset[j * columns + k] = offset[k] + j * stride;
                        code[j * columns + k] = code[k] + j * space;
                    }
                }
                columns *= d;
                space *= 2 * d - 1;
            }
            else
            {
                for (int j = 1; j < d; ++j)
                {
                    for (int k = 0; k < row_stride; ++k)
                    {
                        const int row = j * row_stride + k;
                        index[row] = index[k] + j * stride;
                        auto &list = pairs[row];
                        list.reserve((j + 1) * pairs[k].size());
                        for (int t = 0; t <= j; ++t)
                        {
                            for (const int p : pairs[k])
                            {
                                list.push_back(t * row_stride + p);
                            }
                        }
                    }
                }
                row_stride *= d;
            }
            stride *= d;
        }

        // 64個の周波数をまとめ、対応する全行を連続した領域に置く。
        Buffer x(rows * length), y(x.size()), left(length), right(length);
        NTT<> ntt;
        for (int i = 0; i < rows; ++i)
        {
            std::fill(left.begin(), left.end(), 0);
            std::fill(right.begin(), right.end(), 0);
            for (int u = 0; u < columns; ++u)
            {
                const int pos = index[i] + offset[u];
                left[code[u]] = a[pos] % kMod;
                right[code[u]] = b[pos] % kMod;
            }
            ntt.transform(left);
            ntt.transform(right);
            for (int t = 0; t < length; t += kChunk)
            {
                std::copy_n(left.data() + t, kChunk, x.data() + rows * t + i * kChunk);
                std::copy_n(right.data() + t, kChunk, y.data() + rows * t + i * kChunk);
            }
        }
        for (int t = 0; t < length; t += kChunk)
        {
            MultiplyRows(x.data() + t * rows, y.data() + t * rows, pairs);
        }
        Buffer result(a.size());
        for (int i = 0; i < rows; ++i)
        {
            for (int t = 0; t < length; t += kChunk)
            {
                std::copy_n(x.data() + rows * t + i * kChunk, kChunk, left.data() + t);
            }
            ntt.transform(left, true);
            for (int u = 0; u < columns; ++u)
            {
                result[index[i] + offset[u]] = left[code[u]];
            }
        }
        return result;
    }

    static Buffer Colored(Shape dims, Input a, Input b)
    {
        const int groups = static_cast<int>(dims.size());
        const int n = static_cast<int>(a.size());
        const int length = std::bit_ceil(static_cast<unsigned>(2 * n - 1));
        std::vector<Buffer> x(groups, Buffer(length)), y = x;
        std::vector<int> color(n);
        // 各桁境界で floor(i/stride) を足したものが色。桁を一つ上げるときの
        // 増分は、直前までの色と一斉に繰り上がる境界の数から求める。
        int stride = 1;
        for (int j = 0; j < groups; ++j)
        {
            const int last = stride * dims[j];
            const int delta = (color[stride - 1] + j) % groups;
            for (int i = stride; i < last; ++i)
            {
                const int sum = color[i - stride] + delta;
                color[i] = sum >= groups ? sum - groups : sum;
            }
            stride = last;
        }
        for (int i = 0; i < n; ++i)
        {
            x[color[i]][i] = a[i] % kMod;
            y[color[i]][i] = b[i] % kMod;
        }
        NTT<> ntt;
        for (int c = 0; c < groups; ++c)
        {
            ntt.transform(x[c]);
            ntt.transform(y[c]);
        }
        // 4軸以上なので変換長は8の倍数。色の和をそのまま添字に使い、最後に折り返す。
        for (int i = 0; i < length; i += 8)
        {
            using Pack = std::array<Wide, 8>;
            std::array<Pack, 2 * kMaxAxes> product;
            std::fill_n(product.begin(), 2 * groups, Pack{});
            for (int c = 0; c < groups; ++c)
            {
                for (int d = 0; d < groups; ++d)
                {
                    for (int j = 0; j < 8; ++j)
                    {
                        product[c + d][j] += Wide{x[c][i + j]} * y[d][i + j];
                    }
                }
            }
            // 折り返した後も各色への寄与は18項以内。
            for (int c = 0; c < groups; ++c)
            {
                for (int j = 0; j < 8; ++j)
                {
                    x[c][i + j] = (product[c][j] + product[c + groups][j]) % kMod;
                }
            }
        }
        for (auto &row : x)
        {
            ntt.transform(row, true);
        }
        Buffer result(n);
        for (int i = 0; i < n; ++i)
        {
            result[i] = x[color[i]][i];
        }
        return result;
    }

public:
    static Buffer Compute(std::span<const std::size_t> dimensions, Input a, Input b)
    {
        constexpr std::size_t kMaxSize = std::size_t{1} << kMaxAxes;
        std::array<int, kMaxAxes> widths;
        std::size_t n = 1;
        int axes = 0, total = 0;
        for (const auto dimension : dimensions)
        {
            if (dimension == 0)
            {
                throw std::invalid_argument("multivariate_convolution: zero dimension");
            }
            if (dimension > kMaxSize / n)
            {
                throw std::length_error("multivariate_convolution: product exceeds 2^18");
            }
            if (dimension > 1)
            {
                widths[axes++] = static_cast<int>(dimension);
                total += static_cast<int>(dimension) - 1;
                n *= dimension;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (a.size() != n || b.size() != n)
        {
            throw std::invalid_argument("multivariate_convolution: sizes do not match dimensions");
        }
#endif
        const Shape dims(widths.data(), axes);
        if (axes <= 3)
        {
            return Packed(dims, a, b);
        }
        const Plan plan = Choose(dims);
        const bool rank = total <= 6 * axes && total * total <= 200 * axes;
        // 列挙する積の数を O(軸数 × 係数数) に制限する。二項変換が
        // 使えるときは、総次数の二乗に比例する計算量とも比較する。
        if (plan.cost <= 96 * std::bit_ceil(2 * n - 1) * axes && (!rank || 4 * plan.cost <= 5 * n * total * total))
        {
            return Split(dims, plan, a, b);
        }
        if (rank)
        {
            return Ranked(dims, a, b, total);
        }
        return Colored(dims, a, b);
    }
};
} // namespace detail

inline std::vector<std::uint32_t> multivariate_convolution(std::span<const std::size_t> dimensions,
                                                           std::span<const std::uint32_t> a,
                                                           std::span<const std::uint32_t> b)
{
    return detail::MultivariateProduct::Compute(dimensions, a, b);
}
#endif
