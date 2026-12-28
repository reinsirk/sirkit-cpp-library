// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Dynamic_Interval_Extremum.cpp
// 参考（区間分解と削除可能なヒープ）: https://atcoder.jp/contests/abc342/editorial/9373
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_interval_extremum.md
//
// API一覧
// DynamicIntervalExtremum<T,Compare=std::less<>>(n=0, compare={}): [0,n)上の空の区間集合。O(n+1)時間・領域。
// Tはstd::copy_constructibleを満たす。比較器はconstで呼べる狭義弱順序。std::less<>で最大、std::greater<>で最小、同値なら小さいIDを優先。
// mはclear以降の追加件数。値の操作と比較はO(1)とする。領域は削除済みの値とIDを含めてO(n+1+m log(n+2))。
// insert(l,r,value): [l,r)に値を登録し、0始まりの連番IDを返す。空区間も登録可。償却O(log(n+2) log(m+2))。
// erase(id): 登録を削除し、削除できたかを返す。削除済みならfalse。O(1)。
// query(i): 点iを含む区間の極値をstd::optional<Result>で返す。Result{value,id}はコピー。なければnullopt。
// 削除済みのd件を回収するときO(log(n+2)+d log(m+2))。回収費用を追加に含めると償却O(log(n+2))。
// length()/size()/empty()/active(id): 点の個数/登録中の区間数/空判定/登録中か。各O(1)。
// clear(): 長さを保ち、履歴も解放して次のIDを0に戻す。O(n+1+m log(n+2))。
// コピーはO(n+1+m log(n+2))、比較器のみ共有。移動構築はO(1)、移動元は長さ0。追加・比較に失敗しても登録は保つ。
// SKIP_RUNTIME_CHECKSで端点、点、IDの範囲検査を省く。領域の上限は常に検査。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_INTERVAL_EXTREMUM_DEFINED
#define SIRKIT_DYNAMIC_INTERVAL_EXTREMUM_DEFINED

template <class T, class Compare = std::less<>>
class DynamicIntervalExtremum
{
    using Heap = std::vector<std::size_t>;
    struct Record
    {
        T value;
        bool whole = false;
        bool active = true;
    };

    std::vector<Heap> nodes_;
    std::vector<Record> records_;
    std::shared_ptr<const Compare> compare_;
    std::size_t size_ = 0, whole_ = 0;

    bool better(std::size_t a, std::size_t b) const
    {
        // 小さいIDが勝つには同値で十分。大きいIDが勝つには値が上回る必要がある。
        const auto &x = records_[a].value;
        const auto &y = records_[b].value;
        if (a < b)
        {
            return !(*compare_)(x, y);
        }
        return (*compare_)(y, x);
    }

    void post(std::size_t id, std::size_t l, std::size_t r)
    {
        struct Pending
        {
            Heap *heap;
            std::size_t target;
        };
        // 各段に高々2個。書き込んだ先頭count個だけを逆順にたどる。
        std::array<Pending, 2 * std::numeric_limits<std::size_t>::digits> path;
        std::size_t count = 0;
        auto prepare = [&](std::size_t node)
        {
            auto &h = nodes_[node];
            // 新しいIDが同値で勝つことはない。比較と領域確保がすべて済むまで既存のIDを動かさない。
            const auto &items = records_;
            auto p = h.size();
            while (p && (*compare_)(items[h[(p - 1) / 2]].value, items[id].value))
            {
                p = (p - 1) / 2;
            }
            h.push_back(id);
            path[count++] = {&h, p};
        };
        try
        {
            // 葉の深さが異なっていても、全点は根だけで表せる。
            if (records_[id].whole)
            {
                prepare(1);
            }
            else
            {
                for (l += length(), r += length(); l < r; l /= 2, r /= 2)
                {
                    if (l & 1)
                    {
                        prepare(l++);
                    }
                    if (r & 1)
                    {
                        prepare(--r);
                    }
                }
            }
        }
        catch (...)
        {
            while (count)
            {
                path[--count].heap->pop_back();
            }
            throw;
        }
        while (count)
        {
            auto [h, target] = path[--count];
            for (auto p = h->size() - 1; p != target; p = (p - 1) / 2)
            {
                (*h)[p] = (*h)[(p - 1) / 2];
            }
            (*h)[target] = id;
        }
    }

