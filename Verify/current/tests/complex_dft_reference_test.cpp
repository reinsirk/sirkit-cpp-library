// SPDX-License-Identifier: CC0-1.0
#ifndef COMPLEX_DFT_HEADER
#define COMPLEX_DFT_HEADER "../../../Math/Complex_DFT.cpp"
#endif
#include COMPLEX_DFT_HEADER
#include COMPLEX_DFT_HEADER

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <random>
#include <source_location>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Value = std::complex<double>;
using Wide = std::complex<long double>;

void require(bool condition, std::source_location where = std::source_location::current())
{
    if (!condition)
    {
        std::fprintf(stderr, "ComplexDFT check failed at line %u\n", static_cast<unsigned>(where.line()));
        std::abort();
    }
}

template <class Exception, class Operation>
void rejects(Operation operation)
{
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        return;
    }
    require(false);
}

// The direct definition uses long double and only phases in [0, 2pi).
Wide reference(const std::vector<Value> &input, std::size_t k, bool inverse)
{
    const auto n = input.size();
    Wide sum{};
    const auto unit = (inverse ? 2 : -2) * std::numbers::pi_v<long double> / n;
    for (std::size_t j = 0; j < n; ++j)
    {
        const auto phase = (static_cast<std::uint64_t>(k) * j) % n;
        sum += static_cast<Wide>(input[j]) * std::polar(1.0L, unit * phase);
    }
    return inverse ? sum / static_cast<long double>(n) : sum;
}

void check_transform(sirkit::ComplexDFT &plan, const std::vector<Value> &input, bool inverse)
{
    const auto n = input.size();
    require(n == plan.size() && plan.empty() == input.empty());
    auto data = input;
    if (inverse)
    {
        plan.inverse(data);
    }
    else
    {
        plan.forward(data);
    }
    if (n == 0)
    {
        return;
    }

    long double norm = 0, maximum = 0, energy = 0, transformed_energy = 0;
    for (std::size_t j = 0; j < n; ++j)
    {
        const auto a = static_cast<Wide>(input[j]);
        norm += std::abs(a);
        maximum = std::max(maximum, std::abs(a));
        energy += std::norm(a);
        transformed_energy += std::norm(static_cast<Wide>(data[j]));
    }
    const auto tolerance = 32 * std::numeric_limits<double>::epsilon() * static_cast<double>(std::bit_width(n));
    const long double factor = inverse ? 1.0L / n : static_cast<long double>(n);
    require(std::abs(transformed_energy - factor * energy) <= tolerance * factor * energy);
    const auto check_bin = [&](std::size_t k)
    {
        const auto expected = reference(input, k, inverse);
        const auto error = std::abs(expected - static_cast<Wide>(data[k]));
        require(error <= tolerance * norm / (inverse ? n : 1));
    };
    if (n <= 256)
    {
        for (std::size_t k = 0; k < n; ++k)
        {
            check_bin(k);
        }
    }
    else
    {
        for (const auto k : {std::size_t{0}, std::size_t{1}, n / 3, n / 2, n - 1})
        {
            check_bin(k);
        }
    }

    if (inverse)
    {
        plan.forward(data);
    }
    else
    {
        plan.inverse(data);
    }
    for (std::size_t j = 0; j < n; ++j)
    {
        require(std::abs(data[j] - input[j]) <= tolerance * maximum);
    }
}

void exhaustive()
{
    constexpr std::array<Value, 3> alphabet{{{0, 0}, {-1, 2}, {3, -1}}};
    std::size_t count = 1;
    for (std::size_t n = 0; n <= 7; ++n, count *= alphabet.size())
    {
        sirkit::ComplexDFT plan(n);
        std::vector<Value> input(n);
        for (std::size_t rank = 0; rank < count; ++rank)
        {
            auto x = rank;
            for (auto &v : input)
            {
                v = alphabet[x % alphabet.size()];
                x /= alphabet.size();
            }
            check_transform(plan, input, false);
            check_transform(plan, input, true);
        }
    }
}

void cases(std::size_t n, std::mt19937 &rng)
{
    sirkit::ComplexDFT plan(n);
    std::vector<Value> input(n);
    for (auto &value : input)
    {
        value = {static_cast<double>(rng() % 2001) - 1000, static_cast<double>(rng() % 2001) - 1000};
    }
    check_transform(plan, input, false);
    check_transform(plan, input, true);

    // A shifted complex impulse exposes the sign and ordering of the bins.
    std::fill(input.begin(), input.end(), Value{});
    input.back() = {-0.125, 0.75};
    check_transform(plan, input, false);
    for (std::size_t j = 0; j < n; ++j)
    {
        input[j] = (j & 1) ? Value(1e-50, -1e-50) : Value(1e50, -1e50);
    }
    check_transform(plan, input, true);
}

void copy_between_lengths()
{
    // Reuse the same object across all three paths, after writing its scratch buffers.
    sirkit::ComplexDFT plan(64);
    for (std::size_t n : {60, 61, 64, 125, 135})
    {
        sirkit::ComplexDFT source(n);
        std::vector<Value> input(n);
        input[1] = {2, 5};
        input.back() = {3, -7};
        check_transform(source, input, false);
        plan = source;
        auto moved = std::move(source);
        check_transform(source, {}, false);
        check_transform(plan, input, true);
        plan = std::move(moved);
        check_transform(moved, {}, true);
        check_transform(plan, input, false);
    }
}

void ownership()
{
    sirkit::ComplexDFT empty;
    require(empty.empty());
    sirkit::ComplexDFT original(5);
    const std::vector<Value> input{{12, 5}, {3, 7}, {-6, 8}, {2, 0}, {-1, -3}};
    check_transform(original, input, true);
    auto copy = original;
    auto moved = std::move(original);
    check_transform(original, {}, true);
    check_transform(moved, input, true);
    original = copy;
    copy = sirkit::ComplexDFT(3);
    check_transform(copy, {{1, -2}, {3, 2}, {8, 7}}, false);
    check_transform(original, input, false);
    copy = std::move(moved);
    check_transform(moved, {}, false);
    check_transform(copy, input, false);
    auto &alias = original;
    original = alias;
    original = std::move(alias);
    check_transform(original, input, false);
    rejects<std::length_error>([] { sirkit::ComplexDFT too_large(std::numeric_limits<std::size_t>::max()); });
    const auto limit = std::vector<Value>().max_size();
    rejects<std::length_error>([&] { sirkit::ComplexDFT too_large(std::has_single_bit(limit) ? limit - 1 : limit); });
#ifndef SKIP_RUNTIME_CHECKS
    std::vector<Value> wrong(4, {3, 5});
    const auto saved = wrong;
    rejects<std::invalid_argument>([&] { original.forward(wrong); });
    rejects<std::invalid_argument>([&] { empty.inverse(wrong); });
    require(wrong == saved);
    check_transform(original, input, true);
#endif
}
} // namespace

int main()
{
    ownership();
    copy_between_lengths();
    exhaustive();
    std::mt19937 rng(913238907);
    for (std::size_t n = 1; n <= 65; ++n)
    {
        cases(n, rng);
    }
    // Radix changes, repeated 3 and 5, and the jump in Bluestein padding past 2^k+1.
    for (const auto n : {75, 100, 125, 127, 128, 129, 130, 192, 243, 255, 256, 257, 258, 320, 375, 729,
                         1023, 1024, 1025, 3125, 4093, 65536, 65537, 65538, 196608, 200000, 200003, 327680, 500000})
    {
        cases(static_cast<std::size_t>(n), rng);
    }
}
