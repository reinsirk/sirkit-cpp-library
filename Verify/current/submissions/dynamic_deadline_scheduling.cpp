#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: cf4d791a3d1adb7351a748f2381711176ebb161b6407d89036c44fedfd4679d7
// Verify: https://atcoder.jp/contests/abc363/tasks/abc363_g
// Submission: https://atcoder.jp/contests/abc363/submissions/81728740

// Library: DataStructure/Dynamic_Deadline_Scheduling.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://atcoder.jp/contests/abc363/editorial/10451
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_deadline_scheduling.md
//
// API一覧
// 1日目から1日1件まで、締切当日までに終える仕事を選んで報酬の合計を最大化する。締切・報酬はint64_t。0以下なら選ばない。
// DynamicDeadlineScheduling(capacity, jobs={}): 定員n、初期m件の(締切, 報酬)を入力順のIDで登録する。0<=m<=n<=INT_MAX/2。O(n+1+m log(n+1))時間、O(n+1)領域。
// insert(deadline, profit): 追加してIDを返す。erase(id): 登録中のIDを削除する。削除したIDは再利用する。各O(log(n+1))時間。
// replace(id, deadline, profit): 登録中のIDの締切と報酬を変更する。O(log(n+1))時間。
// size(), capacity(), contains(id), selected(id): 登録数、定員、登録の有無、最適解に含むかを返す。各O(1)時間。
// max_profit(): 最大合計をint64_tで返す。上限を超えた場合はoverflow_error。O(1)時間。
// schedule(): 最適解のID列を実行順に返す。O(n+1)時間・領域。コピーはO(n+1)時間、移動構築はO(1)時間。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_DEADLINE_SCHEDULING_DEFINED
#define SIRKIT_DYNAMIC_DEADLINE_SCHEDULING_DEFINED

class DynamicDeadlineScheduling
{
    using Key = std::pair<std::int64_t, int>;
    static constexpr int kSelected = -2;
    static constexpr int kWaiting = -1;

    struct Job
    {
        std::int64_t profit;
        int day;
        int link; // 登録中は選択状態、空きIDなら次の空きID
        int pos;
    };

    struct Heap
    {
        int root = -1, size = 0;
    };

    struct HeapNode
    {
        int id, parent, child[2];
    };

    struct Day
    {
        Heap chosen, waiting;
    };

    struct Node
    {
        // 葉は「1 - その日が締切の選択済み件数」。空でない接頭辞の最小和を持つ。
        int sum = 1, minimum = 1;
        int cheapest = -1, richest = -1;
    };

    int base_ = 0, size_ = 0, first_free_ = 0;
    // 上限を超えてから仕事を外しても合計を復元できるよう、桁上がりを別に持つ。
    std::uint64_t total_ = 0;
    unsigned carry_ = 0;
    std::vector<Job> jobs_;
    std::vector<HeapNode> nodes_;
    std::vector<Day> days_;
    std::vector<Node> tree_;

    void swap(DynamicDeadlineScheduling &other) noexcept
    {
        std::swap(base_, other.base_);
        std::swap(size_, other.size_);
        std::swap(first_free_, other.first_free_);
        std::swap(total_, other.total_);
        std::swap(carry_, other.carry_);
        jobs_.swap(other.jobs_);
        nodes_.swap(other.nodes_);
        days_.swap(other.days_);
        tree_.swap(other.tree_);
    }

    Key key(int id) const
    {
        return {jobs_[id].profit, -id};
    }

    int choose(int a, int b, bool cheapest) const
    {
        if (a < 0)
        {
            return b;
        }
        if (b < 0)
        {
            return a;
        }
        return (key(a) < key(b)) == cheapest ? a : b;
    }

    // 全ヒープで定員分の節点を共有し、各ヒープを完全二分木に保つ。
    // 位置 index を2進数で読むと、先頭の1以降が根からの経路になる。
    int parent_of(int root, unsigned index) const
    {
        for (unsigned bit = std::bit_floor(index) >> 1; bit > 1; bit >>= 1)
        {
            root = nodes_[root].child[(index & bit) != 0];
        }
        return root;
    }

