#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 5ecc2e5e791540e45d942b5aea0ada35adf87e132e90ce3ee07aeda4e9ac83f0
// Verify: https://judge.yosupo.jp/problem/point_set_range_frequency
// Submission: https://judge.yosupo.jp/submission/428583

// Library: Algorithm/Mo.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://nyaannyaan.github.io/library/misc/mo.hpp.html
// 区間移動とblock順序の数学的構成を参考に独立実装。更新版は時刻の往復、巻き戻し版は状態の保存と復元を加える。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/mo.md
// API一覧
// Mo(n=0): 長さn>=0の配列上の静的Mo。構築O(1)。add_query(l,r)は半開区間を記録し安定な要求IDを返す。
// MoWithUpdates(n=0): 構築O(1)。add_update(pos)が変更IDを返す。値と旧値は利用側が保持する。
//   add_query(l,r)は現在の変更数の時刻、add_query(l,r,time)は記録済みの任意時刻で照会を記録。
// QueryはMoでは{left,right}、更新版では{left,right,time}。query(id)は値、queries()はconst span。
// 更新版のupdate_position(id)/updates()は変更位置/そのconst span。追加は償却O(1)。確保失敗時内容維持。
// 共通: length()/query_count()/empty()は配列長/要求数/要求なし。更新版update_count()は変更数。
// block_size(b=0): 実際の幅B。正のbはその値、0は自動で1<=B<=max(1,n)。O(log(n+1))。
//   静的は整数演算でfloor(sqrt(2n^2/max(1,Q)))。更新版はQ=0を1として4QB^3>=3n^2B+12Un^2となる最小のBを倍精度で求める。
// order(b=0): runの処理順の要求ID vector。静的はleft block→right、更新版はleft/right block→timeで蛇行。
//   全sortキーが同じならID順。ID自体は追加順から変えない。O(Q log(Q+1)+log(n+1))時間・O(Q)作業領域。
// Mo.run(add_left,add_right,erase_left,erase_right,answer,b=0): 各伸縮でindex、answerで要求IDをstd::invoke。
//   run(add,erase,answer,b=0)は左右対称版。戻り値Window{left,right}は最後の区間、要求なしは{0,0}。
// Mo.run_rollback(add_left,add_right,snapshot,rollback,reset,answer,b=0): 削除を使わない巻き戻しMo。
//   run_rollback(add,snapshot,rollback,reset,answer,b=0)は左右対称版。幅はblock_size(b)。
//   各照会でsnapshot()→追加→answer→rollback()を呼ぶ。rollbackは直前のsnapshotの状態へ戻す。保存は同時に1つ。
//   resetは右側を伸ばしたblockの後に呼び、集計を空へ戻す。処理順はleft block→right昇順→ID。終了時は空。
// 更新版.run(add_left,add_right,erase_left,erase_right,apply,undo,answer,b=0):
//   apply/undo(change_id,left,right)で1時刻進退し、その後区間を移動する。run(add,erase,apply,undo,answer,b=0)も可。
//   戻り値State{left,right,time}。要求なしは{0,0,0}。
// 外部の初期集計は空、更新版の値は時刻0。最初の空区間は最初に処理する要求のleftに置く。
// run終了時の外部状態は戻り値の区間/時刻のまま。再実行前に利用側で初期状態へ戻す。
// callbackはlvalueとして呼べること。callback中に本体を変更/移動しない。例外時に本体記録/viewは維持するが外部状態は戻さない。
// 計算用領域はcallback前に確保する。N=n,Q=照会数,U=変更数,K=1+floor(N/B)として、sort以外の移動・追加回数は
//   静的・巻き戻しO(QB+NK+Q)、更新版O(QB+NK+UK^2+Q)。巻き戻しのresetは最大K回。callback自身の費用は別。
//   自動幅が最速とは保証しない。
// reserve_queries(cap)、更新版reserve_updates(cap): 記録容量を予約。clear_requests(): nを保ち全記録を消す。
// reset(n=0)/clear(): 全初期化/長さ0。copyはO(Q+U)で独立・代入強保証。move元は長さ0/記録なし、swap O(1)。
// 形・件数・要求/変更の取得はO(1)。reserveは再確保時O(Q)/O(U)。reset/clearは記録の破棄を含む。
// viewは追加/容量変更/clear/代入/所有権移動まで有効。番号/負数/区間/時刻/負の幅の検査はSKIP_RUNTIME_CHECKSで除外。
// 容量保護、幅0の自動選択、整数計算の0除算回避は検査省略時も維持。
//
// [同梱の二次元Mo]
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
#include <bit>
#include <cstdint>
#include <type_traits>
#include <utility>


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

