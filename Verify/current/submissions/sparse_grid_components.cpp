#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 5591ab9e1d8cee27e5baa3dd9224bd45ffdfc7f1dc51b84a766c4f9555665b34
// Verify: https://atcoder.jp/contests/abc413/tasks/abc413_g
// Submission: https://atcoder.jp/contests/abc413/submissions/81728811

// Library: Graph/Sparse_Grid_Components.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（空きマスを長方形に分ける方法）: https://atcoder.jp/contests/abc413/editorial/13411
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/sparse_grid_components.md
//
// API一覧
// SparseGridComponents(height,width,obstacles={},diagonal=false): 障害物を除いた格子の連結成分を求める。
// 各辺は0以上のint。障害物はCell{row,column}の列。座標は0始まり。重複可。既定は上下左右、trueで斜めもつなぐ。
// height(), width(), component_count(): 高さ、幅、空きマスの連結成分数。各O(1)。
// component(r,c): 行優先で最初に現れる順の0始まりの成分番号。障害物なら-1。
// same(r,c,s,t): 2マスが空いていて同じ成分か。いずれもO(log(k+2))時間。
// component_size(id): 成分idに属するマス数をstd::int64_tで返す。O(1)。
// 障害物の入力数kは(INT_MAX-1)/3以下。構築はO((k+1)α(k+1))時間、O(k+1)領域。αは逆アッカーマン関数。
// 最初から空の盤面も可。コピーは独立し、ムーブ元は縦横0に戻る。
//
// [同梱の基数ソート]
// [再利用作業領域]
// RadixSortWorkspace<T>(): boolを除く8/16/32/64bit整数用の再利用作業領域。
// sort(values): 符号付きも全域で安定昇順ソート。B=sizeof(T)としてO(Bn)、追加領域O(n)。
// sort(values,maximum): 同じ処理。全要素<=maximumが前提で、通常処理中に検査する。
// reserve(n): n要素分の作業領域を予約。capacity(): 現在の予約要素数。
// release(): 作業領域を解放する。sortはvaluesの容量・要素の保管先を変えない。
//
// [値の整列]
// RadixSort(values): 符号付きも全域で安定昇順ソート、O(sizeof(T)*n)時間・O(n)追加領域。
// RadixSort(values,maximum): 同じ処理。全要素<=maximumが前提（負の値・負のmaximumも可）。
// valuesの容量・要素の保管先は不変。型Tはboolを除く8/16/32/64bit整数。
//
// [添字の整列]
// RadixSortOrder(values): 昇順の元添字列を返す。同値は元の順、入力不変。
// boolを除く8/16/32/64bit整数。O(sizeof(T)*n)時間・O(n)追加領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIX_SORT_DETAIL_DEFINED
#define SIRKIT_RADIX_SORT_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template <class T>
concept RadixInteger = std::integral<T> && !std::same_as<T, bool> &&
    !std::is_const_v<T> && !std::is_volatile_v<T> &&
    (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8) &&
    std::numeric_limits<std::make_unsigned_t<T>>::digits == sizeof(T) * 8;

