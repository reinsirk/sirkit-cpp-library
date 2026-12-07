#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: db9d9e6c7e33ccce0fbe655a0d908e37e1ca9f830632fc7e795dc670bc48a3a2
// Verify: https://judge.yosupo.jp/problem/dynamic_sequence_range_affine_range_sum
// Submission: https://judge.yosupo.jp/submission/422071

// Library: DataStructure/Dynamic_Affine_Sequence.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_affine_sequence.md
//
// API一覧
// DynamicAffineSequence<Mod=998244353>(values={}): 0始まりの可変長列。2<=Mod<2^30。
// insert(pos,value)/erase(pos): 挿入/削除。reserve(n): n要素を想定して領域を予約。
// reverse(l,r)/apply(l,r,a,b): 半開区間の反転/各要素をa*x+bへ更新。値と係数は法Modで正規化。
// sum(l,r): 半開区間の和。空区間は0。size()/empty(): 要素数/空判定。
// 操作は償却O(1+log(n+1))時間、sum/applyはO(1+log(n+1))時間。
// 構築O(n+1)時間、領域O(最大要素数+予約数+1)。要素数はINT_MAX以下。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_AFFINE_SEQUENCE_DEFINED
#define SIRKIT_DYNAMIC_AFFINE_SEQUENCE_DEFINED

template <std::uint32_t Mod = 998244353>
class DynamicAffineSequence
{
    static_assert(2 <= Mod && Mod < (std::uint32_t{1} << 30));
    using Value = std::uint32_t;
    using Wide = std::uint64_t;
    static constexpr int kWidth = 192;
    static constexpr int kShortReverse = 32;

    struct Affine
    {
        Value a = 1, b = 0;
        [[nodiscard]] Value apply(Value sum, int count = 1) const noexcept
        {
            return static_cast<Value>((Wide{a} * sum + Wide{b} * static_cast<Value>(count)) % Mod);
        }
        [[nodiscard]] Affine after(Affine earlier) const noexcept
        {
            return {static_cast<Value>(Wide{a} * earlier.a % Mod), apply(earlier.b)};
        }
    };

    static Value add(Value a, Value b) noexcept
    {
        const auto total = a + b;
        return std::min(total, total - Mod);
    }

    static Value sum_values(const Value *values, int count) noexcept
    {
        Wide total = 0;
        for (int i = 0; i < count; ++i)
        {
            total += values[i];
        }
        return static_cast<Value>(total % Mod);
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    [[gnu::target("avx2")]]
    static void change_values_avx2(Value *values, int count, Affine op) noexcept
    {
        const auto mod = _mm256_set1_epi32(Mod);
        const auto a = _mm256_set1_epi32(op.a);
        const auto b = _mm256_set1_epi32(op.b);
        // The quotient is low by at most one on canonical values. Adding b
        // leaves a value below 3*Mod, which two subtractions normalize.
        const auto factor = static_cast<Value>((Wide{op.a} << 32) / Mod);
        const auto shoup = _mm256_set1_epi32(factor);
        int i = 0;
        for (; i + 8 <= count; i += 8)
        {
            const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(values + i));
            const auto even = _mm256_srli_epi64(_mm256_mul_epu32(x, shoup), 32);
            const auto odd = _mm256_mul_epu32(_mm256_srli_epi64(x, 32), shoup);
            const auto quotient = _mm256_blend_epi32(even, odd, 0xaa);
            const auto product = _mm256_mullo_epi32(a, x);
            auto reduced = _mm256_add_epi32(_mm256_sub_epi32(product, _mm256_mullo_epi32(quotient, mod)), b);
            reduced = _mm256_min_epu32(reduced, _mm256_sub_epi32(reduced, mod));
            reduced = _mm256_min_epu32(reduced, _mm256_sub_epi32(reduced, mod));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(values + i), reduced);
        }
        for (; i < count; ++i)
        {
            values[i] = op.apply(values[i]);
        }
    }
#endif

    static void change_values(Value *values, int count, Affine op) noexcept
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
        if (count >= 16 && __builtin_cpu_supports("avx2"))
        {
            change_values_avx2(values, count, op);
            return;
        }
