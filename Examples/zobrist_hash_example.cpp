// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Zobrist_Hash.cpp"
#include <cassert>

int main()
{
    const sirkit::ZobristHash hash(42);
    sirkit::ZobristHash::Value set;
    set ^= hash(7);
    set ^= hash(3);
    assert(set == (hash(3) ^ hash(7)));
    set ^= hash(7);
    assert(set == hash(3));

    auto multiset = hash(3) + hash(3) + hash(7);
    multiset -= hash(3);
    assert(multiset == hash(3) + hash(7));
}