template <RadixInteger T> struct RadixSortDetail {
    using Unsigned = std::make_unsigned_t<T>;
    static constexpr std::size_t bytes = sizeof(T);
    static constexpr std::size_t small_limit = 64;
    using Histogram = std::array<std::array<std::size_t, 256>, bytes>;

    static Unsigned key(T value) noexcept {
        Unsigned result = static_cast<Unsigned>(value);
        if constexpr (std::is_signed_v<T>) result ^= Unsigned{1} << (bytes * 8 - 1);
        return result;
    }
    template <bool HasMaximum> static void check(T value, [[maybe_unused]] T maximum) {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (HasMaximum) {
            if (value > maximum) throw std::out_of_range("RadixSort: value exceeds maximum");
        }
#else
        (void)value;
#endif
    }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
    // 順序と変動ビットを4要素ずつ求め、端数は標準の整数演算で処理する。
    template <bool HasMaximum>
    [[gnu::target("avx2")]]
    static Unsigned scan_avx2(const std::vector<T>& values, T maximum, bool& ordered, bool& reversed) {
        const auto first = std::bit_cast<std::int64_t>(values.front());
        const __m256i first_vector = _mm256_set1_epi64x(first);
        const __m256i sign = _mm256_set1_epi64x(std::numeric_limits<std::int64_t>::min());
        __m256i differences = _mm256_setzero_si256();
        __m256i greater = _mm256_setzero_si256(), less = _mm256_setzero_si256();
#ifndef SKIP_RUNTIME_CHECKS
        __m256i too_large = _mm256_setzero_si256();
        __m256i maximum_vector = _mm256_set1_epi64x(std::bit_cast<std::int64_t>(maximum));
        if constexpr (std::is_unsigned_v<T>) maximum_vector = _mm256_xor_si256(maximum_vector, sign);
#else
        (void)maximum;
#endif
        check<HasMaximum>(values.front(), maximum);
        std::size_t i = 1;
        for (; i + 4 <= values.size(); i += 4) {
            __m256i current = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values.data() + i));
            __m256i previous = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values.data() + i - 1));
            differences = _mm256_or_si256(differences, _mm256_xor_si256(current, first_vector));
            if constexpr (std::is_unsigned_v<T>) {
                current = _mm256_xor_si256(current, sign);
                previous = _mm256_xor_si256(previous, sign);
            }
            greater = _mm256_or_si256(greater, _mm256_cmpgt_epi64(previous, current));
            less = _mm256_or_si256(less, _mm256_cmpgt_epi64(current, previous));
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr (HasMaximum)
                too_large = _mm256_or_si256(too_large, _mm256_cmpgt_epi64(current, maximum_vector));
#endif
        }
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (HasMaximum)
            if (!_mm256_testz_si256(too_large, too_large))
                throw std::out_of_range("RadixSort: value exceeds maximum");
#endif
        ordered = _mm256_testz_si256(greater, greater);
        reversed = _mm256_testz_si256(less, less);
        std::array<std::uint64_t, 4> lanes;
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(lanes.data()), differences);
        Unsigned different = lanes[0] | lanes[1] | lanes[2] | lanes[3];
        for (; i < values.size(); ++i) {
            check<HasMaximum>(values[i], maximum);
            ordered &= values[i - 1] <= values[i];
            reversed &= values[i - 1] >= values[i];
            different |= key(values[i]) ^ key(values.front());
        }
        return different;
    }
    static bool supports_avx2() noexcept {
        // コンパイラが初期化したCPU情報を参照する。
        return __builtin_cpu_supports("avx2");
    }