#ifndef SIRKIT_MO_ORDERING_HELPERS_DEFINED
#define SIRKIT_MO_ORDERING_HELPERS_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
struct MoOrderEntry { std::size_t id; std::int32_t left, right; };
struct TimedMoOrderEntry { std::size_t id, time; std::int32_t left, right; };

// 幅 d と s = 31 + ceil(log2 d) に対し、2^s / d を切り上げて乗数を作る。
// 0 <= x < 2^31 では x/d からの増分は 1/d 未満で、次の整数には届かない。
// 乗数は 2^32 以下なので、シフト前の積も 2^63 未満に収まる。
class MoBlock
{
    unsigned shift_;
    std::uint64_t scale_;

public:
    explicit MoBlock(std::uint32_t d) noexcept
        : shift_(31u + static_cast<unsigned>(std::bit_width(d - 1))),
          scale_(((std::uint64_t{1} << shift_) + d - 1) / d)
    {
    }
    std::uint64_t operator()(std::int32_t x) const noexcept
    {
        return (static_cast<std::uint64_t>(x) * scale_) >> shift_;
    }
};

inline std::uint64_t mo_integer_sqrt(std::uint64_t value) noexcept
{
    // 平方根の桁数は元の桁数の半分（切り上げ）以下。上限の二乗も 64 ビットに収まる。
    std::uint64_t low = 0, high = (std::uint64_t{1} << ((std::bit_width(value) + 1) / 2)) - 1;
    while (low < high)
    {
        const auto distance = high - low, middle = low + distance / 2 + distance % 2;
        if (middle * middle <= value)
        {
            low = middle;
        }
        else
        {
            high = middle - 1;
        }
    }
    return low;
}
inline void mo_check_width(std::int32_t requested) {
#ifndef SKIP_RUNTIME_CHECKS
    if (requested < 0) throw std::invalid_argument("Mo block size");
#else
    (void)requested;
#endif
}
// 左端の往復QB/3と右端の掃引N^2/(2B)の見積りを基に、実測で係数2を選んだ。
inline std::int32_t mo_static_width(std::int32_t n, std::size_t queries, std::int32_t requested) {
    mo_check_width(requested);
    if (requested > 0) return requested;
    if (n <= 0) return 1;
    // int32_tの正の長さの二乗の2倍はuint64_tに収まる。
    const auto square = static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(n);
    const auto width = mo_integer_sqrt(2 * square / std::max<std::uint64_t>(1, queries));
    return static_cast<std::int32_t>(std::clamp<std::uint64_t>(width, 1, static_cast<std::uint64_t>(n)));
}
// 伸縮(2/3)QB+N^2/(2B)と時刻UK^2/2の見積りで、時刻1回を伸縮2回分として和を最小にする。
// 導関数が0以上になる最小のBを二分探索する。比較の丸め誤差は幅の選択だけに影響する。
inline std::int32_t mo_timed_width(std::int32_t n, std::size_t queries, std::size_t updates, std::int32_t requested) {
    mo_check_width(requested);
    if (requested > 0) return requested;
    if (n <= 0) return 1;
    const double count = static_cast<double>(std::max<std::size_t>(1, queries)), square = static_cast<double>(n) * static_cast<double>(n);
    const double time_cost = 12.0 * static_cast<double>(updates) * square;
    std::int32_t low = 1, high = n;
    while (low < high) {
        const auto middle = low + (high - low) / 2;
        const auto width = static_cast<double>(middle);
        if (4.0 * count * width * width * width >= 3.0 * square * width + time_cost) high = middle; else low = middle + 1;
    }
    return low;
}
inline void mo_check_range(std::int32_t n, std::int32_t left, std::int32_t right) {
#ifndef SKIP_RUNTIME_CHECKS
    if (left < 0 || left > right || right > n) throw std::out_of_range("Mo range");
#else
    (void)n; (void)left; (void)right;
#endif
}

