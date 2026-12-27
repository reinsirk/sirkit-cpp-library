// SPDX-License-Identifier: CC0-1.0
#ifndef HEADER
#define HEADER "../../../DataStructure/implicit_treap.cpp"
#endif
#include HEADER

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <type_traits>

namespace
{
struct Value
{
    std::int64_t sum, count;
    static inline std::int64_t fail_count = -1;
    Value(std::int64_t x, std::int64_t n) : sum(x), count(n) {}
    Value(const Value&) noexcept = default;
    Value& operator=(const Value&) noexcept = default;
    Value(Value&& x) : sum(x.sum), count(x.count)
    {
        if (count == fail_count) throw std::runtime_error("move injected");
    }
    Value& operator=(Value&&) noexcept = default;
};

Value add(Value a, Value b)
{
    return {a.sum + b.sum, a.count + b.count};
}

Value empty_value() { return {0, 0}; }
Value mapping_value(int f, Value x) { return {x.sum + f * x.count, x.count}; }
int compose_value(int a, int b) { return a + b; }
int identity_value() { return 0; }

using Tree = sirkit::indexed_implicit_treap<Value, add, empty_value, int,
                                             mapping_value, compose_value, identity_value, true>;

void check(bool ok)
{
    if (!ok) throw std::runtime_error("implicit treap: erase_prod move failure");
}

void middle_interval()
{
    Tree t;
    for (int i = 0; i < 9; ++i) t.insert_at_with_id(i, i, {i + 1, 1});
    t.apply(0, 9, 10);
    t.reverse(0, 9);
    t.apply(0, 9, 1);

    // 集約と写像は値を直接構築する。7 要素の集約を移動するときだけ失敗させる。
    Value::fail_count = 7;
    bool failed = false;
    try
    {
        (void)t.erase_prod(1, 8);
    }
    catch (const std::runtime_error&)
    {
        failed = true;
    }
    Value::fail_count = -1;
    check(failed && t.size() == 9);
    check(t.all_prod().sum == 144 && t.all_prod().count == 9);
    for (int i = 0; i < 9; ++i) check(t.position_of(8 - i) == i);
    for (int i = 0; i < 9; ++i)
    {
        check(t.get_id(i) == 8 - i);
        check(t.get_by_id(8 - i).sum == 20 - i);
    }
    const auto removed = t.erase_prod(1, 8);
    check(removed.sum == 112 && removed.count == 7);
    check(t.size() == 2 && t.all_prod().sum == 32);
    check(t.position_of(8) == 0 && t.position_of(0) == 1);
    for (int i = 1; i <= 7; ++i) check(!t.contains_id(i));
}

// 別の例外が伝播中でも、戻り値の構築に成功した削除は実行する。
struct EraseOnUnwind
{
    Tree& tree;
    std::int64_t& result;
    ~EraseOnUnwind() { result = tree.erase_prod(0, 1).sum; }
};
} // namespace

int main()
{
    static_assert(std::is_nothrow_copy_constructible_v<Value>);
    static_assert(!std::is_nothrow_move_constructible_v<Value>);
    Tree t;
    t.insert_at_with_id(0, 3, {42, 1});
    Value::fail_count = 1;
    bool failed = false;
    try
    {
        (void)t.erase_prod(0, 1);
    }
    catch (const std::runtime_error&)
    {
        failed = true;
    }
    Value::fail_count = -1;
    check(failed && t.size() == 1 && t.position_of(3) == 0);
    check(t.get_by_id(3).sum == 42);

    std::int64_t result = 0;
    try
    {
        EraseOnUnwind guard{t, result};
        throw 1;
    }
    catch (int)
    {
        check(result == 42 && t.empty() && !t.contains_id(3));
    }
    middle_interval();
    std::cout << "throwing move preserved sequence and ID\n";
}
