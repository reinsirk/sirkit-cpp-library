#include <optional>
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
#include <immintrin.h>
#endif
#ifndef SIRKIT_MATRIX_POWER_MOD_DEFINED
#define SIRKIT_MATRIX_POWER_MOD_DEFINED

namespace detail
{
#if defined(__GNUC__) && !defined(__clang__) && defined(__OPTIMIZE__) && !defined(__OPTIMIZE_SIZE__)
// 固定長の内積ループの展開は、この分解に限定する。
#pragma GCC push_options
#pragma GCC optimize("O3")
#endif
template <std::uint32_t Mod>
class ModularKrylovBasis
{
    using Value = std::uint32_t;
    using Wide = std::uint64_t;
    using Index = std::size_t;
    using Mat = Matrix<Value>;
    using Row = std::vector<Value>;
    static_assert(Mod >= 2 && Mod <= (1U << 30));
    const Mat &matrix_;
    const Index size_;
    // ベクトルに作用させるとき、一次従属となるまでに現れた行だけを初期化する。
    struct Workspace
    {
        Index width;
        Row values;
        explicit Workspace(Index n) : width(n)
        {
            // n × n の入力行列が存在するので、要素数は Row の最大長以内。
            values.reserve(n * n);
        }
        std::span<Value> row(Index i)
        {
            return {values.data() + i * width, width};
        }
        Value operator()(Index i, Index j) const
        {
            return values[i * width + j];
        }
        std::span<Value> Append()
        {
            const auto start = values.size();
            values.resize(start + width);
            return {values.data() + start, width};
        }
    };
    Workspace basis_, lower_, echelon_;
    Row inverse_;
    std::vector<Index> pivots_;
    struct Block
    {
        Index offset = 0;
        Row relation;
    };
    std::vector<Block> blocks_;
    Wide seed_;
    static Value Multiply(Value x, Value y)
    {
        return static_cast<Value>(static_cast<Wide>(x) * y % Mod);
    }
    static Value ScalarPower(Value x, Wide k)
    {
        Value y = 1;
        for (; k; k >>= 1, x = Multiply(x, x))
        {
            if (k & 1)
            {
                y = Multiply(x, y);
            }
        }
        return y;
    }
    // 16 回の加算ごとに各成分の上位 32 ビットを畳む。
    struct Accumulator
    {
        static constexpr Wide kRadix = (Wide{1} << 32) % Mod;
        static constexpr Wide kBound = std::numeric_limits<Value>::max() * (kRadix + 1);
        static constexpr Wide kProduct = Wide{Mod - 1} * (Mod - 1);
        static constexpr int kBatch = 16;
        static_assert(kProduct <= (std::numeric_limits<Wide>::max() - kBound) / kBatch);

