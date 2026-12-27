#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ea67389527c1f3270e71176e2b72c0419e6ad6e3d9f8e765e81c179f6ea793cd
// Verify: https://atcoder.jp/contests/abc454/tasks/abc454_g
// Submission: https://atcoder.jp/contests/abc454/submissions/81518621

// Library: Graph/DSU_On_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dsu_on_tree.md
//
// API一覧
// DsuOnTree(parents): 頂点数 n<=INT_MAX の森を親配列から構築。頂点は0始まり、根の親は-1。
// DsuOnTree(intervals): 構築済みのSubtreeIntervalsから構築。どちらもO(n+1)時間・追加領域。
// size(): 頂点数。O(1)。
// run(add,remove,answer): add(u)で頂点を追加し、remove(u)でその頂点の分を取り消す。
// run_with_reset(add,reset,answer): 取り消しの代わりにreset()で集計全体を空にする。
//   どちらもanswer(v)ではvの部分木全体が登録済み。各頂点で1回呼び、順序は規定しない。
//   呼び出し前後は空。各コールバックがO(1)ならO(1+n log(n+1))時間、O(1)追加領域。
// 同梱のSubtreeIntervals: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subtree_intervals.md


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBTREE_INTERVALS_DEFINED
#define SIRKIT_SUBTREE_INTERVALS_DEFINED

namespace detail
{
inline int checked_subtree_interval_size(std::size_t size)
{
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("SubtreeIntervals: too many vertices");
    }
    return static_cast<int>(size);
}
}

class SubtreeIntervals
{
public:
    explicit SubtreeIntervals(std::span<const int> parents)
        : data_(std::make_shared<const Data>(parents))
    {
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(order().size());
    }

    [[nodiscard]] std::span<const int> order() const noexcept
    {
        return data_ ? std::span<const int>(data_->order) : std::span<const int>{};
    }

    [[nodiscard]] int index(int vertex) const
    {
        CheckIndex(vertex);
        return data_->first[vertex];
    }

    [[nodiscard]] std::pair<int, int> range(int vertex) const
    {
        const auto start = index(vertex);
        return {start, start + data_->count[vertex]};
    }

    [[nodiscard]] bool contains(int ancestor, int vertex) const
    {
        const auto [left, right] = range(ancestor);
        const auto at = index(vertex);
        return left <= at && at < right;
    }

    [[nodiscard]] int vertex_at(int position) const
    {
        CheckIndex(position);
        return data_->order[position];
    }

private:
    struct Data
    {
        std::vector<int> order;
        std::vector<int> first;
        std::vector<int> count;

        explicit Data(std::span<const int> parents)
        {
            const auto n = detail::checked_subtree_interval_size(parents.size());
            std::vector<int> child(n, -1), next(n, -1), work;
            work.reserve(n);
            for (int v = 0; v < n; ++v)
            {
                const int p = parents[v];
                if (p == -1)
                {
                    work.push_back(v);
                }
                else
                {
                    if (p < 0 || p >= n)
                    {
                        throw std::out_of_range("SubtreeIntervals: parent");
                    }
                    next[v] = child[p];
                    child[p] = v;
                }
            }

            first.resize(n);
            order.reserve(n);
            std::reverse(work.begin(), work.end());
            while (!work.empty())
            {
                const int v = work.back();
                work.pop_back();
                first[v] = static_cast<int>(order.size());
                order.push_back(v);
                for (int w = child[v]; w != -1; w = next[w])
                {
                    work.push_back(w);
                }
            }
            if (order.size() != parents.size())
            {
                throw std::invalid_argument("SubtreeIntervals: cycle");
            }

            count.assign(n, 1);
            for (auto current = order.rbegin(); current != order.rend(); ++current)
            {
                const int parent = parents[*current];
                if (parent != -1)
                {
                    count[parent] += count[*current];
                }
            }
        }
    };

    std::shared_ptr<const Data> data_;

    void CheckIndex([[maybe_unused]] int index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index < 0 || index >= size())
        {
            throw std::out_of_range("SubtreeIntervals: index");
        }
#endif
    }
};
#endif

#ifndef SIRKIT_DSU_ON_TREE_DEFINED
#define SIRKIT_DSU_ON_TREE_DEFINED

class DsuOnTree
{
public:
    explicit DsuOnTree(std::span<const int> parents)
    {
        const int n = detail::checked_subtree_interval_size(parents.size());
        for (int v = 0; v < n; ++v)
        {
            if (parents[v] < -1 || parents[v] >= v)
            {
                // 親が先に現れない場合は、閉路と範囲も検査する既存のDFSを使う。
                *this = DsuOnTree(SubtreeIntervals(parents));
                return;
            }
        }

        // 親が先なら、逆順に集計するだけで部分木の大きさと重い子を求められる。
        struct Subtree
        {
            int size = 1;
            int heavy = -1;
        };
        std::vector<Subtree> info(n);
        for (int v = n; v > 0;)
        {
            --v;
            const int p = parents[v];
            if (p != -1)
            {
                auto &parent = info[p];
                parent.size += info[v].size;
                if (parent.heavy == -1 || info[parent.heavy].size <= info[v].size)
                {
                    parent.heavy = v;
                }
            }
        }

        order_.resize(n);
        steps_.resize(n);
        int next_root = 0;
        for (int v = 0; v < n; ++v)
        {
            const int p = parents[v];
            const auto [count, heavy] = info[v];
            const bool keep = count < 0;
            const int length = keep ? -count : count;
            int first;
            if (p == -1)
            {
                first = next_root;
                next_root += length;
            }
            else if (keep)
            {
                first = info[p].heavy;
            }
            else
            {
                info[p].size -= length;
                first = info[p].size;
            }
            const int end = first + length;
            int light_begin = first + 1;
            if (heavy != -1)
            {
                light_begin += info[heavy].size;
                info[heavy].size = -info[heavy].size;
            }
            order_[first] = v;
            steps_[first] = {light_begin, keep ? ~end : end};
            // 配置済みの頂点では、sizeを軽い子に割り当てる区間の右端に、
            // heavyを重い子の開始位置に使う。重い子には大きさの符号で印を付ける。
            info[v] = {end, first + 1};
        }
    }