    // 末尾のIDが入る位置を先に求め、比較が例外を送出してもヒープを保つ。
    void pop(Heap &h) const
    {
        const auto n = h.size() - 1;
        std::size_t p = 0;
        while (p < n / 2)
        {
            auto child = p * 2 + 1;
            if (child + 1 < n && better(h[child + 1], h[child]))
            {
                ++child;
            }
            if (!better(h[child], h.back()))
            {
                break;
            }
            p = child;
        }
        // pから根へ戻りながら、通った子を1段ずつ繰り上げる。
        auto item = h.back();
        while (p)
        {
            std::swap(h[p], item);
            p = (p - 1) / 2;
        }
        h.front() = item;
        h.pop_back();
    }

public:
    struct Result
    {
        T value;
        std::size_t id;
    };

    explicit DynamicIntervalExtremum(std::size_t n = 0, Compare compare = {})
        : compare_(std::make_shared<const Compare>(std::move(compare)))
    {
        if (n > nodes_.max_size() / 2)
        {
            throw std::length_error("DynamicIntervalExtremum: length");
        }
        nodes_.resize(n * 2);
    }

    DynamicIntervalExtremum(const DynamicIntervalExtremum &) = default;
    DynamicIntervalExtremum(DynamicIntervalExtremum &&other) noexcept
        : compare_(other.compare_)
    {
        nodes_.swap(other.nodes_);
        records_.swap(other.records_);
        std::swap(size_, other.size_);
        std::swap(whole_, other.whole_);
    }

    DynamicIntervalExtremum &operator=(DynamicIntervalExtremum other) noexcept
    {
        nodes_.swap(other.nodes_);
        records_.swap(other.records_);
        compare_.swap(other.compare_);
        std::swap(size_, other.size_);
        std::swap(whole_, other.whole_);
        return *this;
    }

    std::size_t length() const noexcept
    {
        return nodes_.size() / 2;
    }

    std::size_t size() const noexcept
    {
        return size_;
    }

    bool empty() const noexcept
    {
        return size_ == 0;
    }

    bool active(std::size_t id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= records_.size())
        {
            throw std::out_of_range("DynamicIntervalExtremum: id");
        }
#endif
        return records_[id].active;
    }

    std::size_t insert(std::size_t l, std::size_t r, T value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > length())
        {
            throw std::out_of_range("DynamicIntervalExtremum: interval");
        }
#endif
        const auto id = records_.size();
        const bool whole = l == 0 && r == length() && l < r;
        records_.push_back({std::move(value), whole});
        try
        {
            post(id, l, r);
        }
        catch (...)
        {
            records_.pop_back();
            throw;
        }
        whole_ += whole;
        ++size_;
        return id;
    }

    bool erase(std::size_t id)
    {
        if (!active(id))
        {
            return false;
        }
        records_[id].active = false;
        whole_ -= records_[id].whole;
        --size_;
        return true;
    }

    std::optional<Result> query(std::size_t i)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= length())
        {
            throw std::out_of_range("DynamicIntervalExtremum: point");
        }
#endif
        if (empty())
        {
            return std::nullopt;
        }
        auto best = records_.size();
        // 有効な区間がすべて全体を覆うときは、根のヒープだけで答えが決まる。
        for (auto v = whole_ == size_ ? 1 : i + length(); v; v /= 2)
        {
            auto &h = nodes_[v];
            if (!h.empty())
            {
                while (!records_[h.front()].active)
                {
                    pop(h);
                    if (h.empty())
                    {
                        break;
                    }
                }
                if (!h.empty() && (best == records_.size() || better(h.front(), best)))
                {
                    best = h.front();
                }
            }
        }
        if (best == records_.size())
        {
            return std::nullopt;
        }
        return Result{records_[best].value, best};
    }

    void clear() noexcept
    {
        for (auto &node : nodes_)
        {
            Heap{}.swap(node);
        }
        std::vector<Record>{}.swap(records_);
        size_ = whole_ = 0;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