    void put(int pos, int id)
    {
        nodes_[pos].id = id;
        jobs_[id].pos = pos;
    }

    void rise(int pos, int id, bool cheapest)
    {
        while (nodes_[pos].parent >= 0)
        {
            const int parent = nodes_[pos].parent;
            const int other = nodes_[parent].id;
            if (choose(id, other, cheapest) != id)
            {
                break;
            }
            put(pos, other);
            pos = parent;
        }
        put(pos, id);
    }

    void push(Heap &heap, int id, bool cheapest)
    {
        const int pos = jobs_[id].pos;
        nodes_[pos] = {id, -1, {-1, -1}};
        if (++heap.size == 1)
        {
            heap.root = pos;
            return;
        }
        const int parent = parent_of(heap.root, heap.size);
        nodes_[pos].parent = parent;
        nodes_[parent].child[heap.size & 1] = pos;
        rise(pos, id, cheapest);
    }

    void remove(Heap &heap, int id, bool cheapest)
    {
        if (heap.size == 1)
        {
            heap = {};
            return;
        }
        const int parent = parent_of(heap.root, heap.size);
        const int last = std::exchange(nodes_[parent].child[heap.size & 1], -1);
        --heap.size;
        int pos = jobs_[id].pos;
        if (pos == last)
        {
            return;
        }
        // 削除位置に末尾の仕事を移す。空いた節点は今回外したIDに割り当てる。
        jobs_[id].pos = last;
        repair(pos, nodes_[last].id, cheapest);
    }

    void repair(int pos, int tail, bool cheapest)
    {
        while (nodes_[pos].child[0] >= 0)
        {
            const int left = nodes_[pos].child[0], right = nodes_[pos].child[1];
            const int top = choose(nodes_[left].id, right < 0 ? -1 : nodes_[right].id, cheapest);
            if (choose(tail, top, cheapest) == tail)
            {
                break;
            }
            const int next = jobs_[top].pos;
            put(pos, top);
            pos = next;
        }
        rise(pos, tail, cheapest);
    }

    // 代表のIDが変わらない節点から先は、祖先の代表も変わらない。
    void update_best(int p, int id, bool cheapest)
    {
        const auto best = cheapest ? &Node::cheapest : &Node::richest;
        while (tree_[p].*best != id)
        {
            tree_[p].*best = id;
            if (p == 1)
            {
                break;
            }
            id = choose(id, tree_[p ^ 1].*best, cheapest);
            p /= 2;
        }
    }

    void update(int d)
    {
        const Day &day = days_[d];
        int p = base_ + (d - 1);
        update_best(p, day.chosen.root < 0 ? -1 : nodes_[day.chosen.root].id, true);
        update_best(p, day.waiting.root < 0 ? -1 : nodes_[day.waiting.root].id, false);
        Node &leaf = tree_[p];
        if (leaf.sum == 1 - day.chosen.size)
        {
            return;
        }
        leaf.sum = leaf.minimum = 1 - day.chosen.size;
        while ((p /= 2) != 0)
        {
            const Node &l = tree_[2 * p], &r = tree_[2 * p + 1];
            tree_[p].sum = l.sum + r.sum;
            tree_[p].minimum = std::min(l.minimum, l.sum + r.minimum);
        }
    }

    // 余裕が初めて負になる日までの最小報酬。右に降りるときに左の候補を含める。
    int to_drop() const
    {
        int p = 1, sum = 0, id = -1;
        while (p < base_)
        {
            p *= 2;
            const Node &left = tree_[p];
            if (sum + left.minimum >= 0)
            {
                sum += left.sum;
                id = choose(id, left.cheapest, true);
                ++p;
            }
        }
        return choose(id, tree_[p].cheapest, true);
    }