#endif
    template <bool HasMaximum>
    static Unsigned histogram(const std::vector<T>& values, Histogram& counts, T maximum, bool& ordered, bool& reversed) {
        if constexpr (bytes < 8) {
            counts = {};
            const Unsigned first = key(values.front());
            Unsigned different = 0;
            T previous = values.front();
            ordered = reversed = true;
            for (T value : values) {
                check<HasMaximum>(value, maximum);
                ordered &= previous <= value;
                reversed &= previous >= value;
                previous = value;
                Unsigned encoded = key(value);
                different |= encoded ^ first;
#if defined(__GNUC__) && !defined(__clang__)
                if constexpr (bytes == 4) {
                    ++counts[0][encoded & Unsigned{255}];
                    ++counts[1][(encoded >> 8) & Unsigned{255}];
                    ++counts[2][(encoded >> 16) & Unsigned{255}];
                    ++counts[3][(encoded >> 24) & Unsigned{255}];
                } else
#endif
                {
                    for (std::size_t byte = 0; byte < bytes; ++byte) {
                        ++counts[byte][encoded & Unsigned{255}];
                        if constexpr (bytes > 1) encoded >>= 8;
                    }
                }
            }
            return different;
        } else {
            const Unsigned first = key(values.front());
            Unsigned different = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
            if (values.size() >= 128 && supports_avx2())
                different = scan_avx2<HasMaximum>(values, maximum, ordered, reversed);
            else
#endif
            {
                T previous = values.front();
                ordered = reversed = true;
                for (T value : values) {
                    check<HasMaximum>(value, maximum);
                    ordered &= previous <= value;
                    reversed &= previous >= value;
                    previous = value;
                    different |= key(value) ^ first;
                }
            }
            // 整列済みなら集計しない。散布する上位バイト数は差分から決める。
            if (ordered || reversed) return different;
            counts = {};
            if constexpr (bytes > 4) {
                const std::size_t active = (std::bit_width(different) + 7) / 8;
                if (active <= 4) {
                    for (T value : values) {
                        const Unsigned encoded = key(value);
                        ++counts[0][encoded & Unsigned{255}];
                        if (active > 1) ++counts[1][(encoded >> 8) & Unsigned{255}];
                        if (active > 2) ++counts[2][(encoded >> 16) & Unsigned{255}];
                        if (active > 3) ++counts[3][(encoded >> 24) & Unsigned{255}];
                    }
                    return different;
                }
            }
            for (T value : values) {
                Unsigned encoded = key(value);
                for (std::size_t byte = 0; byte < bytes; ++byte) {
                    ++counts[byte][encoded & Unsigned{255}];
                    if constexpr (bytes > 1) encoded >>= 8;
                }
            }
            return different;
        }
    }
    static void prefix(std::array<std::size_t, 256>& counts) noexcept {
        std::size_t offset = 0;
        for (auto& count : counts) {
            const auto current = count;
            count = offset;
            offset += current;
        }
    }
    template <bool HasMaximum>
    static void sort(std::vector<T>& values, std::vector<T>& buffer, T maximum) {
        const std::size_t n = values.size();
        if (n <= small_limit) {
            if (n) check<HasMaximum>(values[0], maximum);
            for (std::size_t i = 1; i < n; ++i) {
                const T value = values[i];
                check<HasMaximum>(value, maximum);
                std::size_t j = i;
                for (; j && value < values[j - 1]; --j) values[j] = values[j - 1];
                values[j] = value;
            }
            return;
        }
        Histogram counts;
        bool ordered, reversed;
        const Unsigned different = histogram<HasMaximum>(values, counts, maximum, ordered, reversed);
        if (ordered) return;
        if (reversed) {
            std::reverse(values.begin(), values.end());
            return;
        }
        buffer.resize(n);
        T* source = values.data();
        T* destination = buffer.data();
        for (std::size_t byte = 0; byte < bytes; ++byte) {
            const std::size_t shift = byte * 8;
            if (((different >> shift) & Unsigned{255}) == 0) continue;
            auto& offsets = counts[byte];
            prefix(offsets);
            for (std::size_t i = 0; i < n; ++i) {
                const T value = source[i];
                const auto bucket = static_cast<std::size_t>((key(value) >> shift) & Unsigned{255});
                destination[offsets[bucket]++] = value;
            }
            std::swap(source, destination);
        }
        if (source != values.data()) std::copy_n(source, n, values.data());
    }
};
} // namespace reinsirk::detail
#endif

#ifndef SIRKIT_RADIX_SORT_WORKSPACE_DEFINED
#define SIRKIT_RADIX_SORT_WORKSPACE_DEFINED
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> class RadixSortWorkspace {
    std::vector<T> buffer_;
public:
    void sort(std::vector<T>& values) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>::template sort<false>(values, buffer_, T{});
    }
    void sort(std::vector<T>& values, T maximum) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>::template sort<true>(values, buffer_, maximum);
    }
    void reserve(std::size_t count) { buffer_.reserve(count); }
    std::size_t capacity() const noexcept { return buffer_.capacity(); }
    void release() noexcept { std::vector<T>().swap(buffer_); }
};
#endif

#ifndef SIRKIT_RADIX_SORT_DEFINED
#define SIRKIT_RADIX_SORT_DEFINED
// 小配列は確保せず挿入ソート。整列済みは変更せず、一定のbyteは散布を省く。
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> void RadixSort(std::vector<T>& values) {
    RadixSortWorkspace<T> workspace;
    workspace.sort(values);
}
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> void RadixSort(std::vector<T>& values, T maximum) {
    RadixSortWorkspace<T> workspace;
    workspace.sort(values, maximum);
}
#endif