#endif
        for (int i = 0; i < count; ++i)
        {
            values[i] = op.apply(values[i]);
        }
    }

    // Positive references identify AVL branches. Negative references identify leaf blocks.
    struct Branch
    {
        std::array<int, 2> child{};
        int count = 0;
        Value sum = 0;
        Affine pending;
        int height = 0;
        bool mapped = false, reversed = false;
    };

    struct Leaf
    {
        std::array<Value, kWidth> values{};
        Affine pending;
        int count = 0;
        Value sum = 0;
        bool mapped = false, reversed = false;
    };

    std::vector<Value> buffer_;
    std::vector<Branch> branches_;
    std::vector<Leaf> leaves_;
    std::vector<int> free_branches_, free_leaves_;
    int root_ = 0;

    [[nodiscard]] int leaf_count(int ref) const { return leaves_[-ref].count; }

    [[nodiscard]] int size_of(int ref) const
    {
        if (ref == 0)
        {
            return 0;
        }
        return ref < 0 ? leaf_count(ref) : branches_[ref].count;
    }

    [[nodiscard]] Value sum_of(int ref) const
    {
        return ref < 0 ? leaves_[-ref].sum : branches_[ref].sum;
    }

    void pull(int ref)
    {
        auto &node = branches_[ref];
        const auto [left, right] = node.child;
        node.count = size_of(left) + size_of(right);
        node.height = std::max(height(left), height(right)) + 1;
        node.sum = add(sum_of(left), sum_of(right));
    }

    template <class Node>
    static void set_action(Node &node, Affine operation)
    {
        node.sum = operation.apply(node.sum, node.count);
        node.pending = node.mapped ? operation.after(node.pending) : operation;
        node.mapped = true;
    }

    void apply_to(int ref, Affine operation)
    {
        if (ref < 0)
        {
            set_action(leaves_[-ref], operation);
        }
        else
        {
            set_action(branches_[ref], operation);
        }
    }

    void flip(int ref)
    {
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            leaf.reversed = !leaf.reversed;
        }
        else
        {
            auto &node = branches_[ref];
            node.reversed = !node.reversed;
            std::swap(node.child[0], node.child[1]);
        }
    }

    void push(int ref)
    {
        auto &node = branches_[ref];
        if (node.mapped)
        {
            apply_to(node.child[0], node.pending);
            apply_to(node.child[1], node.pending);
            node.mapped = false;
        }
        if (node.reversed)
        {
            flip(node.child[0]);
            flip(node.child[1]);
            node.reversed = false;
        }
    }

    void materialize(Leaf &leaf)
    {
        if (leaf.mapped)
        {
            change_values(leaf.values.data(), leaf.count, leaf.pending);
            leaf.mapped = false;
        }
        if (leaf.reversed)
        {
            std::reverse(leaf.values.begin(), leaf.values.begin() + leaf.count);
            leaf.reversed = false;
        }
    }

    int make_leaf(std::span<const Value> values)
    {
        int slot;
        if (free_leaves_.empty())
        {
            slot = static_cast<int>(leaves_.size());
            leaves_.emplace_back();
        }
        else
        {
            slot = free_leaves_.back();
            free_leaves_.pop_back();
        }
        auto &leaf = leaves_[slot];
        leaf.count = static_cast<int>(values.size());
        leaf.mapped = leaf.reversed = false;
        std::copy(values.begin(), values.end(), leaf.values.begin());
        leaf.sum = sum_values(values.data(), leaf.count);
        return -slot;
    }

    [[nodiscard]] int fresh_branch()
    {
        int slot;
        if (free_branches_.empty())
        {
            slot = static_cast<int>(branches_.size());
            branches_.emplace_back();
        }
        else
        {
            slot = free_branches_.back();
            free_branches_.pop_back();
        }
        auto &branch = branches_[slot];
        branch.mapped = branch.reversed = false;
        return slot;
    }

    [[nodiscard]] int height(int ref) const
    {
        return ref < 0 ? 1 : branches_[ref].height;
    }

    int pivot(int root, int direction)
    {
        const auto child = branches_[root].child[direction];
        push(child);
        branches_[root].child[direction] = branches_[child].child[direction ^ 1];
        branches_[child].child[direction ^ 1] = root;
        pull(root);
        pull(child);
        return child;
    }

    int balance(int root)
    {
        const auto [left, right] = branches_[root].child;
        const auto difference = height(left) - height(right);
        if (difference > 1 || difference < -1)
        {
            const int direction = static_cast<int>(difference < 0);
            const auto child = branches_[root].child[direction];
            push(child);
            if (height(branches_[child].child[direction ^ 1]) > height(branches_[child].child[direction]))
            {
                branches_[root].child[direction] = pivot(child, direction ^ 1);
            }
            return pivot(root, direction);
        }
        pull(root);
        return root;
    }

    int join_at(int left, int right, int middle)
    {
        const auto difference = height(left) - height(right);
        if (difference > 1)
        {
            push(left);
            branches_[left].child[1] = join_at(branches_[left].child[1], right, middle);
            return balance(left);
        }
        if (difference < -1)
        {
            push(right);
            branches_[right].child[0] = join_at(left, branches_[right].child[0], middle);
            return balance(right);
        }
        branches_[middle].child = {left, right};
        pull(middle);
        return middle;
    }

    int raw_join(int left, int right)
    {
        if (left == 0 || right == 0)
        {
            return left + right;
        }
        const int top = fresh_branch();
        return join_at(left, right, top);
    }

    std::pair<int, int> raw_split(int ref, int position)
    {
        if (position == 0)
        {
            return {0, ref};
        }
        if (position == size_of(ref))
        {
            return {ref, 0};
        }
        if (ref < 0)
        {
            const auto &leaf = leaves_[-ref];
            const auto old_count = leaf.count;
            const int smaller_count = std::min(position, old_count - position);
            const bool first_is_small = position <= old_count - position;
            const bool small_at_start = first_is_small != leaf.reversed;
            const auto small_offset = small_at_start ? 0 : old_count - smaller_count;
            const auto pending = leaf.pending;
            const auto mapped = leaf.mapped, reversed = leaf.reversed;
            std::array<Value, kWidth> values;
            std::copy_n(leaf.values.begin() + small_offset, smaller_count, values.begin());
            const int smaller = make_leaf(std::span(values).first(smaller_count));
            auto &small = leaves_[-smaller];
            auto &large = leaves_[-ref];
            small.pending = pending;
            small.mapped = mapped;
            small.reversed = reversed;
            if (mapped)
            {
                small.sum = pending.apply(small.sum, smaller_count);
            }
            if (small_at_start)
            {
                std::memmove(large.values.data(), large.values.data() + smaller_count,
                             (old_count - smaller_count) * sizeof(Value));
            }
            large.count = old_count - smaller_count;
            large.sum = add(large.sum, Mod - small.sum);
            return first_is_small ? std::pair{smaller, ref} : std::pair{ref, smaller};
        }
        push(ref);
        const auto [left, right] = branches_[ref].child;
        const int middle = size_of(left);
        if (position < middle)
        {
            auto [first, after] = raw_split(left, position);
            return {first, join_at(after, right, ref)};
        }
        if (position > middle)
        {
            auto [before, last] = raw_split(right, position - middle);
            return {join_at(left, before, ref), last};
        }
        free_branches_.push_back(ref);
        return {left, right};
    }

    Value leaf_sum(int ref, int from, int to) const
    {
        const auto &leaf = leaves_[-ref];
        if (leaf.reversed)
        {
            const int begin = leaf.count - to;
            to = leaf.count - from;
            from = begin;
        }
        const auto value = sum_values(leaf.values.data() + from, to - from);
        return leaf.mapped ? leaf.pending.apply(value, to - from) : value;
    }

    Value query(int ref, int from, int to) const
    {
        if (from == 0 && to == size_of(ref))
        {
            return sum_of(ref);
        }
        if (ref < 0)
        {
            return leaf_sum(ref, from, to);
        }
        const auto &node = branches_[ref];
        const auto [left, right] = node.child;
        const int split = size_of(left);
        const auto part = [&](int child, int l, int r)
        {
            if (node.reversed)
            {
                const auto n = size_of(child);
                return query(child, n - r, n - l);
            }
            return query(child, l, r);
        };
        Value result;
        if (to <= split)
        {
            result = part(left, from, to);
        }
        else if (from >= split)
        {
            result = part(right, from - split, to - split);
        }
        else
        {
            result = add(part(left, from, split), part(right, 0, to - split));
        }
        return node.mapped ? node.pending.apply(result, to - from) : result;
    }

    void update(int ref, int from, int to, Affine action)
    {
        if (from == 0 && to == size_of(ref))
        {
            apply_to(ref, action);
            return;
        }
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            materialize(leaf);
            const int count = to - from;
            auto *values = leaf.values.data() + from;
            const auto before = sum_values(values, count);
            change_values(values, count, action);
            leaf.sum = add(add(leaf.sum, Mod - before), action.apply(before, count));
            return;
        }
        push(ref);
        const auto [left, right] = branches_[ref].child;
        const auto split = size_of(left);
        if (from < split)
        {
            update(left, from, std::min(to, split), action);
        }
        if (to > split)
        {
            update(right, std::max(0, from - split), to - split, action);
        }
        branches_[ref].sum = add(sum_of(left), sum_of(right));
    }

    bool insert_inside(int ref, int pos, Value value)
    {
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            if (leaf.count == kWidth)
            {
                return false;
            }
            materialize(leaf);
            std::copy_backward(leaf.values.begin() + pos, leaf.values.begin() + leaf.count,
                               leaf.values.begin() + leaf.count + 1);
            leaf.values[pos] = value;
            ++leaf.count;
            leaf.sum = add(leaf.sum, value);
            return true;
        }
        push(ref);
        const auto [left, right] = branches_[ref].child;
        const auto split = size_of(left);
        const auto success = pos < split ? insert_inside(left, pos, value)
                                         : insert_inside(right, pos - split, value);
        if (!success)
        {
            return false;
        }
        pull(ref);
        return true;
    }

    bool erase_inside(int ref, int pos)
    {
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            if (leaf.count == 1)
            {
                return false;
            }
            materialize(leaf);
            leaf.sum = add(leaf.sum, Mod - leaf.values[pos]);
            std::move(leaf.values.begin() + pos + 1, leaf.values.begin() + leaf.count, leaf.values.begin() + pos);
            --leaf.count;
            return true;
        }
        push(ref);
        const auto [left, right] = branches_[ref].child;
        const auto split = size_of(left);
        const auto success = pos < split ? erase_inside(left, pos) : erase_inside(right, pos - split);
        if (!success)
        {
            return false;
        }
        pull(ref);
        return true;
    }

    void copy_out(int ref, int from, int to, Value *destination)
    {
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            materialize(leaf);
            std::copy_n(leaf.values.begin() + from, to - from, destination);
            return;
        }
        push(ref);
        const auto [left, right] = branches_[ref].child;
        const auto split = size_of(left);
        if (from < split)
        {
            copy_out(left, from, std::min(to, split), destination);
        }
        if (to > split)
        {
            copy_out(right, std::max(0, from - split), to - split, destination + std::max(0, split - from));
        }
    }

    void assign_range(int ref, int from, int to, const Value *source)
    {
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            std::copy_n(source, to - from, leaf.values.begin() + from);
            leaf.sum = sum_values(leaf.values.data(), leaf.count);
            return;
        }
        const auto [left, right] = branches_[ref].child;
        const auto split = size_of(left);
        if (from < split)
        {
            assign_range(left, from, std::min(to, split), source);
        }
        if (to > split)
        {
            assign_range(right, std::max(0, from - split), to - split, source + std::max(0, split - from));
        }
        branches_[ref].sum = add(sum_of(left), sum_of(right));
    }

    void flatten(int ref, Value *target)
    {
        if (ref < 0)
        {
            auto &leaf = leaves_[-ref];
            materialize(leaf);
            std::copy_n(leaf.values.begin(), leaf.count, target);
            return;
        }
        push(ref);
        const auto [left, right] = branches_[ref].child;
        flatten(left, target);
        flatten(right, target + size_of(left));
    }

    int build_balanced(std::span<const Value> values, std::size_t leaves)
    {
        if (leaves == 1)
        {
            return make_leaf(values);
        }
        const auto middle = leaves / 2;
        const auto offset = middle * kWidth;
        const auto left = build_balanced(values.first(offset), middle);
        const auto right = build_balanced(values.subspan(offset), leaves - middle);
        const int branch = fresh_branch();
        branches_[branch].child = {left, right};
        pull(branch);
        return branch;
    }

    void build(std::span<const Value> values)
    {
        root_ = values.empty() ? 0 : build_balanced(values, (values.size() - 1) / kWidth + 1);
    }

    static void check_capacity(std::size_t count)
    {
        if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        {
            throw std::length_error("DynamicAffineSequence: size");
        }
    }

    void reserve_blocks(std::size_t capacity)
    {
        branches_.reserve(capacity);
        leaves_.reserve(capacity);
        free_branches_.reserve(capacity);
        free_leaves_.reserve(capacity);
        if (branches_.empty())
        {
            branches_.emplace_back();
        }
        if (leaves_.empty())
        {
            leaves_.emplace_back();
        }
    }

    void prepare_structure()
    {
        const auto slots = std::max(branches_.size(), leaves_.size()) + 8;
        const auto capacity = std::min({branches_.capacity(), leaves_.capacity(),
                                        free_branches_.capacity(), free_leaves_.capacity()});
        if (slots > capacity)
        {
            reserve_blocks(slots + slots / 2);
        }

        const auto count = size();
        const auto live_blocks = leaves_.size() - 1 - free_leaves_.size();
        if (live_blocks <= static_cast<std::size_t>(3 * (count / kWidth) + 16))
        {
            return;
        }
        // Allocate the buffer before touching the current tree. A rebuild
        // uses fewer live blocks, so it fits in the already reserved slots.
        buffer_.resize(count);
        flatten(root_, buffer_.data());
        branches_.resize(1);
        leaves_.resize(1);
        free_branches_.clear();
        free_leaves_.clear();
        build(buffer_);
    }

    void check_position(int position, bool at_end) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position < 0 || position > size() || (!at_end && position == size()))
        {
            throw std::out_of_range("DynamicAffineSequence: position");
        }
