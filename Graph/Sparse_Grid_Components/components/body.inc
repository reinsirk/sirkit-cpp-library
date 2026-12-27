#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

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