    // 余裕が最後に0になる日より後の最大報酬。最後の0の葉自体は含めない。
    int to_add() const
    {
        if (tree_[1].minimum > 0 || tree_[1].richest < 0)
        {
            return tree_[1].richest;
        }
        int p = 1, sum = 0, id = -1;
        while (p < base_)
        {
            p *= 2;
            const Node &left = tree_[p], &right = tree_[p + 1];
            if (sum + left.sum + right.minimum == 0)
            {
                sum += left.sum;
                ++p;
            }
            else
            {
                id = choose(id, right.richest, false);
            }
        }
        return id;
    }

    void add_profit(std::uint64_t profit)
    {
        total_ += profit;
        carry_ += total_ < profit;
    }

    void subtract_profit(std::uint64_t profit)
    {
        carry_ -= total_ < profit;
        total_ -= profit;
    }

    void add(int id)
    {
        add_profit(jobs_[id].profit);
        jobs_[id].link = kSelected;
        update(jobs_[id].day);
    }

    void drop(int id)
    {
        subtract_profit(jobs_[id].profit);
        jobs_[id].link = kWaiting;
        update(jobs_[id].day);
    }

    void attach(int id, std::int64_t deadline, std::int64_t profit)
    {
        if (deadline <= 0 || profit <= 0)
        {
            jobs_[id] = {profit, 0, kWaiting, jobs_[id].pos};
            return;
        }
        const int d = static_cast<int>(std::min<std::int64_t>(deadline, capacity()));
        jobs_[id] = {profit, d, kWaiting, jobs_[id].pos};
        Heap &waiting = days_[d].waiting;
        // 同じ締切で既に選外の仕事よりも優先度が低ければ、最適解も代表も変わらない。
        if (waiting.size > 0 && key(id) < key(nodes_[waiting.root].id))
        {
            push(waiting, id, false);
            return;
        }
        push(days_[d].chosen, id, true);
        add(id);
        if (tree_[1].minimum < 0)
        {
            const int other = to_drop();
            Day &day = days_[jobs_[other].day];
            remove(day.chosen, other, true);
            push(day.waiting, other, false);
            drop(other);
        }
    }

    // 締切が変わらず、入れ替えが不要と分かれば、報酬と候補の順位だけを直す。
    bool reprice(int id, std::int64_t profit)
    {
        Job &job = jobs_[id];
        if (profit == job.profit)
        {
            return true;
        }
        const bool chosen = job.link == kSelected;
        const Key price{profit, -id};
        const Day &day = days_[job.day];
        if (chosen)
        {
            // 選んでいた仕事を外す代わりに加えられるのは、選外の仕事から高々1件。
            const int rival = tree_[1].richest;
            if (profit < job.profit && rival >= 0 && price < key(rival))
            {
                return false;
            }
            subtract_profit(job.profit);
            add_profit(profit);
        }
        else if (profit > job.profit && price > key(nodes_[day.waiting.root].id))
        {
            return false;
        }
        const int root = chosen ? day.chosen.root : day.waiting.root;
        const int p = base_ + (job.day - 1);
        // 同じIDが更新後も代表になり得る。変更前の報酬で決めた代表を先に外す。
        if (nodes_[root].id == id)
        {
            update_best(p, -1, chosen);
        }
        job.profit = profit;
        repair(job.pos, id, chosen);
        update_best(p, nodes_[root].id, chosen);
        return true;
    }

#ifndef SKIP_RUNTIME_CHECKS
    void check_id(int id) const
    {
        if (!contains(id))
        {
            throw std::out_of_range("DynamicDeadlineScheduling: inactive id");
        }
    }
#endif

