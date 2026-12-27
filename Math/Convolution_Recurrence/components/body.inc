#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_CONVOLUTION_RECURRENCE_DEFINED
#define SIRKIT_CONVOLUTION_RECURRENCE_DEFINED

struct ConvolutionTransition
{
    std::size_t from, to, kernel;
};

namespace detail
{
struct ConvolutionRecurrence
{
    using Word = std::uint32_t;
    using Row = std::vector<Word>;
    using Matrix = std::vector<Row>;
    static constexpr Word mod = NTT<>::modulus();

    static constexpr std::size_t direct_limit = 256;
    Matrix &x;
    const std::vector<ConvolutionTransition> &edges;
    const Matrix &kernels;
    std::vector<std::size_t> lengths;
    Matrix weights;
    NTT<> transform;

    static Word add(Word a, Word b)
    {
        return a + b >= mod ? a + b - mod : a + b;
    }

    // この区間より前の時刻からの寄与は、呼び出し時点で反映済み。
    template <bool small = false>
    void direct(std::size_t left, std::size_t n)
    {
        for (std::size_t t = left + 1; t < left + n; ++t)
        {
            for (const auto e : edges)
            {
                const auto &a = x[e.from], &w = weights[e.kernel];
                const auto len = std::min(t - left, w.size());
                std::uint64_t total = x[e.to][t];
                std::size_t i = 0;
                // 正規化済みの積 16 個と剰余 1 個の合計は 64 ビットに収まる。
                if (!small)
                {
                    for (; i + 16 <= len; i += 16)
                    {
                        for (std::size_t j = 0; j < 16; ++j)
                        {
                            total += std::uint64_t(a[t - i - j - 1]) * w[i + j];
                        }
                        total %= mod;
                    }
                }
                for (; i < len; ++i)
                {
                    total += std::uint64_t(a[t - i - 1]) * w[i];
                }
                x[e.to][t] = static_cast<Word>(total % mod);
            }
        }
    }

    // 同じ幅、同じブロック間隔の係数列はすべての区間と遷移で共有する。
    std::vector<std::vector<Matrix>> spectra;

    const Row &spectrum(std::size_t step, std::size_t gap, std::size_t k)
    {
        auto &level = spectra[std::countr_zero(step)];
        if (level.size() < gap)
        {
            level.resize(gap);
        }
        auto &table = level[gap - 1];
        if (table.empty())
        {
            table.resize(weights.size());
        }
        auto &row = table[k];
        if (row.empty())
        {
            const auto offset = (gap - 1) * step;
            const auto &w = kernels[k];
            row.resize(2 * step);
            const auto used = std::min(2 * step - 1, lengths[k] - offset);
            for (std::size_t i = 0; i < used; ++i)
            {
                row[i] = w[offset + i] % mod;
            }
            transform.transform(row);
        }
        return row;
    }

    void solve(std::size_t left, std::size_t n)
    {
        if (n <= direct_limit)
        {
            direct(left, n);
            return;
        }
        if (spectra.empty())
        {
            spectra.resize(std::bit_width(n));
        }
        // 最大 6 分割。最後のブロックだけ幅が短くてもよい。
        const auto step = std::bit_ceil((n + 5) / 6);
        const auto blocks = (n + step - 1) / step;
        // 既に解いた各ブロックの順変換を必要な始点について一度だけ求める。
        std::vector<Matrix> known(blocks - 1, Matrix(x.size()));
        Matrix sum(x.size());
        for (std::size_t i = 0; i < blocks; ++i)
        {
            const auto start = left + i * step;
            const auto length = std::min(step, n - i * step);
            for (std::size_t gap = 1; gap <= i; ++gap)
            {
                for (auto e : edges)
                {
                    if (lengths[e.kernel] <= (gap - 1) * step)
                    {
                        continue;
                    }
                    auto &src = known[i - gap][e.from];
                    if (src.empty())
                    {
                        src.resize(2 * step);
                        std::copy_n(x[e.from].data() + start - gap * step, step, src.data());
                        transform.transform(src);
                    }
                    auto &dst = sum[e.to];
                    if (dst.empty())
                    {
                        dst.resize(2 * step);
                    }
                    const auto &factor = spectrum(step, gap, e.kernel);
                    for (std::size_t j = 0; j < 2 * step; ++j)
                    {
                        dst[j] = add(dst[j], static_cast<Word>(std::uint64_t(src[j]) * factor[j] % mod));
                    }
                }
            }
            // 係数列の先頭が遅延 1 に対応するため、読む範囲は step-1 から。
            // 巡回畳み込みの折り返しが及ぶのは step-3 以下に限られる。
            for (std::size_t v = 0; v < x.size(); ++v)
            {
                auto &row = sum[v];
                if (row.empty())
                {
                    continue;
                }
                transform.transform(row, true);
                for (std::size_t j = 0; j < length; ++j)
                {
                    x[v][start + j] = add(x[v][start + j], row[step - 1 + j]);
                }
                row.clear();
            }
            solve(start, length);
        }
    }
    ConvolutionRecurrence(Matrix &base, const Matrix &input, const std::vector<ConvolutionTransition> &transitions)
        : x(base), edges(transitions), kernels(input)
    {
        const std::size_t t = base.empty() ? 0 : base[0].size();
        if (t > NTT<>::max_length())
        {
            throw std::length_error("convolution_recurrence: too many columns");
        }
        for (auto &row : x)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (row.size() != t)
            {
                throw std::invalid_argument("convolution_recurrence: inconsistent lengths");
            }
#endif
            for (auto &v : row)
            {
                v %= mod;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        for (auto e : edges)
        {
            if (e.from >= x.size() || e.to >= x.size() || e.kernel >= kernels.size())
            {
                throw std::out_of_range("convolution_recurrence: transition");
            }
        }
#endif
        if (t < 2 || edges.empty())
        {
            return;
        }
        // 長さは最大 t-1。未処理を t で表し、参照する列だけを一度ずつ調べる。
        lengths.assign(kernels.size(), t);
        weights.resize(kernels.size());
        std::size_t longest = 0;
        for (const auto e : edges)
        {
            const auto k = e.kernel;
            auto &len = lengths[k];
            if (len != t)
            {
                continue;
            }
            const auto &w = kernels[k];
            auto &a = weights[k];
            len = std::min(t - 1, w.size());
            while (len && w[len - 1] % mod == 0)
            {
                --len;
            }
            // ブロックの内側で直接掛ける分だけを保存する。
            a.resize(std::min(direct_limit, len));
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                a[i] = w[i] % mod;
            }

            longest = std::max(longest, len);
        }
        if (longest == 0)
        {
            return;
        }
        if (longest <= 16)
        {
            direct<true>(0, t);
        }
        else if (longest <= direct_limit)
        {
            direct(0, t);
        }
        else
        {
            solve(0, t);
        }
    }
};
} // namespace detail

[[nodiscard]] inline std::vector<std::vector<std::uint32_t>> convolution_recurrence(
    std::vector<std::vector<std::uint32_t>> base,
    const std::vector<std::vector<std::uint32_t>> &kernels,
    const std::vector<ConvolutionTransition> &transitions)
{
    detail::ConvolutionRecurrence solver(base, kernels, transitions);
    return base;
}

#endif