// 単調な区間が二つまでなら、降順の部分を反転して併合できる。
// ID で照会を区別するので、降順の区間に同値の鍵はない。
template <class Key, class Compare = std::less<>>
inline bool mo_sort_runs(std::vector<Key> &keys, Compare less = {})
{
    const auto last = keys.end();
    const auto run = [&](auto first)
    {
        const auto stop = std::is_sorted_until(first, last, less);
        if (stop != last && stop == first + 1)
        {
            const auto greater = [&](Key a, Key b)
            {
                return less(b, a);
            };
            return std::pair{std::is_sorted_until(stop, last, greater), true};
        }
        return std::pair{stop, false};
    };
    const auto [mid, reverse_first] = run(keys.begin());
    const auto [end, reverse_second] = run(mid);
    if (end != last)
    {
        // 整列にかかる比較回数の目安 t × bit_width(t) が全体の件数以下なら末尾だけ整列する。
        const auto tail = static_cast<std::size_t>(last - mid);
        if (tail > keys.size() / static_cast<std::size_t>(std::bit_width(tail)))
        {
            return false;
        }
        std::sort(mid, last, less);
    }
    else if (reverse_second)
    {
        std::reverse(mid, last);
    }
    if (reverse_first)
    {
        std::reverse(keys.begin(), mid);
    }
    if (mid != last)
    {
        std::inplace_merge(keys.begin(), mid, last, less);
    }
    return true;
}

// 照会は最初から ID 順なので、安定な整列では ID の桁を処理しなくてよい。
// skip は ID と、各ブロック内で一定のため比較を省ける下位桁の合計ビット数。
inline void mo_sort_keys(std::vector<std::uint64_t> &keys, unsigned skip)
{
    if (mo_sort_runs(keys))
    {
        return;
    }
    if (keys.size() < 128)
    {
        std::sort(keys.begin(), keys.end());
        return;
    }
    // 共通の上位桁を除く。未整列のときは、下位 skip ビットを除いても異なる桁が残る。
    std::uint64_t varying = 0;
    for (const auto key : keys)
    {
        varying |= key ^ keys.front();
    }
    const auto high = static_cast<unsigned>(std::bit_width(varying));
    // 1 桁の書き込み先を 512 個以内、照会が少なければ照会数の 2 倍以内に抑える。
    const auto widest = std::min(static_cast<unsigned>(std::bit_width(keys.size())), 9u);
    const unsigned span = high - skip;
    const unsigned passes = (span + widest - 1) / widest;
    const unsigned digit = (span + passes - 1) / passes;
    const std::size_t buckets = std::size_t{1} << digit;
    const auto mask = buckets - 1;
    const auto bucket = [mask](std::uint64_t key, unsigned shift)
    {
        return static_cast<std::size_t>(key >> shift) & mask;
    };
    std::vector<std::uint64_t> buffer(keys.size());
    // 2～4 桁なら一度の走査で全桁の度数を集める。5 桁以上では 1 桁分の表を使い回す。
    const bool together = 2 <= passes && passes <= 4;
    std::vector<std::size_t> freqs(together ? buckets * passes : buckets);
    if (together)
    {
        for (const auto key : keys)
        {
            ++freqs[bucket(key, skip)];
            ++freqs[buckets + bucket(key, skip + digit)];
            if (passes >= 3)
            {
                ++freqs[2 * buckets + bucket(key, skip + 2 * digit)];
            }
            if (passes == 4)
            {
                ++freqs[3 * buckets + bucket(key, skip + 3 * digit)];
            }
        }
    }
    for (unsigned pass = 0; pass < passes; ++pass)
    {
        const unsigned shift = skip + pass * digit;
        std::span start(freqs.data() + (together ? buckets * pass : 0), buckets);
        if (!together)
        {
            if (pass != 0)
            {
                std::fill(start.begin(), start.end(), std::size_t{0});
            }
            for (const auto key : keys)
            {
                ++start[bucket(key, shift)];
            }
        }
        if (start[bucket(keys.front(), shift)] == keys.size())
        {
            continue;
        }
        std::size_t sum = 0;
        for (auto &count : start)
        {
            const auto value = count;
            count = sum;
            sum += value;
        }
        for (const auto key : keys)
        {
            buffer[start[bucket(key, shift)]++] = key;
        }
        keys.swap(buffer);
    }
}

