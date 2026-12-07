// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Dynamic_Affine_Sequence.cpp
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
