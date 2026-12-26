// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/DABA_Lite.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <type_traits>
#include <utility>

namespace
{
struct Counter
{
    int calls = 0;
    int fail_at = 0;
};

struct Append
{
    Counter *counter;
    std::string operator()(const std::string &a, const std::string &b) const
    {
        if (++counter->calls == counter->fail_at)
        {
            throw std::runtime_error("combine");
        }
        return a + b;
    }
};

using Queue = sirkit::DabaLite<std::string, Append>;

// const からのコピーだけが noexcept である型。キューを移すときは値も演算も
// noexcept の判定と同じオーバーロードを使う必要がある。
struct Add
{
    int value;
    explicit Add(int x = 0) : value(x) {}
    Add(const Add &) noexcept = default;
    Add(Add &) = delete;
    Add(Add &&) noexcept = default;
    Add &operator=(const Add &) = default;
    Add &operator=(Add &&) noexcept = default;
    Add operator()(const Add &a, const Add &b) const { return Add(a.value + b.value); }
};

void CopyAndMove()
{
    using StrictQueue = sirkit::DabaLite<Add, Add>;
    static_assert(std::is_nothrow_move_constructible_v<StrictQueue>);
    StrictQueue q(4, Add{});
    q.push_back(Add(3));
    q.push_back(Add(5));
    q.push_back(Add(7));
    StrictQueue next(std::move(q));
    assert(q.capacity() == 0 && q.empty() && q.all_prod().value == 0);
    assert(next.size() == 3 && next.all_prod().value == 15);
    next.pop_front();
    assert(next.all_prod().value == 12);

    sirkit::DabaLite ring(5, 0, std::plus<int>{});
    for (int i = 0; i < 8; ++i)
    {
        ring.push_back(i);
        if (ring.size() > 4)
        {
            ring.pop_front();
        }
    }
    auto copy = ring;
    ring.clear();
    assert(copy.capacity() == 5 && copy.all_prod() == 22);
    copy.push_back(8);
    assert(copy.full() && copy.all_prod() == 30);
    for (int i = 4; i <= 8; ++i)
    {
        assert(copy.all_prod() == (i + 8) * (9 - i) / 2);
        copy.pop_front();
    }
    assert(copy.empty() && ring.empty());
}

void Check(const Queue &q, const std::string &s, Counter &counter)
{
    assert(q.size() == s.size());
    assert(q.empty() == s.empty());
    assert(q.full() == (s.size() == q.capacity()));
    counter = {};
    assert(q.all_prod() == s);
    assert(counter.calls <= 1);
}

void Update(Queue &q, const std::string &x)
{
    if (x.empty())
    {
        q.pop_front();
    }
    else
    {
        q.push_back(x);
    }
}

void Explore(const Queue &q, const std::string &s, Counter &counter, int depth)
{
    Check(q, s, counter);
    if (depth == 0)
    {
        return;
    }
    for (bool insert : {false, true})
    {
        if (insert ? q.full() : q.empty())
        {
            continue;
        }
        const auto x = insert ? std::string(1, static_cast<char>('a' + depth)) : std::string{};
        const auto expected = insert ? s + x : s.substr(1);
        auto next = q;
        counter = {};
        Update(next, x);
        const int calls = counter.calls;
        assert(calls <= (insert ? 3 : 2));
        if (depth > 5)
        {
            for (int i = 1; i <= calls; ++i)
            {
                Queue other = q;
                counter = {0, i};
                try
                {
                    Update(other, x);
                    assert(false);
                }
                catch (const std::runtime_error &)
                {
                    Check(other, s, counter);
                }
                Update(other, x);
                Check(other, expected, counter);
                // 先頭以外の途中結果を壊していないか、すべての接尾辞も調べる。
                for (std::size_t start = 1; start <= expected.size(); ++start)
                {
                    other.pop_front();
                    Check(other, expected.substr(start), counter);
                }
            }
        }
        Explore(next, expected, counter, depth - 1);
        Check(q, s, counter);
    }
}

void WrappedRebuild()
{
    Counter counter;
    // a b と c d をまとめた後の削除では、cd を再利用し bcd だけを作る。
    Queue small(4, "", Append{&counter});
    for (const auto *value : {"a", "b", "c", "d"})
    {
        small.push_back(value);
    }
    counter = {};
    small.pop_front();
    assert(counter.calls <= 1);
    Check(small, "bcd", counter);
    small.pop_front();
    Check(small, "cd", counter);

    for (int offset : {2, 4, 7, 9})
    {
        Queue q(10, "", Append{&counter});
        q.push_back("a");
        // 1個を残して先頭をずらし、組み直し中に左右のカーソルを折り返す。
        for (int i = 0; i < offset; ++i)
        {
            q.push_back("a");
            q.pop_front();
        }
        for (char c = 'b'; c <= 'i'; ++c)
        {
            q.push_back(std::string(1, c));
        }
        auto copy = q;
        Queue moved(std::move(copy));
        q.clear();
        Check(copy, "", counter);
        assert(copy.capacity() == 0);
        Explore(moved, "abcdefghi", counter, 7);
    }
}

void RandomUpdates()
{
    Counter counter;
    std::mt19937 rng(71229);
    for (auto capacity : {1U, 3U, 10U, 63U, 256U, 1025U})
    {
        Queue q(capacity, "", Append{&counter});
        std::string reference;
        for (int i = 0; i < 12000; ++i)
        {
            const bool insert = q.empty() || (!q.full() && (rng() % 5 < 3));
            const std::string x = insert ? std::string(1, static_cast<char>(rng() % 128)) : std::string{};
            counter = {};
            Update(q, x);
            assert(counter.calls <= (insert ? 3 : 2));
            if (insert)
            {
                reference += x;
            }
            else
            {
                reference.erase(0, 1);
            }
            Check(q, reference, counter);
        }
        Queue copy(0, "", Append{&counter});
        copy = q;
        q.clear();
        Check(q, "", counter);
        Check(copy, reference, counter);
        q = std::move(copy);
        assert(copy.capacity() == 0);
        Check(copy, "", counter);
        Check(q, reference, counter);
        Queue &alias = q;
        q = std::move(alias);
        Check(q, reference, counter);
        q.clear();
        q.push_back("z");
        Check(q, "z", counter);
    }
}
} // namespace

int main()
{
    Counter counter;
    for (std::size_t c = 0; c <= 10; ++c)
    {
        Queue q(c, "", Append{&counter});
        Explore(q, "", counter, 15);
#ifndef SKIP_RUNTIME_CHECKS
        try
        {
            q.pop_front();
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
        for (std::size_t i = 0; i < c; ++i)
        {
            q.push_back("a");
        }
        try
        {
            q.push_back("b");
            assert(false);
        }
        catch (const std::length_error &)
        {
            Check(q, std::string(c, 'a'), counter);
        }
#endif
    }
    WrappedRebuild();
    RandomUpdates();
    CopyAndMove();
    sirkit::DabaLite<bool, std::logical_and<>> flags(2, true);
    flags.push_back(false);
    flags.push_back(true);
    assert(!flags.all_prod());
    flags.pop_front();
    assert(flags.all_prod());
}