// 鍵と ID が同じ型なら、整列した配列の下位ビットだけを残して返す。
template <class Key>
inline std::vector<std::size_t> mo_ids(std::vector<Key> keys, unsigned id_bits, unsigned skip)
{
    mo_sort_keys(keys, skip);
    const auto id_mask = (Key{1} << id_bits) - 1;
    if constexpr (std::is_same_v<Key, std::size_t>)
    {
        for (auto &key : keys)
        {
            key &= id_mask;
        }
        return keys;
    }
    else
    {
        std::vector<std::size_t> ids;
        ids.reserve(keys.size());
        for (auto key : keys)
        {
            ids.push_back(static_cast<std::size_t>(key & id_mask));
        }
        return ids;
    }
}

// 比較に必要な情報と ID が 64 ビットに収まらない場合も、ID の配列だけを並べ替える。
template <class Compare>
inline std::vector<std::size_t> mo_compare_ids(std::size_t count, Compare less)
{
    std::vector<std::size_t> ids(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        ids[i] = i;
    }
    if (!mo_sort_runs(ids, less))
    {
        std::sort(ids.begin(), ids.end(), less);
    }
    return ids;
}
}
#endif

#ifndef SIRKIT_MO_DEFINED
#define SIRKIT_MO_DEFINED
class Mo {
public:
    struct Query { std::int32_t left, right; bool operator==(const Query&) const = default; };
    struct Window { std::int32_t left, right; bool operator==(const Window&) const = default; };
private:
    std::int32_t length_ = 0;
    std::vector<Query> queries_;
    // 左端のブロック番号、右端、ID の順。蛇行するときだけ奇数ブロックの右端を降順にする。
    std::vector<std::size_t> sorted_ids(std::int32_t width, bool snake) const
    {
        const auto count = queries_.size();
        if (count == 0)
        {
            return {};
        }
        const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::MoBlock block_of(static_cast<std::uint32_t>(width));
        const auto block_bits = static_cast<unsigned>(std::bit_width(block_of(length_)));
        const auto right_bits = static_cast<unsigned>(std::bit_width(static_cast<std::uint32_t>(length_)));
        const auto id_bits = static_cast<unsigned>(std::bit_width(count - 1));
        if (block_bits + right_bits + id_bits <= 64)
        {
            const auto right_max = (std::uint64_t{1} << right_bits) - 1;
            std::vector<std::uint64_t> keys(count);
            std::uint32_t changing_right = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto block = block_of(queries_[i].left);
                const auto right = static_cast<std::uint64_t>(queries_[i].right);
                changing_right |= static_cast<std::uint32_t>(queries_[i].right ^ queries_[0].right);
                keys[i] = (((block << right_bits) | (snake && (block & 1) ? right_max - right : right)) << id_bits) | i;
            }
            // 右端がすべて同じなら、反転した桁もブロック内では一定。
            const auto skip = changing_right ? id_bits : id_bits + right_bits;
            return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_ids(std::move(keys), id_bits, skip);
        }
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_compare_ids(count, [&](std::size_t a, std::size_t b)
                                                {
                                                    const auto ab = block_of(queries_[a].left), bb = block_of(queries_[b].left);
                                                    if (ab != bb)
                                                    {
                                                        return ab < bb;
                                                    }
                                                    const auto ar = queries_[a].right, br = queries_[b].right;
                                                    if (ar != br)
                                                    {
                                                        return snake && (ab & 1) ? ar > br : ar < br;
                                                    }
                                                    return a < b;
                                                });
    }
    std::vector</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::MoOrderEntry> ordered_entries(std::int32_t width, bool snake) const
    {
        const auto ids = sorted_ids(width, snake);
        std::vector</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::MoOrderEntry> result;
        result.reserve(ids.size());
        for (const auto id : ids)
        {
            result.push_back({id, queries_[id].left, queries_[id].right});
        }
        return result;
    }

