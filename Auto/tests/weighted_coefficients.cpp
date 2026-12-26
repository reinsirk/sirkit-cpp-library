// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/weighted_automaton.hpp>
#include <atcoder/modint.hpp>
#include <cassert>
#include <iostream>
#include <limits>

using namespace sirkit::synthesis;
using I = std::int64_t;
using Q = sirkit::Fraction;
using Mint = atcoder::modint998244353;

template<class Exception, class F>
void expect(F f)
{
    try { f(); }
    catch (const Exception &) { return; }
    assert(false);
}

template<class T>
auto roundtrip(const WeightedAutomaton<T> &model)
{
    auto text = serialize_weighted_automaton(model);
    auto copy = deserialize_weighted_automaton<T>(text);
    assert(serialize_weighted_automaton(copy) == text);
    return copy;
}

int main(int argc, char **argv)
{
    // The first two prefix rows differ by 2. Reading b shifts by -3,
    // so the initial rational transition uses halves.
    const auto oracle = [](std::string_view word) {
        I x = 2;
        for (char c : word) x += c == 'a' ? 2 : -3;
        return x;
    };
    const auto result = recover_weighted_automaton<I>("ab", 2, oracle, {.assume_state_bound = true});
    const auto model = roundtrip(result.automaton);
    assert(result.assurance == Assurance::proven && model.state_count() == 2);
    for (int mask = 1; mask < 512; ++mask)
    {
        std::string word;
        for (int x = mask; x > 1; x >>= 1) word += "ab"[x % 2];
        assert(model.evaluate(word) == oracle(word));
    }
    // Two unequal fractional coordinates require a Euclidean pivot change.
    const auto affine = [](std::string_view word) {
        I value = 3;
        for (char c : word) value += c == 'a' ? 7 : -2;
        return value;
    };
    auto changed = roundtrip(recover_weighted_automaton<I>("ab", 2, affine).automaton);
    for (const auto word : {"", "a", "b", "abbb", "aaababbbba"})
        assert(changed.evaluate(word) == affine(word));

    static_assert(std::same_as<PrimeField<998244353>, sirkit::ModInt998244353>);
    const auto local = roundtrip(recover_weighted_automaton<sirkit::ModInt998244353>("ab", 2, oracle).automaton);
    using Dynamic = sirkit::DynamicModInt<17>;
    Dynamic::set_mod(998244353);
    const auto dynamic = roundtrip(recover_weighted_automaton<Dynamic>("ab", 2, oracle).automaton);
    const auto acl = roundtrip(recover_weighted_automaton<Mint>("ab", 2, oracle).automaton);
    assert(serialize_weighted_automaton(local) == serialize_weighted_automaton(acl));
    assert(serialize_weighted_automaton(dynamic) == serialize_weighted_automaton(acl));
    assert(emit_weighted_automaton_cpp(local) == emit_weighted_automaton_cpp(acl));
    const auto inferred = recover_weighted_automaton<Mint>("ab", oracle);
    assert(serialize_weighted_automaton(inferred.automaton) == serialize_weighted_automaton(acl));
    const auto prime = deserialize_weighted_automaton<998244353>(serialize_weighted_automaton(acl));
    assert(serialize_weighted_automaton<998244353>(prime) == serialize_weighted_automaton(acl));
    assert(emit_weighted_automaton_cpp<998244353>(prime) == emit_weighted_automaton_cpp(acl));
    assert(acl.evaluate("bbb").val() == 998244346);
    assert(prime.evaluate("bbb").value() == 998244346);
    assert(deserialize_weighted_automaton<Mint>(serialize_weighted_automaton(prime)).evaluate("b") == -1);
    const auto rational = roundtrip(recover_weighted_automaton<Q>("a", 1, [](std::string_view s) {
        Q x(-1, 3);
        for ([[maybe_unused]] char c : s) x /= 2;
        return x;
    }).automaton);
    assert(rational.evaluate("aa") == Q(-1, 12));
    const auto zero = roundtrip(recover_weighted_automaton<int>("", 0, [](auto) { return 0; }).automaton);
    assert(zero.evaluate("") == 0);
    constexpr auto lo = std::numeric_limits<I>::min(), hi = std::numeric_limits<I>::max();
    const auto limit = roundtrip(WeightedAutomaton<I>("a", {lo}, {sirkit::Matrix<I>(1, 1, -1)}, {1}));
    assert(limit.evaluate("") == lo);
    expect<std::overflow_error>([&] { (void)limit.evaluate("a"); });
    expect<std::overflow_error>([&] { (void)WeightedAutomaton<I>("", {hi, 1}, {}, {1, 1}).evaluate(""); });
    expect<std::overflow_error>([&] { (void)WeightedAutomaton<I>("", {lo, 1}, {}, {1, -1}).evaluate(""); });
    expect<std::overflow_error>([&] { (void)recover_weighted_automaton<int>("", 1, [](auto) { return std::numeric_limits<I>::max(); }); });
    expect<std::domain_error>([] {
        (void)recover_weighted_automaton<I>("a", 1, [](auto s) { return s.empty() ? 2 : 1; });
    });
    expect<std::invalid_argument>([&] { (void)deserialize_weighted_automaton<I>(serialize_weighted_automaton(acl)); });
    expect<std::invalid_argument>([] {
        (void)deserialize_weighted_automaton<I>("SIRKIT_WEIGHTED_AUTOMATON_V1 i64 0 1 9223372036854775808 1");
    });
    expect<std::invalid_argument>([] {
        (void)deserialize_weighted_automaton<Q>("SIRKIT_WEIGHTED_AUTOMATON_V1 fraction64 0 1 1 0 1 1");
    });
    if (argc == 2)
    {
        const std::string_view kind(argv[1]);
        if (kind == "integer") std::cout << emit_weighted_automaton_cpp(model);
        else if (kind == "limit") std::cout << emit_weighted_automaton_cpp(limit);
        else if (kind == "acl") std::cout << emit_weighted_automaton_cpp(acl);
        else if (kind == "fraction") std::cout << emit_weighted_automaton_cpp(rational);
        else return 1;
    }
}
