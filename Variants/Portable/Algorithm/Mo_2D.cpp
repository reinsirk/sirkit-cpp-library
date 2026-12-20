// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Mo_2D.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/mo_2d.md
// API一覧
// Mo2D(rows,cols): 固定盤面の長方形クエリを記録する。0始まり。構築O(1)。
// add_query(top,left,bottom,right): [top,bottom)×[left,right)を追加。空も可。登録順のIDを返す。償却O(1)。
// rows()/cols()/query_count()/empty()/query(id)/queries(): 形・件数・要求なし・要求のコピー・一覧。O(1)。
// queries()の参照は変更まで。reserve_queries(n)は再確保時O(Q)、clear_requests()は形を保ちO(Q)。
// order(row_block=0,col_block=0): 蛇行順のID列。幅0は各軸で自動。Q件でO(1+Q log(Q+1))時間・O(1+Q)領域。
// run(add,erase,answer,row_block=0,col_block=0): 空から開始し、差分のマスだけをadd/erase(row,col)。
// 集計が一致したらanswer(id)。最後のQueryを返す。要求なしは全辺0。再実行前に集計を空にする。
// orderに加え、マスの出入りD回と回答Q回。各O(1)なら追加O(Q+D)時間。自動幅でD=O(rows*cols*Q^(3/4))。
// コールバック中は本体を変更しない。例外時に外部集計は戻さない。検査省略時も形・範囲・幅の条件は同じ。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MO_2D_DEFINED
#define SIRKIT_MO_2D_DEFINED
class Mo2D
{
public:
    struct Query
    {
        int top, left, bottom, right;
        bool operator==(const Query &) const = default;
    };

private:
    int rows_, cols_;
    std::vector<Query> queries_;

    // a のうち b と重ならない部分を、上下の帯と中央の左右の帯に分ける。
    template<class Visit>
    static void difference(Query a, Query b, Visit &visit)
    {
        const auto strip = [&](int top, int left, int bottom, int right) {
            if (left >= right) return;
            for (int i = top; i < bottom; ++i)
                for (int j = left; j < right; ++j)
                    std::invoke(visit, i, j);
        };
        const int top = std::max(a.top, b.top), bottom = std::min(a.bottom, b.bottom);
        const int left = std::max(a.left, b.left), right = std::min(a.right, b.right);
        if (top >= bottom || left >= right)
        {
            strip(a.top, a.left, a.bottom, a.right);
            return;
        }
        strip(a.top, a.left, top, a.right);
        strip(bottom, a.left, a.bottom, a.right);
        strip(top, a.left, bottom, left);
        strip(top, right, bottom, a.right);
    }

public:
    Mo2D(int rows, int cols) : rows_(rows), cols_(cols)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (rows < 0 || cols < 0) throw std::invalid_argument("Mo2D shape");
#endif
    }

    int rows() const noexcept { return rows_; }
    int cols() const noexcept { return cols_; }
    std::size_t query_count() const noexcept { return queries_.size(); }
    bool empty() const noexcept { return queries_.empty(); }
    std::span<const Query> queries() const noexcept { return queries_; }
    Query query(std::size_t id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= query_count()) throw std::out_of_range("Mo2D query ID");
#endif
        return queries_[id];
    }
    void reserve_queries(std::size_t n) { queries_.reserve(n); }
    void clear_requests() noexcept { queries_.clear(); }

    std::size_t add_query(int top, int left, int bottom, int right)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (top < 0 || top > bottom || bottom > rows_ || left < 0 || left > right || right > cols_)
            throw std::out_of_range("Mo2D rectangle");
#endif
        queries_.push_back({top, left, bottom, right});
        return query_count() - 1;
    }

    std::vector<std::size_t> order(int row_block = 0, int col_block = 0) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (row_block < 0 || col_block < 0) throw std::invalid_argument("Mo2D block size");
#endif
        if (empty()) return {};
        const auto groups = static_cast<int>(std::ceil(std::sqrt(std::sqrt(static_cast<double>(query_count())))));
        const auto width = [groups](int n) { return n == 0 ? 1 : 1 + (n - 1) / groups; };
        if (!row_block) row_block = width(rows_);
        if (!col_block) col_block = width(cols_);

        struct Entry
        {
            std::array<int, 4> key;
            std::size_t id;
        };
        std::vector<Entry> entries;
        entries.reserve(query_count());
        for (std::size_t id = 0; id < query_count(); ++id)
        {
            const auto [t, l, b, r] = queries_[id];
            // 長い軸の終端を最後に走査する。先行するブロックの偶奇で向きを反転する。
            const int a = t / row_block, c = l / col_block;
            std::array<int, 4> key = rows_ > cols_ ? std::array{c, r / col_block, a, b}
                                                   : std::array{a, b / row_block, c, r};
            int parity = 0;
            for (auto &x : key)
            {
                const int bit = x & 1;
                if (parity) x = -x;
                parity ^= bit;
            }
            entries.push_back({key, id});
        }
        std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
            return a.key == b.key ? a.id < b.id : a.key < b.key;
        });
        std::vector<std::size_t> ids;
        ids.reserve(entries.size());
        for (const auto &entry : entries) ids.push_back(entry.id);
        return ids;
    }

    template<class Add, class Erase, class Answer>
    Query run(Add &&add, Erase &&erase, Answer &&answer, int row_block = 0, int col_block = 0) const
    {
        Query current{};
        for (auto id : order(row_block, col_block))
        {
            const auto next = queries_[id];
            difference(current, next, erase);
            difference(next, current, add);
            current = next;
            std::invoke(answer, id);
        }
        return current;
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