    void detach(int id)
    {
        const Job &job = jobs_[id];
        Day &day = days_[job.day];
        if (job.link == kSelected)
        {
            remove(day.chosen, id, true);
            drop(id);
            const int other = to_add();
            if (other >= 0)
            {
                Day &next = days_[jobs_[other].day];
                remove(next.waiting, other, false);
                push(next.chosen, other, true);
                add(other);
            }
        }
        else if (job.day != 0)
        {
            remove(day.waiting, id, false);
            update(job.day);
        }
    }

public:
    explicit DynamicDeadlineScheduling(int capacity, std::span<const std::pair<std::int64_t, std::int64_t>> jobs = {})
    {
        if (capacity < 0 || capacity > std::numeric_limits<int>::max() / 2 || jobs.size() > static_cast<std::size_t>(capacity))
        {
            throw std::length_error("DynamicDeadlineScheduling: invalid capacity");
        }
        base_ = static_cast<int>(std::bit_ceil(static_cast<unsigned>(capacity)));
        jobs_.resize(capacity);
        nodes_.resize(capacity);
        days_.resize(capacity + 1);
        tree_.resize(2 * static_cast<std::size_t>(base_));
        for (int i = 0; i < capacity; ++i)
        {
            jobs_[i].link = i + 1;
            jobs_[i].pos = i;
        }
        for (int p = base_ - 1; p > 0; --p)
        {
            tree_[p].sum = 2 * tree_[2 * p].sum;
        }
        for (const auto &[deadline, profit] : jobs)
        {
            insert(deadline, profit);
        }
    }

    DynamicDeadlineScheduling(const DynamicDeadlineScheduling &) = default;

    DynamicDeadlineScheduling(DynamicDeadlineScheduling &&other) noexcept
    {
        swap(other);
    }

    DynamicDeadlineScheduling &operator=(DynamicDeadlineScheduling other) noexcept
    {
        swap(other);
        return *this;
    }

    int insert(std::int64_t deadline, std::int64_t profit)
    {
        if (size_ == capacity())
        {
            throw std::length_error("DynamicDeadlineScheduling: full");
        }
        const int id = first_free_;
        const int next = jobs_[id].link;
        attach(id, deadline, profit);
        first_free_ = next;
        ++size_;
        return id;
    }

    void erase(int id)
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_id(id);
#endif
        detach(id);
        jobs_[id].link = first_free_;
        first_free_ = id;
        --size_;
    }

    void replace(int id, std::int64_t deadline, std::int64_t profit)
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_id(id);
#endif
        if (deadline == jobs_[id].day && deadline > 0 && profit > 0 && reprice(id, profit))
        {
            return;
        }
        detach(id);
        attach(id, deadline, profit);
    }

    int size() const noexcept
    {
        return size_;
    }

    int capacity() const noexcept
    {
        return static_cast<int>(jobs_.size());
    }

    bool contains(int id) const noexcept
    {
        return 0 <= id && id < capacity() && jobs_[id].link < 0;
    }

    bool selected(int id) const noexcept
    {
        return contains(id) && jobs_[id].link == kSelected;
    }

    std::int64_t max_profit() const
    {
        if (carry_ != 0 || total_ > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        {
            throw std::overflow_error("DynamicDeadlineScheduling: profit overflow");
        }
        return static_cast<std::int64_t>(total_);
    }

    std::vector<int> schedule() const
    {
        std::vector<int> end(capacity() + 1);
        for (const Job &job : jobs_)
        {
            if (job.link == kSelected)
            {
                ++end[job.day];
            }
        }
        for (int d = 1; d <= capacity(); ++d)
        {
            end[d] += end[d - 1];
        }
        std::vector<int> answer(end.back());
        for (int i = capacity(); i-- > 0;)
        {
            if (jobs_[i].link == kSelected)
            {
                answer[--end[jobs_[i].day]] = i;
            }
        }
        return answer;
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

#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<std::pair<std::int64_t, std::int64_t>> jobs(n);
    for (auto &job : jobs)
    {
        verify_in >> job.first;
    }
    for (auto &job : jobs)
    {
        verify_in >> job.second;
    }
    sirkit::DynamicDeadlineScheduling schedule(n, jobs);
    for (int i = 0; i < q; ++i)
    {
        int id = 0;
        std::int64_t deadline = 0, profit = 0;
        verify_in >> id >> deadline >> profit;
        schedule.replace(id - 1, deadline, profit);
        verify_out << schedule.max_profit() << '\n';
    }
}