public:
    explicit Mo(std::int32_t n = 0) : length_(n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("Mo length");
#endif
    }
    Mo(const Mo&) = default;
    Mo& operator=(const Mo& other) { if (this != &other) { Mo copy(other); swap(copy); } return *this; }
    Mo(Mo&& other) noexcept { swap(other); }
    Mo& operator=(Mo&& other) noexcept { if (this != &other) { clear(); swap(other); } return *this; }
    void swap(Mo& other) noexcept { std::swap(length_, other.length_); queries_.swap(other.queries_); }
    friend void swap(Mo& a, Mo& b) noexcept { a.swap(b); }
    std::int32_t length() const noexcept { return length_; }
    std::size_t query_count() const noexcept { return queries_.size(); }
    bool empty() const noexcept { return queries_.empty(); }
    std::span<const Query> queries() const noexcept { return queries_; }
    Query query(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= queries_.size()) throw std::out_of_range("Mo query ID");
#endif
        return queries_[id];
    }
    std::size_t add_query(std::int32_t left, std::int32_t right) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_check_range(length_, left, right); const auto id = queries_.size(); queries_.push_back({left, right}); return id;
    }
    std::int32_t block_size(std::int32_t requested = 0) const { return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_static_width(length_, queries_.size(), requested); }
    std::vector<std::size_t> order(std::int32_t requested = 0) const {
        return sorted_ids(block_size(requested), true);
    }
    template<class AddLeft, class AddRight, class EraseLeft, class EraseRight, class Answer>
    Window run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left, EraseRight&& erase_right, Answer&& answer, std::int32_t requested = 0) const {
        const auto entries = ordered_entries(block_size(requested), true); if (entries.empty()) return {0, 0};
        auto left = entries.front().left, right = left;
        // callbackの書き込みと別名にならないよう、要求は値で読む。
        for (const auto entry : entries) {
            // 広げる側を先に動かす。各端点の移動範囲は移動前の両端と次の照会だけで決まる。
            for (auto i = left; i > entry.left;)
            {
                std::invoke(add_left, --i);
            }
            for (auto i = right; i < entry.right; ++i)
            {
                std::invoke(add_right, i);
            }
            for (auto i = left; i < entry.left; ++i)
            {
                std::invoke(erase_left, i);
            }
            for (auto i = right; i > entry.right;)
            {
                std::invoke(erase_right, --i);
            }
            left = entry.left;
            right = entry.right;
            std::invoke(answer, entry.id);
        }
        return {left, right};
    }
    template<class Add, class Erase, class Answer>
    Window run(Add&& add, Erase&& erase, Answer&& answer, std::int32_t requested = 0) const { return run(add, add, erase, erase, answer, requested); }
    template<class AddLeft, class AddRight, class Snapshot, class Rollback, class Reset, class Answer>
    requires std::is_invocable_v<Answer&, std::size_t>
    void run_rollback(AddLeft&& add_left, AddRight&& add_right, Snapshot&& snapshot, Rollback&& rollback, Reset&& reset, Answer&& answer, std::int32_t requested = 0) const {
        const auto width = block_size(requested); const auto entries = ordered_entries(width, false);
        for (std::size_t i = 0; i < entries.size();) {
            // 右端の昇順なので、同じブロック内に収まる照会を空の集計から先に処理できる。
            const auto block = entries[i].left / width;
            // 左端が length_ の空区間もある。ブロックの所属判定には切り詰める前の境界を使う。
            const auto next = (std::int64_t{block} + 1) * width;
            const auto end = static_cast<std::int32_t>(std::min<std::int64_t>(length_, next));
            auto right = end;
            for (; i < entries.size() && entries[i].left < next && entries[i].right <= end; ++i)
            {
                const auto entry = entries[i];
                std::invoke(snapshot);
                for (auto index = entry.left; index < entry.right; ++index)
                {
                    std::invoke(add_right, index);
                }
                std::invoke(answer, entry.id);
                std::invoke(rollback);
            }
            for (; i < entries.size() && entries[i].left < next; ++i)
            {
                const auto entry = entries[i];
                for (auto j = right; j < entry.right; ++j)
                {
                    std::invoke(add_right, j);
                }
                right = entry.right;
                std::invoke(snapshot);
                for (auto index = end; index > entry.left;)
                {
                    std::invoke(add_left, --index);
                }
                std::invoke(answer, entry.id);
                std::invoke(rollback);
            }
            if (right > end) std::invoke(reset);
        }
    }
    template<class Add, class Snapshot, class Rollback, class Reset, class Answer>
    void run_rollback(Add&& add, Snapshot&& snapshot, Rollback&& rollback, Reset&& reset, Answer&& answer, std::int32_t requested = 0) const {
        run_rollback(add, add, snapshot, rollback, reset, answer, requested);
    }
    void reserve_queries(std::size_t capacity) { queries_.reserve(capacity); }
    void clear_requests() noexcept { queries_.clear(); }
    void reset(std::int32_t n = 0) { Mo next(n); swap(next); }
    void clear() noexcept { queries_.clear(); length_ = 0; }
};
#endif

