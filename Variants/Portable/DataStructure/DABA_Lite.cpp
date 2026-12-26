// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/DABA_Lite.cpp
// 参考（DABA Lite、§6）: https://arxiv.org/abs/2009.13768
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/daba_lite.md
//
// API一覧
// DabaLite<T, Op>(capacity, identity, op=Op{}): 固定容量の空キュー。構築は O(capacity+1) 時間・領域。
// identity は左右の単位元。op(a,b) は const で呼べる結合演算。非可換でもよい。
// push_back(value) で末尾に追加、pop_front() で先頭を削除。満杯への追加と空からの削除は不可。
// all_prod() は先頭から順に合成した値。空なら identity。追加、削除、集約の結合は各最大 3、2、1 回。
// size(), capacity(), empty(), full(), clear() は要素数、容量、空判定、満杯判定、全削除。領域は再利用。
// 値の操作と結合を定数時間として各操作は最悪 O(1)。個々の元の値は取り出せない。
// T と Op はコピー可能で T のムーブ代入は noexcept。コピーは独立、移動元は容量 0。代入には例外を投げない交換が必要。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DABA_LITE_DEFINED
#define SIRKIT_DABA_LITE_DEFINED
template <class T, class Op>
class DabaLite
{
    static_assert(std::is_nothrow_move_assignable_v<T>);

    struct Cell
    {
        T value;
    };
    struct Window
    {
        std::size_t head = 0, end = 0; // 先頭と次に追加する位置
        std::size_t front = 0, back = 0; // 前半と後半の長さ
        std::size_t left = 0, right = 0; // 組み直しの両端。等しければ完了。
    };
    [[no_unique_address]] Op op_;
    T identity_, frozen_, tail_;
    std::size_t capacity_;
    // 自明な型は書き込むまで触れない。ほかの型は既定構築を要求せず、単位元から作る。
    static constexpr bool kTrivial = std::is_trivially_default_constructible_v<T> &&
                                     std::is_trivially_copyable_v<T> && std::is_trivially_copy_assignable_v<T>;
    using Cells = std::conditional_t<kTrivial, std::unique_ptr<Cell[]>, std::vector<Cell>>;
    Cells cells_;
    Window window_;

    static Cells make_cells(std::size_t capacity, const T &identity)
    {
        if constexpr (kTrivial)
        {
            return std::make_unique_for_overwrite<Cell[]>(capacity);
        }
        else
        {
            return Cells(capacity, Cell{identity});
        }
    }

    std::size_t successor(std::size_t i) const noexcept
    {
        return i + 1 == capacity() ? 0 : i + 1;
    }

    std::size_t predecessor(std::size_t i) const noexcept
    {
        return i == 0 ? capacity() - 1 : i - 1;
    }

    T join(const T &a, const T &b) const
    {
        return op_(a, b);
    }

    template <bool Insert>
    void advance(Window next, T &tail)
    {
        const auto gap = next.front - next.back;
        if (gap == 0) [[unlikely]]
        {
            // 前後が同じ長さになったら後半の積を固定し、両端から作り直す。
            T &first = cells_[next.head].value;
            first = join(first, tail);
            frozen_ = std::move(tail);
            // 左端と右端の積は確定した。未処理なのは半開区間 [left, right)。
            next.right = predecessor(next.end);
            next.left = successor(next.head);
            next.front += next.back;
            next.back = 0;
        }
        else
        {
            if (next.left != next.right)
            {
                const auto left = successor(next.left);
                T &a = cells_[next.left].value;
                const auto right = predecessor(next.right);
                T &b = cells_[right].value;
                // 両方の演算が成功してから書き戻す。
                T left_product = join(a, frozen_);
                if (left == right)
                {
                    // 最後に必要な右側の積は、組み直し開始時の後半全体の積。
                    b = std::move(frozen_);
                }
                else
                {
                    b = join(b, cells_[next.right].value);
                }
                next.right = right;
                next.left = left;
                a = std::move(left_product);
            }
            if constexpr (Insert)
            {
                tail_ = std::move(tail);
            }
        }
        window_ = next;
    }

public:
    explicit DabaLite(std::size_t capacity, const T &identity, Op op = Op{})
        : op_(std::move_if_noexcept(op)), identity_(identity), frozen_(identity), tail_(identity),
          capacity_(capacity), cells_(make_cells(capacity, identity))
    {
    }