#ifndef SIRKIT_RADIX_SORT_ORDER_DEFINED
#define SIRKIT_RADIX_SORT_ORDER_DEFINED
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> std::vector<std::size_t> RadixSortOrder(const std::vector<T>& values) {
    using Detail = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>;
    using Unsigned = typename Detail::Unsigned;
    const std::size_t n = values.size();
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t{0});
    if (n <= Detail::small_limit) {
        for (std::size_t i = 1; i < n; ++i) {
            const std::size_t index = order[i];
            std::size_t j = i;
            for (; j && values[index] < values[order[j - 1]]; --j) order[j] = order[j - 1];
            order[j] = index;
        }
        return order;
    }
    typename Detail::Histogram counts;
    bool ordered, reversed;
    const Unsigned different = Detail::template histogram<false>(values, counts, T{}, ordered, reversed);
    if (ordered) return order;
    if (reversed) {
        // 同じ値の区間内は元の添字順を保つ。
        std::size_t output = 0, end = n;
        while (end) {
            std::size_t begin = end - 1;
            while (begin && values[begin - 1] == values[end - 1]) --begin;
            for (std::size_t i = begin; i < end; ++i) order[output++] = i;
            end = begin;
        }
        return order;
    }
    std::vector<std::size_t> buffer(n);
    for (std::size_t byte = 0; byte < Detail::bytes; ++byte) {
        const std::size_t shift = byte * 8;
        if (((different >> shift) & Unsigned{255}) == 0) continue;
        auto& offsets = counts[byte];
        Detail::prefix(offsets);
        for (std::size_t index : order) {
            const auto bucket = static_cast<std::size_t>((Detail::key(values[index]) >> shift) & Unsigned{255});
            buffer[offsets[bucket]++] = index;
        }
        order.swap(buffer);
    }
    return order;
}
#endif

#ifndef SIRKIT_SPARSE_GRID_COMPONENTS_DEFINED
#define SIRKIT_SPARSE_GRID_COMPONENTS_DEFINED

namespace detail
{
inline void check_sparse_grid_count(std::size_t count)
{
    if (count > (std::numeric_limits<int>::max() - 1) / 3)
    {
        throw std::length_error("SparseGridComponents obstacles");
    }
}
}

class SparseGridComponents
{
public:
    struct Cell
    {
        int row;
        int column;
    };

private:
    using Area = std::int64_t;
    int height_ = 0, width_ = 0;
    // 行優先の通し番号で同じ成分（または障害物）が続く区間の右端と番号。
    std::vector<Area> ends_;
    std::vector<int> labels_;
    std::vector<Area> sizes_;

#ifndef SKIP_RUNTIME_CHECKS
    void check(int row, int column) const
    {
        if (row < 0 || row >= height_ || column < 0 || column >= width_)
        {
            throw std::out_of_range("SparseGridComponents cell");
        }
    }
#endif

    // 通し番号の上位ビットごとに、照会で調べる右端の範囲を記録する。
    std::vector<std::uint32_t> directory_;
    unsigned low_bits_ = 0;
    void prepare_index()
    {
        if (ends_.size() < 2048)
        {
            return;
        }
        const auto exponent = static_cast<unsigned>(std::min<std::size_t>(16, std::bit_width(ends_.size()) - 4));
        const auto limit = static_cast<unsigned>(std::bit_width(static_cast<std::uint64_t>(ends_.back() - 1)));
        low_bits_ = limit - exponent;
        const auto groups = std::size_t{1} << exponent;
        directory_.resize(groups + 1);
        std::size_t pos = 0;
        for (std::size_t i = 1; i < groups; ++i)
        {
            const auto key = static_cast<Area>(i) << low_bits_;
            while (pos + 1 < ends_.size() && ends_[pos] <= key)
            {
                ++pos;
            }
            directory_[i] = static_cast<std::uint32_t>(pos);
        }
        directory_.back() = static_cast<std::uint32_t>(ends_.size() - 1);
    }