#ifndef SIRKIT_MO_WITH_UPDATES_DEFINED
#define SIRKIT_MO_WITH_UPDATES_DEFINED
class MoWithUpdates {
public:
    struct Query { std::int32_t left, right; std::size_t time; bool operator==(const Query&) const = default; };
    struct State { std::int32_t left, right; std::size_t time; bool operator==(const State&) const = default; };
private:
    std::int32_t length_ = 0;
    std::vector<Query> queries_;
    std::vector<std::int32_t> updates_;
    // 左端のブロック番号が奇数なら右端のブロックを逆順にする。
    // 左右の番号の和が奇数なら時刻を逆順にする。同じ時刻なら ID 順。
    std::vector<std::size_t> sorted_ids(std::int32_t width) const
    {
        const auto count = queries_.size();
        if (count == 0)
        {
            return {};
        }
        const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::MoBlock block_of(static_cast<std::uint32_t>(width));
        const auto block_bits = static_cast<unsigned>(std::bit_width(block_of(length_)));
        const auto time_bits = static_cast<unsigned>(std::bit_width(updates_.size()));
        const auto id_bits = static_cast<unsigned>(std::bit_width(count - 1));
        if (2 * block_bits + time_bits + id_bits <= 64)
        {
            const auto block_max = (std::uint64_t{1} << block_bits) - 1, time_max = (std::uint64_t{1} << time_bits) - 1;
            std::vector<std::uint64_t> keys(count);
            std::size_t changing_time = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto &q = queries_[i];
                const auto left_block = block_of(q.left);
                const auto right_block = block_of(q.right);
                const auto time = static_cast<std::uint64_t>(q.time);
                changing_time |= q.time ^ queries_[0].time;
                const auto right_key = (left_block & 1) ? block_max - right_block : right_block;
                const auto time_key = ((left_block ^ right_block) & 1) ? time_max - time : time;
                keys[i] = (((((left_block << block_bits) | right_key) << time_bits) | time_key) << id_bits) | i;
            }
            // 同じ時刻への照会だけなら、左右のブロックで順序が決まる。
            const auto skip = changing_time ? id_bits : id_bits + time_bits;
            return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_ids(std::move(keys), id_bits, skip);
        }
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_compare_ids(count, [&](std::size_t a, std::size_t b)
                                                {
                                                    const auto &x = queries_[a];
                                                    const auto &y = queries_[b];
                                                    const auto xl = block_of(x.left), yl = block_of(y.left);
                                                    if (xl != yl)
                                                    {
                                                        return xl < yl;
                                                    }
                                                    const auto xr = block_of(x.right), yr = block_of(y.right);
                                                    if (xr != yr)
                                                    {
                                                        return (xl & 1) ? xr > yr : xr < yr;
                                                    }
                                                    if (x.time != y.time)
                                                    {
                                                        return ((xl ^ xr) & 1) ? x.time > y.time : x.time < y.time;
                                                    }
                                                    return a < b;
                                                });
    }
    std::vector</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TimedMoOrderEntry> ordered_entries(std::int32_t width) const
    {
        const auto ids = sorted_ids(width);
        std::vector</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TimedMoOrderEntry> result;
        result.reserve(ids.size());
        for (const auto id : ids)
        {
            const auto &q = queries_[id];
            result.push_back({id, q.time, q.left, q.right});
        }
        return result;
    }