        std::vector<Wide> d;
        int count = 0;
        explicit Accumulator(Index n) : d(n)
        {
        }
        void Clear()
        {
            std::fill(d.begin(), d.end(), 0);
            count = 0;
        }
        void Fold()
        {
            if (++count == kBatch)
            {
                Index j = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
                const auto low = _mm256_set1_epi64x(0xffffffff);
                const auto scale = _mm256_set1_epi32(static_cast<int>(kRadix));
                for (; j + 4 <= d.size(); j += 4)
                {
                    auto *ptr = reinterpret_cast<__m256i *>(d.data() + j);
                    const auto x = _mm256_loadu_si256(ptr);
                    const auto high = _mm256_mul_epu32(_mm256_srli_epi64(x, 32), scale);
                    _mm256_storeu_si256(ptr, _mm256_add_epi64(_mm256_and_si256(x, low), high));
                }
#else
                for (; j + 8 <= d.size(); j += 8)
                {
                    for (Index k = 0; k < 8; ++k)
                    {
                        auto &x = d[j + k];
                        x = (x >> 32) * kRadix + static_cast<Value>(x);
                    }
                }
#endif
                for (; j < d.size(); ++j)
                {
                    auto &x = d[j];
                    x = (x >> 32) * kRadix + static_cast<Value>(x);
                }
                count = 0;
            }
        }
        void Add(Value t, const Value *data, Index l, Index r)
        {
            AddAt(l, t, data + l, r - l);
        }
        void Add(Value t, const Value *data)
        {
            if (t)
            {
                AddAt(0, t, data, d.size());
            }
        }
        void AddAt(Index pos, Value t, const Value *a, Index n)
        {
            auto *dst = d.data() + pos;
            Index j = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            const auto factor = _mm256_set1_epi32(static_cast<int>(t));
            for (; j + 4 <= n; j += 4)
            {
                const auto part = _mm_loadu_si128(reinterpret_cast<const __m128i *>(a + j));
                const auto product = _mm256_mul_epu32(_mm256_cvtepu32_epi64(part), factor);
                auto *ptr = reinterpret_cast<__m256i *>(dst + j);
                _mm256_storeu_si256(ptr, _mm256_add_epi64(_mm256_loadu_si256(ptr), product));
            }
#else
            for (; j + 8 <= n; j += 8)
            {
                for (Index k = 0; k < 8; ++k)
                {
                    dst[j + k] += static_cast<Wide>(t) * a[j + k];
                }
            }
#endif
            for (; j < n; ++j)
            {
                dst[j] += static_cast<Wide>(t) * a[j];
            }
            Fold();
        }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
        // 行全体を足すときだけ、8 列ずつ偶数列と奇数列に分ける。
        // 端数は元の並びのまま扱い、最後に Unpack で元に戻す。
        template <Index Terms>
        void AddRows(const Value *terms, const Value *const *rows)
        {
            __m256i scales[Terms];
            for (Index k = 0; k < Terms; ++k)
            {
                scales[k] = _mm256_set1_epi32(static_cast<int>(terms[k]));
            }
            Index j = 0;
            for (; j + 8 <= d.size(); j += 8)
            {
                auto *ptr = reinterpret_cast<__m256i *>(d.data() + j);
                auto left = _mm256_loadu_si256(ptr);
                auto right = _mm256_loadu_si256(ptr + 1);
                for (Index k = 0; k < Terms; ++k)
                {
                    const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(rows[k] + j));
                    left = _mm256_add_epi64(left, _mm256_mul_epu32(x, scales[k]));
                    right = _mm256_add_epi64(right, _mm256_mul_epu32(_mm256_srli_epi64(x, 32), scales[k]));
                }
                _mm256_storeu_si256(ptr, left);
                _mm256_storeu_si256(ptr + 1, right);
            }
            for (; j < d.size(); ++j)
            {
                for (Index k = 0; k < Terms; ++k)
                {
                    d[j] += Wide{terms[k]} * rows[k][j];
                }
            }
            count += static_cast<int>(Terms) - 1;
            Fold();
        }

        template <class Weight, class Fetch>
        void Linear(Index start, Index end, Weight scale, Fetch fetch)
        {
            // 前の呼び出しで端数が残っていれば、先に 4 項の境界まで進める。
            constexpr Index width = 4;
            static_assert(kBatch % width == 0);
            const auto one = [&](Index i)
            {
                if (const auto t = scale(i))
                {
                    const auto *row = fetch(i);
                    AddRows<1>(&t, &row);
                }
            };
            auto i = start;
            for (; i < end && count % width; ++i)
            {
                one(i);
            }
            for (; i + width <= end; i += width)
            {
                Value terms[width];
                Value present = 0;
                for (Index k = 0; k < width; ++k)
                {
                    terms[k] = scale(i + k);
                    present |= terms[k];
                }
                if (present)
                {
                    const Value *rows[width];
                    for (Index k = 0; k < width; ++k)
                    {
                        rows[k] = fetch(i + k);
                    }
                    AddRows<width>(terms, rows);
                }
            }
            for (; i < end; ++i)
            {
                one(i);
            }
        }
#endif
        void Unpack()
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            for (Index i = 0; i + 8 <= d.size(); i += 8)
            {
                auto *ptr = reinterpret_cast<__m256i *>(d.data() + i);
                const auto x = _mm256_loadu_si256(ptr);
                const auto y = _mm256_loadu_si256(ptr + 1);
                const auto first = _mm256_unpacklo_epi64(x, y);
                const auto last = _mm256_unpackhi_epi64(x, y);
                _mm256_storeu_si256(ptr, _mm256_permute2x128_si256(first, last, 0x20));
                _mm256_storeu_si256(ptr + 1, _mm256_permute2x128_si256(first, last, 0x31));
            }
#endif
        }