#else
        (void)position;
        (void)at_end;
#endif
    }

    void check_range(int from, int to) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (from < 0 || from > to || to > size())
        {
            throw std::out_of_range("DynamicAffineSequence: range");
        }
#else
        (void)from;
        (void)to;
#endif
    }

public:
    DynamicAffineSequence() = default;

    explicit DynamicAffineSequence(std::span<const Value> values)
    {
        reserve(values.size());
        if (std::ranges::all_of(values, [](Value x) { return x < Mod; }))
        {
            build(values);
        }
        else
        {
            std::vector<Value> normal(values.size());
            std::ranges::transform(values, normal.begin(), [](Value x) { return x % Mod; });
            build(normal);
        }
    }

    DynamicAffineSequence(const DynamicAffineSequence &) = default;
    DynamicAffineSequence(DynamicAffineSequence &&other) noexcept { swap(other); }

    DynamicAffineSequence &operator=(DynamicAffineSequence other) noexcept
    {
        swap(other);
        return *this;
    }

    void swap(DynamicAffineSequence &other) noexcept
    {
        branches_.swap(other.branches_);
        leaves_.swap(other.leaves_);
        free_branches_.swap(other.free_branches_);
        free_leaves_.swap(other.free_leaves_);
        buffer_.swap(other.buffer_);
        std::swap(root_, other.root_);
    }

    [[nodiscard]] int size() const noexcept { return size_of(root_); }
    [[nodiscard]] bool empty() const noexcept { return root_ == 0; }

    void reserve(std::size_t count)
    {
        check_capacity(count);
        reserve_blocks(3 * (count / kWidth) + 24);
    }

    void insert(int position, Value value)
    {
        check_position(position, true);
        check_capacity(static_cast<std::size_t>(size()) + 1);
        value %= Mod;
        if (root_ != 0 && insert_inside(root_, position, value))
        {
            return;
        }
        prepare_structure();
        const auto [left, right] = raw_split(root_, position);
        root_ = raw_join(raw_join(left, make_leaf({&value, 1})), right);
    }

    void erase(int position)
    {
        check_position(position, false);
        prepare_structure();
        if (erase_inside(root_, position))
        {
            return;
        }
        const auto [left, tail] = raw_split(root_, position);
        const auto [one, right] = raw_split(tail, 1);
        free_leaves_.push_back(-one);
        root_ = raw_join(left, right);
    }

    void reverse(int from, int to)
    {
        check_range(from, to);
        if (to - from <= 1)
        {
            return;
        }
        if (to - from <= kShortReverse)
        {
            std::array<Value, kShortReverse> values;
            copy_out(root_, from, to, values.data());
            std::reverse(values.begin(), values.begin() + (to - from));
            assign_range(root_, from, to, values.data());
            return;
        }
        prepare_structure();
        const auto [left, tail] = raw_split(root_, from);
        const auto [middle, right] = raw_split(tail, to - from);
        flip(middle);
        root_ = raw_join(raw_join(left, middle), right);
    }

    void apply(int from, int to, Value a, Value b)
    {
        check_range(from, to);
        if (from != to)
        {
            update(root_, from, to, {a % Mod, b % Mod});
        }
    }

    [[nodiscard]] Value sum(int from, int to) const
    {
        check_range(from, to);
        return from == to ? 0 : query(root_, from, to);
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    int n{}, q{};
    if (!(verify_in >> n >> q))
    {
        return 0;
    }
    std::vector<std::uint32_t> initial(n);
    for (auto &value : initial)
    {
        verify_in >> value;
    }
    sirkit::DynamicAffineSequence sequence(initial);
    sequence.reserve(static_cast<std::size_t>(n) + q);
    for (int i = 0; i < q; ++i)
    {
        int type{}, left{};
        verify_in >> type >> left;
        if (type == 0)
        {
            std::uint32_t value{};
            verify_in >> value;
            sequence.insert(left, value);
        }
        else if (type == 1)
        {
            sequence.erase(left);
        }
        else
        {
            int right{};
            verify_in >> right;
            if (type == 2)
            {
                sequence.reverse(left, right);
            }
            else if (type == 3)
            {
                std::uint32_t a{}, b{};
                verify_in >> a >> b;
                sequence.apply(left, right, a, b);
            }
            else
            {
                verify_out << sequence.sum(left, right) << '\n';
            }
        }
    }
}