public:
    explicit MoWithUpdates(std::int32_t n = 0) : length_(n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("Mo length");
#endif
    }
    MoWithUpdates(const MoWithUpdates&) = default;
    MoWithUpdates& operator=(const MoWithUpdates& other) { if (this != &other) { MoWithUpdates copy(other); swap(copy); } return *this; }
    MoWithUpdates(MoWithUpdates&& other) noexcept { swap(other); }
    MoWithUpdates& operator=(MoWithUpdates&& other) noexcept { if (this != &other) { clear(); swap(other); } return *this; }
    void swap(MoWithUpdates& other) noexcept { std::swap(length_, other.length_); queries_.swap(other.queries_); updates_.swap(other.updates_); }
    friend void swap(MoWithUpdates& a, MoWithUpdates& b) noexcept { a.swap(b); }
    std::int32_t length() const noexcept { return length_; }
    std::size_t query_count() const noexcept { return queries_.size(); }
    std::size_t update_count() const noexcept { return updates_.size(); }
    bool empty() const noexcept { return queries_.empty(); }
    std::span<const Query> queries() const noexcept { return queries_; }
    std::span<const std::int32_t> updates() const noexcept { return updates_; }
    Query query(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= queries_.size()) throw std::out_of_range("Mo query ID");
#endif
        return queries_[id];
    }
    std::int32_t update_position(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= updates_.size()) throw std::out_of_range("Mo update ID");
#endif
        return updates_[id];
    }
    std::size_t add_update(std::int32_t position) {
#ifndef SKIP_RUNTIME_CHECKS
        if (position < 0 || position >= length_) throw std::out_of_range("Mo update position");
#endif
        const auto id = updates_.size(); updates_.push_back(position); return id;
    }
    std::size_t add_query(std::int32_t left, std::int32_t right) { return add_query(left, right, updates_.size()); }
    std::size_t add_query(std::int32_t left, std::int32_t right, std::size_t time) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_check_range(length_, left, right);
#ifndef SKIP_RUNTIME_CHECKS
        if (time > updates_.size()) throw std::out_of_range("Mo query time");