        // Clear 直後に使う。通常版は 2 行ずつ足し、最後に端数を足す。
        void Combine(const Value *v, const Value *a, Index len)
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            Linear(0, len, [&](Index i) { return v[i]; }, [&](Index i) { return a + i * d.size(); });
#else
            const auto n = d.size();
            Index i = 0;
            for (; i + 2 <= len; i += 2)
            {
                if ((v[i] | v[i + 1]) == 0)
                {
                    continue;
                }
                const auto *b = a + n * i;
                const Wide x = v[i], y = v[i + 1];
                Index j = 0;
                for (; j + 8 <= n; j += 8)
                {
                    for (Index k = 0; k < 8; ++k)
                    {
                        d[j + k] += x * b[j + k];
                    }
                    for (Index k = 0; k < 8; ++k)
                    {
                        d[j + k] += y * b[n + j + k];
                    }
                }
                for (; j < n; ++j)
                {
                    d[j] += x * b[j] + y * b[n + j];
                }
                count += 1;
                Fold();
            }
            for (; i < len; ++i)
            {
                Add(v[i], a + n * i);
            }
#endif
        }

        template <class Weight, class Fetch>
        void Subtract(Index start, Index end, Weight scale, Fetch fetch)
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            Linear(start, end, [&](Index i)
                   {
                       const auto t = scale(i);
                       return t ? Mod - t : 0;
                   }, fetch);
#else
            for (auto i = start; i < end; ++i)
            {
                if (const auto t = scale(i))
                {
                    Add(Mod - t, fetch(i));
                }
            }