    explicit DsuOnTree(SubtreeIntervals intervals)
    {
        const auto vertices = intervals.order();
        order_.reserve(vertices.size());
        steps_.resize(vertices.size());
        // 先頭から走査手順を確定し、末尾から未処理の部分木の元の区間を積む。
        // 未処理区間は互いに素で、各区間に未登録の頂点が1つ以上あるので重ならない。
        const int n = intervals.size();
        int pending = n;
        for (int root = 0; root < n;)
        {
            const int end = intervals.range(vertices[root]).second;
            steps_[--pending] = {root, end};
            root = end;
            while (pending < n)
            {
                auto [first, last] = steps_[pending++];
                bool keep = false;
                for (;;)
                {
                    // 最大の子だけを手元に残す。候補が交代したら元の候補も軽い子になる。
                    int heavy = first + 1;
                    int largest = 0;
                    for (int i = first + 1; i < last;)
                    {
                        const int next = intervals.range(vertices[i]).second;
                        if (next - i > largest)
                        {
                            if (largest != 0)
                            {
                                steps_[--pending] = {heavy, heavy + largest};
                            }
                            heavy = i;
                            largest = next - i;
                        }
                        else
                        {
                            steps_[--pending] = {i, next};
                        }
                        i = next;
                    }
                    // 新しい順序は親、重い部分木、軽い部分木の順。重い子は終了位置を反転して印を付ける。
                    const int finish = static_cast<int>(order_.size()) + (last - first);
                    order_.push_back(vertices[first]);
                    steps_[order_.size() - 1] = {static_cast<int>(order_.size()) + largest, keep ? ~finish : finish};
                    if (largest == 0)
                    {
                        break;
                    }
                    first = heavy;
                    last = heavy + largest;
                    keep = true;
                }
            }
        }
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(order_.size());
    }

    template <typename Add, typename Remove, typename Answer>
    void run(Add &&add, Remove &&remove, Answer &&answer) const
    {
        traverse<false>(add, remove, answer);
    }

    template <typename Add, typename Reset, typename Answer>
    void run_with_reset(Add &&add, Reset &&reset, Answer &&answer) const
    {
        traverse<true>(add, reset, answer);
    }

private:
    template <bool ResetAll, typename Add, typename Clear, typename Answer>
    void traverse(Add &add, Clear &clear, Answer &answer) const
    {
        // 逆順では軽い部分木を先に処理し、親の直前に重い部分木の集計だけが残る。
        for (int i = size(); i > 0;)
        {
            --i;
            const auto step = steps_[i];
            const int end = step.end < 0 ? ~step.end : step.end;
            int vertex = order_[i];
            std::invoke(add, order_[i]);
            for (int j = step.light_begin; j < end; ++j)
            {
                std::invoke(add, order_[j]);
            }
            std::invoke(answer, vertex);
            if (step.end >= 0)
            {
                if constexpr (ResetAll)
                {
                    std::invoke(clear);
                }
                else
                {
                    for (int j = i; j < end; ++j)
                    {
                        std::invoke(clear, order_[j]);
                    }
                }
            }
        }
    }

    struct Step
    {
        int light_begin;
        int end;
    };
    std::vector<int> order_;
    std::vector<Step> steps_;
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


#include <cstdint>
#include <vector>

int main()
{
    int n{}, given{}, palette{};
    std::uint32_t state{};
    verify_in >> n >> state >> given >> palette;
    auto advance = [&]
    {
        state = (state * 1103515245u + 12345u) & 0x7fffffffu;
    };
    std::vector<int> parent(n, -1), color(n);
    for (int v = 1; v < n; ++v)
    {
        if (v < given)
        {
            verify_in >> parent[v];
            --parent[v];
        }
        else
        {
            parent[v] = state % v;
            advance();
        }
    }
    for (int v = 0; v < n; ++v)
    {
        if (v < given)
        {
            verify_in >> color[v];
            --color[v];
        }
        else
        {
            color[v] = state % palette;
            advance();
        }
    }
    const sirkit::DsuOnTree tree(parent);
    struct Frequency
    {
        int generation = 0;
        int count = 0;
    };
    std::vector<Frequency> frequency(n);
    int generation = 1, maximum = 0, modes = 0;
    auto add = [&](int v)
    {
        auto &entry = frequency[color[v]];
        if (entry.generation != generation)
        {
            entry = {generation, 0};
        }
        if (++entry.count > maximum)
        {
            maximum = entry.count;
            modes = 1;
        }
        else if (entry.count == maximum)
        {
            ++modes;
        }
    };
    auto reset = [&]
    {
        // 次の集計で初めて使う色だけを、追加時に初期化する。
        ++generation;
        maximum = 0;
        modes = 0;
    };
    constexpr std::uint64_t kMod = 998244353;
    std::uint64_t sum = 0;
    tree.run_with_reset(add, reset, [&](int v)
    {
        const int vertex = v + 1;
        sum = (sum + static_cast<std::uint64_t>(maximum ^ vertex) * (modes ^ vertex)) % kMod;
    });
    verify_out << sum << '\n';
}