    struct Run
    {
        int left, right, id;
    };
    struct Groups
    {
        std::vector<int> parent;
        int root(int v)
        {
            while (parent[v] >= 0)
            {
                const int p = parent[v];
                if (parent[p] < 0)
                {
                    return p;
                }
                parent[v] = parent[p];
                v = parent[v];
            }
            return v;
        }
        void merge(int a, int b)
        {
            a = root(a);
            b = root(b);
            if (a == b)
            {
                return;
            }
            if (parent[a] > parent[b])
            {
                std::swap(a, b);
            }
            parent[a] += parent[b];
            parent[b] = a;
        }
    };

    template <bool Diagonal>
    void build(const std::vector<std::uint64_t> &cells, unsigned shift)
    {
        const auto mask = (std::uint64_t{1} << shift) - 1;
        if (cells.empty())
        {
            sizes_.push_back(Area{height_} * width_);
            labels_.push_back(0);
            ends_.push_back(sizes_[0]);
            return;
        }
        Groups groups;
        // 空行の帯の次は、列0が塞がっているか、最初の区間が帯の番号を継ぐ。
        // その分を引くと空き区間は2k+1個以下で、障害物の区間はさらにk個以下。
        const auto k = cells.size();
        groups.parent.reserve(2 * k + 1);
        std::vector<Run> above, current;
        ends_.reserve(3 * k + 1);
        labels_.reserve(3 * k + 1);
        Area last = 0, total = 0;
        std::size_t cursor = 0;
        auto add = [&](int top, int bottom, int left, int right)
        {
            // 各帯の左から見る。接続先のうち最初の番号を引き継ぎ、ほかの番号だけ併合する。
            // 閉区間で比較するため、四近傍では右端を1つ手前に、八近傍ではそのままにする。
            constexpr int offset = Diagonal ? 0 : 1;
            while (cursor < above.size() && above[cursor].right - offset < left)
            {
                ++cursor;
            }
            int id;
            if (cursor < above.size() && above[cursor].left <= right - offset)
            {
                id = above[cursor].id;
                for (std::size_t i = cursor + 1; i < above.size() && above[i].left <= right - offset; ++i)
                {
                    groups.merge(id, above[i].id);
                }
            }
            else
            {
                id = static_cast<int>(groups.parent.size());
                groups.parent.push_back(-1);
            }
            current.push_back({left, right, id});
            const Area start = Area{top} * width_ + left;
            if (last < start)
            {
                ends_.push_back(start);
                labels_.push_back(-1);
            }
            last = Area{bottom - 1} * width_ + right;
            total += last - start;
            if (!labels_.empty() && labels_.back() == id)
            {
                ends_.back() = last;
            }
            else
            {
                ends_.push_back(last);
                labels_.push_back(id);
            }
        };
        auto finish_band = [&]
        {
            cursor = 0;
            above.swap(current);
            current.clear();
        };
        int next = 0;
        for (std::size_t i = 0; i < cells.size();)
        {
            const int row = static_cast<int>(cells[i] >> shift);
            if (next < row)
            {
                add(next, row, 0, width_);
                finish_band();
            }
            int left = 0;
            do
            {
                const int c = static_cast<int>(cells[i] & mask);
                if (left < c)
                {
                    add(row, row + 1, left, c);
                }
                left = c + 1;
                ++i;
            } while (i < cells.size() && static_cast<int>(cells[i] >> shift) == row);
            if (left < width_)
            {
                add(row, row + 1, left, width_);
            }
            // 行全体が塞がっていても直前の帯を次の行に持ち越さない。
            finish_band();
            next = row + 1;
        }
        if (next < height_)
        {
            add(next, height_, 0, width_);
            finish_band();
        }
        const Area area = Area{height_} * width_;
        if (last < area)
        {
            ends_.push_back(area);
            labels_.push_back(-1);
        }
        if (groups.parent.size() == 1)
        {
            sizes_.push_back(total);
            return;
        }
        // 根を最初に訪れた順に番号を振り直す。同じ番号が連続したら境界を消す。
        std::vector<int> ids(groups.parent.size(), -1);
        std::size_t count = 0;
        Area first = 0;
        for (std::size_t i = 0; i < labels_.size(); ++i)
        {
            int label = labels_[i];
            const Area end = ends_[i];
            if (label >= 0)
            {
                auto &id = ids[groups.root(label)];
                if (id < 0)
                {
                    id = static_cast<int>(sizes_.size());
                    sizes_.push_back(0);
                }
                label = id;
                sizes_[id] += end - first;
            }
            if (count == 0 || labels_[count - 1] != label)
            {
                labels_[count] = label;
                ++count;
            }
            ends_[count - 1] = end;
            first = end;
        }
        labels_.resize(count);
        ends_.resize(count);
    }

public:
    SparseGridComponents() = default;
    SparseGridComponents(int height, int width, const std::vector<Cell> &obstacles = {}, bool diagonal = false)
        : height_(height), width_(width)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (height < 0 || width < 0)
        {
            throw std::invalid_argument("SparseGridComponents dimensions");
        }
#endif
        detail::check_sparse_grid_count(obstacles.size());
        const auto shift = std::bit_width(static_cast<unsigned>(width));
        std::vector<std::uint64_t> cells;
        cells.reserve(obstacles.size());
        for (const auto &cell : obstacles)
        {
#ifndef SKIP_RUNTIME_CHECKS
            check(cell.row, cell.column);
#endif
            cells.push_back((static_cast<std::uint64_t>(cell.row) << shift) | static_cast<unsigned>(cell.column));
        }
        if (height == 0 || width == 0)
        {
            return;
        }
        if (!std::is_sorted(cells.begin(), cells.end()))
        {
            RadixSort(cells);
        }
        if (diagonal)
        {
            build<true>(cells, shift);
        }
        else
        {
            build<false>(cells, shift);
        }
        prepare_index();
    }
    SparseGridComponents(const SparseGridComponents &) = default;
    SparseGridComponents(SparseGridComponents &&other) noexcept
    {
        swap(other);
    }
    SparseGridComponents &operator=(SparseGridComponents other) noexcept
    {
        swap(other);
        return *this;
    }
    void swap(SparseGridComponents &other) noexcept
    {
        std::swap(height_, other.height_);
        std::swap(width_, other.width_);
        ends_.swap(other.ends_);
        labels_.swap(other.labels_);
        sizes_.swap(other.sizes_);
        directory_.swap(other.directory_);
        std::swap(low_bits_, other.low_bits_);
    }
    friend void swap(SparseGridComponents &a, SparseGridComponents &b) noexcept
    {
        a.swap(b);
    }
    int height() const noexcept
    {
        return height_;
    }
    int width() const noexcept
    {
        return width_;
    }
    int component_count() const noexcept
    {
        return static_cast<int>(sizes_.size());
    }

    int component(int row, int column) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        check(row, column);