#endif
        }
        void Store(Value *dst, Value t = 1) const
        {
            for (Index i = 0; i < d.size(); ++i)
            {
                dst[i] = (d[i] % Mod) * t % Mod;
            }
        }
    };
    void Advance(Value *v, Accumulator &tmp) const
    {
        tmp.Clear();
        tmp.Combine(v, matrix_.values().data(), size_);
        tmp.Unpack();
        tmp.Store(v);
    }
    // すでに選んだピボット列を 0 にする。残りに非零成分があれば既存の行から独立。
    void Start(Value *v)
    {
        for (Index j = 0; j < size_; ++j)
        {
            seed_ ^= seed_ << 13;
            seed_ ^= seed_ >> 7;
            seed_ ^= seed_ << 17;
            v[j] = static_cast<Value>(seed_ % Mod);
        }
        for (auto i : pivots_)
        {
            v[i] = 0;
        }
        for (Index j = 0; j < size_; ++j)
        {
            if (v[j])
            {
                return;
            }
        }
        std::fill_n(v, size_, 1);
        for (auto i : pivots_)
        {
            v[i] = 0;
        }
    }
    // 基底 K を下三角行列 L と階段行列 E の積で持つ。従属なら v = coords E として返す。
    bool Append(Index size, const Value *v, Value *coords, Accumulator &tmp)
    {
        tmp.Clear();
        for (Index j = 0; j < size_; ++j)
        {
            tmp.d[j] = v[j];
        }
        for (Index i = 0; i < size; ++i)
        {
            auto pivot = pivots_[i];
            Value x = tmp.d[pivot] % Mod;
            coords[i] = x;
            if (x)
            {
                tmp.Add(Mod - x, echelon_.row(i).data(), pivot + 1, size_);
            }
            tmp.d[pivot] = 0;
        }
        if (size == size_)
        {
            return false;
        }
        for (Index j = 0; j < size_; ++j)
        {
            Value c = tmp.d[j] % Mod;
            if (!c)
            {
                continue;
            }
            auto row = echelon_.Append();
            coords[size] = c;
            inverse_[size] = ScalarPower(c, Mod - 2);
            pivots_.push_back(j);
            for (; j < size_; ++j)
            {
                row[j] = (tmp.d[j] % Mod) * inverse_[size] % Mod;
            }
            std::copy_n(coords, size + 1, lower_.Append().begin());
            basis_.values.insert(basis_.values.end(), v, v + size_);
            return true;
        }
        return false;
    }
    // coords E を coeff K に変換し、今回の系列だけで閉じるように最初の行を補正する。
    bool Split(Index start, Index end, Row &coeff)
    {
        Accumulator tmp(size_);
        for (Index i = 0; i < end; ++i)
        {
            tmp.d[i] = coeff[i];
        }
        for (Index i = end; i-- != 0;)
        {
            Value t = coeff[i] = Multiply(tmp.d[i] % Mod, inverse_[i]);
            if (t)
            {
                tmp.Add(Mod - t, lower_.row(i).data(), 0, i);
            }
        }
        Row c(coeff.begin() + start, coeff.begin() + end);
        Index len = end - start;
        std::vector<std::pair<Index, Value>> offsets;
        // 以前の系列の成分を p(x) = x^len - Σ c[i]x^i で割る。余りがあればこの分解は使わない。
        for (const auto &block : blocks_)
        {
            const auto l = block.offset, r = l + block.relation.size();
            for (Index j = r; j > l + len;)
            {
                --j;
                Value f = coeff[j];
                if (!f)
                {
                    continue;
                }
                for (Index i = 0; i < len; ++i)
                {
                    coeff[j - len + i] = (coeff[j - len + i] + static_cast<Wide>(f) * c[i]) % Mod;
                }
            }
            for (Index j = l; j < std::min(r, l + len); ++j)
            {
                if (coeff[j])
                {
                    return false;
                }
            }
            for (Index j = l + len; j < r; ++j)
            {
                if (coeff[j])
                {
                    offsets.emplace_back(j - len, Mod - coeff[j]);
                }
            }
        }
        // 商の次数は以前の系列の長さから len を引いた数より小さい。基底の範囲を出ずに引ける。
        if (!offsets.empty())
        {
            for (Index i = 0; i < len; ++i)
            {
                for (auto m : {&basis_, &lower_})
                {
                    auto dest = m->row(start + i);
                    tmp.Clear();
                    for (Index j = 0; j < size_; ++j)
                    {
                        tmp.d[j] = dest[j];
                    }
                    for (auto [l, weight] : offsets)
                    {
                        tmp.Add(weight, m->row(l + i).data(), 0, m == &basis_ ? size_ : l + i + 1);
                    }
                    tmp.Store(dest.data());
                }
            }
        }
        blocks_.push_back(Block{start, std::move(c)});
        return true;
    }
    // p で割った余りを保ちながら x を掛ける。
    static void Shift(const Row &c, Row &x)
    {
        Index d = c.size();
        Value last = x[d - 1];
        for (Index i = d - 1; i; --i)
        {
            x[i] = (x[i - 1] + static_cast<Wide>(last) * c[i]) % Mod;
        }
        x[0] = Multiply(c[0], last);
    }
    // 指数の上位から x^k mod p を作る。二乗では対角以外の積をまとめて 2 倍する。
    static Row Power(const Row &c, Wide k)
    {
        Index d = c.size();
        if (d == 1)
        {
            return Row{ScalarPower(c[0], k)};
        }
        Row x(d);
        Index prefix = 0;
        auto i = std::bit_width(k);
        while (i > 0 && 2 * prefix + ((k >> (i - 1)) & 1) < d)
        {
            --i;
            prefix = 2 * prefix + ((k >> i) & 1);
        }
        x[prefix] = 1;
        Accumulator poly(d + d);
        while (i-- > 0)
        {
            poly.Clear();
            for (Index j = 0; j < d; ++j)
            {
                if (!x[j])
                {
                    continue;
                }
                Value f = x[j] + x[j];
                if (f >= Mod)
                {
                    f -= Mod;
                }
                poly.d[2 * j] += static_cast<Wide>(x[j]) * x[j];
                poly.AddAt(j, f, x.data(), j);
            }
            for (Index j = 2 * d - 1; j-- > d;)
            {
                Value f = poly.d[j] % Mod;
                if (!f)
                {
                    continue;
                }
                poly.AddAt(j - d, f, c.data(), d);
            }
            for (Index j = 0; j < d; ++j)
            {
                x[j] = poly.d[j] % Mod;
            }
            if ((k >> i) & 1)
            {
                Shift(c, x);
            }
        }
        return x;
    }
    // K A = C K より L E A^k = C^k K。右辺を 1 行ずつ作り、前進代入と後退代入で解く。
    Mat Solve(Wide k)
    {
        Mat res(size_, size_);
        const auto fetch = [&](Index j) { return res.row(pivots_[j]).data(); };
        Accumulator tmp(size_);
        for (const auto &block : blocks_)
        {
            auto s = block.offset;
            const auto &c = block.relation;
            Row z = Power(c, k);
            for (Index i = s; i < s + c.size(); ++i)
            {
                tmp.Clear();
                tmp.Combine(z.data(), basis_.row(s).data(), c.size());
                tmp.Subtract(0, i, [&](Index j) { return lower_(i, j); }, fetch);
                tmp.Unpack();
                tmp.Store(res.row(pivots_[i]).data(), inverse_[i]);
                if (i + 1 < s + c.size())
                {
                    Shift(c, z);
                }
            }
        }
        for (Index i = size_; i-- > 0;)
        {
            tmp.Clear();
            auto row = res.row(pivots_[i]);
            tmp.Subtract(i + 1, size_, [&](Index j) { return echelon_(i, pivots_[j]); }, fetch);
            tmp.Unpack();
            for (Index j = 0; j < size_; ++j)
            {
                row[j] = static_cast<Value>((tmp.d[j] + row[j]) % Mod);
            }
        }
        return res;
    }