    DabaLite(const DabaLite &other)
        : op_(other.op_), identity_(other.identity_), frozen_(other.frozen_), tail_(other.tail_),
          capacity_(other.capacity_), cells_(make_cells(capacity_, identity_)), window_(other.window_)
    {
        // 未使用の領域は読まず、折り返しを含む現在の窓だけを複製する。
        std::size_t pos = window_.head;
        for (std::size_t i = 0; i < size(); ++i)
        {
            cells_[pos] = std::as_const(other.cells_[pos]);
            if (++pos == capacity_)
            {
                pos = 0;
            }
        }
    }

    DabaLite(DabaLite &&other) noexcept(std::is_nothrow_copy_constructible_v<Op> && std::is_nothrow_copy_constructible_v<T>)
        : op_(std::as_const(other.op_)), identity_(std::as_const(other.identity_)),
          frozen_(std::as_const(other.frozen_)), tail_(std::as_const(other.tail_)),
          capacity_(std::exchange(other.capacity_, 0)), window_(std::exchange(other.window_, Window{}))
    {
        cells_.swap(other.cells_);
    }

    DabaLite &operator=(DabaLite other) noexcept
    {
        static_assert(std::is_nothrow_swappable_v<T> && std::is_nothrow_swappable_v<Op>);
        using std::swap;
        swap(op_, other.op_);
        swap(identity_, other.identity_);
        swap(frozen_, other.frozen_);
        swap(tail_, other.tail_);
        cells_.swap(other.cells_);
        swap(capacity_, other.capacity_);
        swap(window_, other.window_);
        return *this;
    }

    std::size_t size() const noexcept
    {
        return window_.front + window_.back;
    }

    std::size_t capacity() const noexcept
    {
        return capacity_;
    }

    bool empty() const noexcept
    {
        return window_.front == 0;
    }

    bool full() const noexcept
    {
        return size() == capacity();
    }

    void clear() noexcept
    {
        window_ = {};
    }

    void push_back(const T &value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (full())
        {
            throw std::length_error("DabaLite: full");
        }
#endif
        cells_[window_.end].value = value;
        const auto end = successor(window_.end);
        // 要素数が0または1なら追加した時点で前半全体の積が完成する。
        if (window_.front <= 1)
        {
            if (window_.front != 0)
            {
                T &first = cells_[window_.head].value;
                first = join(first, value);
            }
            window_.end = end;
            ++window_.front;
            return;
        }
        auto next = window_;
        T tail = next.back == 0 ? value : join(tail_, value);
        next.end = end;
        ++next.back;
        advance<true>(next, tail);
    }

    void pop_front()
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (empty())
        {
            throw std::out_of_range("DabaLite: empty");
        }
#endif
        auto next = window_;
        // 空でなければ前半の方が長い。前半が1個のとき、後半は空。
        if (next.front == 1)
        {
            clear();
            return;
        }
        next.head = successor(next.head);
        --next.front;
        if (next.front == 1)
        {
            if (next.back != 0)
            {
                T &first = cells_[next.head].value;
                first = join(first, tail_);
                next.front = 2;
                next.back = 0;
            }
            window_ = next;
            return;
        }
        advance<false>(next, tail_);
    }

    T all_prod() const
    {
        if (empty())
        {
            return identity_;
        }
        const T &first = cells_[window_.head].value;
        return window_.back == 0 ? first : join(first, tail_);
    }
};
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