#endif
        const auto id = queries_.size(); queries_.push_back({left, right, time}); return id;
    }
    std::int32_t block_size(std::int32_t requested = 0) const { return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::mo_timed_width(length_, queries_.size(), updates_.size(), requested); }
    std::vector<std::size_t> order(std::int32_t requested = 0) const {
        return sorted_ids(block_size(requested));
    }
    template<class AddLeft, class AddRight, class EraseLeft, class EraseRight, class Apply, class Undo, class Answer>
    State run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left, EraseRight&& erase_right,
              Apply&& apply, Undo&& undo, Answer&& answer, std::int32_t requested = 0) const {
        const auto entries = ordered_entries(block_size(requested)); if (entries.empty()) return {0, 0, 0};
        auto left = entries.front().left, right = left; std::size_t time = 0;
        // callbackの書き込みと別名にならないよう、要求は値で読む。
        for (const auto entry : entries) {
            if (time < entry.time)
            {
                do
                {
                    std::invoke(apply, time, left, right);
                    ++time;
                } while (time < entry.time);
            }
            else
            {
                while (time > entry.time)
                {
                    std::invoke(undo, --time, left, right);
                }
            }
            for (auto i = left; i > entry.left;)
            {
                std::invoke(add_left, --i);
            }
            for (auto i = right; i < entry.right; ++i)
            {
                std::invoke(add_right, i);
            }
            for (auto i = left; i < entry.left; ++i)
            {
                std::invoke(erase_left, i);
            }
            for (auto i = right; i > entry.right;)
            {
                std::invoke(erase_right, --i);
            }
            left = entry.left;
            right = entry.right;
            std::invoke(answer, entry.id);
        }
        return {left, right, time};
    }
    template<class Add, class Erase, class Apply, class Undo, class Answer>
    State run(Add&& add, Erase&& erase, Apply&& apply, Undo&& undo, Answer&& answer, std::int32_t requested = 0) const { return run(add, add, erase, erase, apply, undo, answer, requested); }
    void reserve_queries(std::size_t capacity) { queries_.reserve(capacity); }
    void reserve_updates(std::size_t capacity) { updates_.reserve(capacity); }
    void clear_requests() noexcept { queries_.clear(); updates_.clear(); }
    void reset(std::int32_t n = 0) { MoWithUpdates next(n); swap(next); }
    void clear() noexcept { clear_requests(); length_ = 0; }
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

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
struct Change {std::int32_t position,before,after;};
int main(){
    std::int32_t n{},q{};verify_in>>n>>q;
    std::vector<std::int32_t>values(static_cast<std::size_t>(n));for(auto&v:values)verify_in>>v;
    auto latest=values,keys=values;std::vector<Change>changes;std::vector<std::int32_t>targets;MoWithUpdates mo(n);
    for(std::int32_t i=0;i<q;++i){
        int type{};verify_in>>type;
        if(type==0){std::int32_t position{},value{};verify_in>>position>>value;changes.push_back({position,latest[static_cast<std::size_t>(position)],value});latest[static_cast<std::size_t>(position)]=value;keys.push_back(value);mo.add_update(position);}
        else{std::int32_t l{},r{},value{};verify_in>>l>>r>>value;mo.add_query(l,r);targets.push_back(value);keys.push_back(value);}
    }
    std::sort(keys.begin(),keys.end());keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
    auto compress=[&](std::int32_t value){return static_cast<std::int32_t>(std::lower_bound(keys.begin(),keys.end(),value)-keys.begin());};
    for(auto&v:values)v=compress(v);
    for(auto&c:changes){c.before=compress(c.before);c.after=compress(c.after);}
    for(auto&v:targets)v=compress(v);
    std::vector<std::int32_t>frequency(keys.size()),answers(mo.query_count());
    auto add=[&](std::int32_t i){++frequency[static_cast<std::size_t>(values[static_cast<std::size_t>(i)])];};
    auto erase=[&](std::int32_t i){--frequency[static_cast<std::size_t>(values[static_cast<std::size_t>(i)])];};
    auto assign=[&](std::size_t id,std::int32_t l,std::int32_t r,bool forward){const auto&c=changes[id];const bool active=l<=c.position&&c.position<r;if(active)erase(c.position);values[static_cast<std::size_t>(c.position)]=forward?c.after:c.before;if(active)add(c.position);};
    mo.run(add,erase,
           [&](std::size_t id,std::int32_t l,std::int32_t r){assign(id,l,r,true);},
           [&](std::size_t id,std::int32_t l,std::int32_t r){assign(id,l,r,false);},
           [&](std::size_t id){answers[id]=frequency[static_cast<std::size_t>(targets[id])];});
    for(const auto answer:answers)verify_out<<answer<<'\n';
}