public:
    ModularKrylovBasis(const Mat &m, Wide sd)
        : matrix_(m), size_(m.rows()), basis_(size_), lower_(size_), echelon_(size_),
          inverse_(size_), seed_(sd)
    {
    }
    std::optional<Mat> Decompose(Wide k)
    {
        Row v(size_), coords(size_);
        Accumulator tmp(size_);
        for (Index cur = 0; cur < size_;)
        {
            Index start = cur;
            Start(v.data());
            while (Append(cur, v.data(), coords.data(), tmp))
            {
                ++cur;
                Advance(v.data(), tmp);
            }
            if (!Split(start, cur, coords))
            {
                return std::nullopt;
            }
        }
        return Solve(k);
    }

    // 転置行列で v, v A^T, ... の 1 系列だけを作る。以前の系列がないので分解は必ず成功する。
    Row Apply(Wide k, Row v)
    {
        Accumulator tmp(size_);
        Row coords(size_);
        Index d = 0;
        while (Append(d, v.data(), coords.data(), tmp))
        {
            ++d;
            Advance(v.data(), tmp);
            if (d == k)
            {
                return v;
            }
        }
        if (!d)
        {
            return v;
        }
        Split(0, d, coords);
        const Row z = Power(blocks_.front().relation, k);
        tmp.Clear();
        tmp.Combine(z.data(), basis_.values.data(), d);
        tmp.Unpack();
        tmp.Store(v.data());
        return v;
    }
};
#if defined(__GNUC__) && !defined(__clang__) && defined(__OPTIMIZE__) && !defined(__OPTIMIZE_SIZE__)
#pragma GCC pop_options
#endif
template <std::uint32_t Mod>
struct ModularMatrixPower
{
    using Value = std::uint32_t;
    using Wide = std::uint64_t;
    using Index = std::size_t;
    using Mat = Matrix<Value>;
    using Row = std::vector<Value>;
    static_assert(Mod > 0);
    static consteval bool SmallPrime()
    {
        if (Mod < 2 || Mod > (1U << 30))
        {
            return false;
        }
        if (Mod % 2 == 0)
        {
            return Mod == 2;
        }
        for (Value i = 3; i <= Mod / i; i += 2)
        {
            if (Mod % i == 0)
            {
                return false;
            }
        }
        return true;
    }
    static void Validate([[maybe_unused]] const Mat &a)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (a.cols() != a.rows())
        {
            throw std::invalid_argument("MatrixPowerMod: not square");
        }
        if (std::any_of(a.values().begin(), a.values().end(),
                        [](Value x)
                        {
                            return x >= Mod;
                        }))
        {
            throw std::invalid_argument("MatrixPowerMod: noncanonical coefficient");
        }
#endif
    }
    static Mat Binary(const Mat &a, Wide k)
    {
        auto result = a;
        for (auto i = std::bit_width(k) - 1; i-- > 0;)
        {
            result = MatrixProductMod<Mod>(result, result);
            if ((k >> i) & 1)
            {
                result = MatrixProductMod<Mod>(result, a);
            }
        }
        return result;
    }
    struct Arc
    {
        Index to = 0;
        Value weight = 0;
        void Follow(Arc step)
        {
            to = step.to;
            weight = static_cast<Wide>(weight) * step.weight % Mod;
        }
    };
    // 各行に高々 1 個の非零成分しかない場合、積は行き先の合成と重みの積になる。
    static std::vector<Arc> Paths(const Mat &a, Wide k)
    {
        const auto n = a.rows();
        std::vector<Arc> step(n);
        for (Index i = 0; i < n; ++i)
        {
            auto row = a.row(i);
            for (Index j = 0; j < n; ++j)
            {
                if (!row[j])
                {
                    continue;
                }
                if (step[i].weight)
                {
                    return {};
                }
                step[i] = {j, row[j]};
            }
        }
        auto result = step;
        std::vector<Arc> squared(n);
        for (auto i = std::bit_width(k) - 1; i-- > 0;)
        {
            for (Index j = 0; j < n; ++j)
            {
                auto &edge = squared[j];
                edge = result[j];
                edge.Follow(result[edge.to]);
                if ((k >> i) & 1)
                {
                    edge.Follow(step[edge.to]);
                }
            }
            result.swap(squared);
        }
        return result;
    }
    static Mat Power(const Mat &a, Wide k)
    {
        Validate(a);
        const auto n = a.rows();
        if (k == 1 || !n || Mod == 1)
        {
            return a;
        }
        if (k == 0)
        {
            return MatrixIdentity<Value>(n);
        }
        if (auto moves = Paths(a, k); !moves.empty())
        {
            Mat ans(n, n);
            for (Index i = 0; i < n; ++i)
            {
                ans(i, moves[i].to) = moves[i].weight;
            }
            return ans;
        }
        if constexpr (SmallPrime())
        {
            // 少ない積で済む指数なら二分累乗を使う。分解に失敗した場合も必ず二分累乗に戻れる。
            if (std::bit_width(k) + std::popcount(k) > 7)
            {
                if (auto result = ModularKrylovBasis<Mod>(a, 0xb163d935ecULL).Decompose(k))
                {
                    return std::move(*result);
                }
                const auto transpose = a.transposed();
                if (auto result = ModularKrylovBasis<Mod>(transpose, 0x510e527fade682d1ULL).Decompose(k))
                {
                    return result->transposed();
                }
                // 両方向の出発点が別々の不変部分空間に捕まる場合もある。係数で初期値を変え、最後の一度だけ試す。
                Wide retry = 0xfa196a3c7dULL;
                for (auto x : a.values())
                {
                    retry = std::rotl(retry + x, 17) * 0x9e3779b97f4a7c15ULL;
                }
                if (auto result = ModularKrylovBasis<Mod>(a, retry).Decompose(k))
                {
                    return std::move(*result);
                }
            }
        }
        return Binary(a, k);
    }
    static Row Apply(const Mat &a, Wide k, std::span<const Value> v)
    {
        Validate(a);
        const auto n = a.rows();
#ifndef SKIP_RUNTIME_CHECKS
        if (n != v.size())
        {
            throw std::invalid_argument("MatrixPowerApplyMod: size mismatch");
        }
        if (std::any_of(v.begin(), v.end(),
                        [](Value x)
                        {
                            return x >= Mod;
                        }))
        {
            throw std::invalid_argument("MatrixPowerApplyMod: noncanonical coefficient");
        }
#endif
        Row result(v.begin(), v.end());
        if (k == 0 || !n || Mod == 1)
        {
            return result;
        }
        if (auto moves = Paths(a, k); !moves.empty())
        {
            for (Index i = 0; i < n; ++i)
            {
                result[i] = static_cast<Wide>(v[moves[i].to]) * moves[i].weight % Mod;
            }
            return result;
        }
        if constexpr (SmallPrime())
        {
            const auto transpose = a.transposed();
            return ModularKrylovBasis<Mod>(transpose, 0).Apply(k, std::move(result));
        }
        else
        {
            // A^(2^i) を二乗で更新し、i ビット目が 1 のときだけ列ベクトルに作用させる。
            // 前の剰余と次の terms 項を足しても 64 ビットに収まる。
            constexpr Index terms = Mod <= (1U << 30) ? 16 : Mod <= (1U << 31) ? 4 : 1;
            constexpr Wide bound = Mod - 1;
            static_assert(bound * bound <= (std::numeric_limits<Wide>::max() - bound) / terms);
            Row scratch(n);
            auto square = a;
            while (true)
            {
                if (k & 1)
                {
                    for (Index i = 0; i < n; ++i)
                    {
                        Wide sum = 0;
                        const auto row = square.row(i);
                        Index j = 0;
                        for (; j + terms <= n; j += terms)
                        {
                            for (Index l = 0; l < terms; ++l)
                            {
                                sum += static_cast<Wide>(row[j + l]) * result[j + l];
                            }
                            sum %= Mod;
                        }
                        for (; j < n; ++j)
                        {
                            sum += static_cast<Wide>(row[j]) * result[j];
                        }
                        scratch[i] = static_cast<Value>(sum % Mod);
                    }
                    result.swap(scratch);
                }
                k >>= 1;
                if (!k)
                {
                    return result;
                }
                square = MatrixProductMod<Mod>(square, square);
            }
        }
    }
};
} // namespace detail

template <std::uint32_t Mod = 998244353>
Matrix<std::uint32_t> MatrixPowerMod(const Matrix<std::uint32_t> &a, std::uint64_t k)
{
    return detail::ModularMatrixPower<Mod>::Power(a, k);
}

template <std::uint32_t Mod = 998244353>
std::vector<std::uint32_t> MatrixPowerApplyMod(const Matrix<std::uint32_t> &a, std::uint64_t k,
                                               std::span<const std::uint32_t> v)
{
    return detail::ModularMatrixPower<Mod>::Apply(a, k, v);
}

#endif