#endif
        if (ends_.size() == 1)
        {
            return labels_[0];
        }
        const Area key = Area{row} * width_ + column;
        if (key < ends_.front())
        {
            return labels_.front();
        }
        if (key >= ends_[ends_.size() - 2])
        {
            return labels_.back();
        }
        // 最後の右端は必ずkeyより大きい。答えが入る側へ候補数を切り上げ半分ずつに絞る。
        std::size_t pos = 0, count = ends_.size();
        if (!directory_.empty())
        {
            const auto group = static_cast<std::size_t>(key >> low_bits_);
            pos = directory_[group];
            count = directory_[group + 1] + 1 - pos;
        }
        for (; count > 1; count -= count / 2)
        {
            const auto half = count / 2;
            pos += ends_[pos + half - 1] <= key ? half : 0;
        }
        return labels_[pos];
    }
    bool same(int r1, int c1, int r2, int c2) const
    {
        const int x = component(r1, c1), y = component(r2, c2);
        return x >= 0 && x == y;
    }
    std::int64_t component_size(int id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id < 0 || id >= component_count())
        {
            throw std::out_of_range("SparseGridComponents component");
        }
#endif
        return sizes_[id];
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

#include <vector>

int main()
{
    int height{}, width{}, k{};
    verify_in >> height >> width >> k;
    std::vector<SparseGridComponents::Cell> obstacles(k);
    for (auto &cell : obstacles)
    {
        verify_in >> cell.row >> cell.column;
        --cell.row;
        --cell.column;
    }
    const SparseGridComponents grid(height, width, obstacles);
    verify_out << (grid.same(0, 0, height - 1, width - 1) ? "Yes\n" : "No\n");
}
