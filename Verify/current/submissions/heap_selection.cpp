#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 50e28f051013f6a6c6c49f527e7d16c1281c622ced070e179d213b482bf685f4
// Verify: https://atcoder.jp/contests/abc123/tasks/abc123_d
// Submission: https://atcoder.jp/contests/abc123/submissions/81566504

// Library: Algorithm/Heap_Selection.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Soft-Select）: https://arxiv.org/abs/1802.07041
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/heap_selection.md
//
// API一覧
// heap_select_k(root,k,children,less={}): ヒープ順の二分木から小さい順にk個を順不同で返す。
//   children(node,emit) は各子についてemit(child)を呼ぶ。根を含めてk個未満なら全件。
// heap_select_indices(heap,k,less={}): 0始まりの二分ヒープ配列から同じ選択を添字で返す。
//   子の取得、比較、コピーが定数時間なら両関数ともO(k+1)時間・領域。入力は変更しない。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HEAP_SELECTION_DEFINED
#define SIRKIT_HEAP_SELECTION_DEFINED

template<class T, class Children, class Less = std::less<>>
std::vector<T> heap_select_k(T root, std::size_t k, Children children, Less less = {})
{
    if (!k) return {};
    using Id = std::size_t;
    constexpr Id none = std::numeric_limits<Id>::max();
    constexpr int ranks = std::numeric_limits<Id>::digits;
    struct Node
    {
        Id first, last, key, left, right;
    };
    std::vector<T> items;
    std::vector<Id> next, pending;
    std::vector<Node> nodes;
    std::array<Id, ranks> roots;
    std::array<Id, ranks + 1> minimum;
    roots.fill(none);
    minimum.fill(none);

    // The root key bounds every item in its list from above.
    auto smaller = [&](Id x, Id y) {
        return less(items[nodes[x].key], items[nodes[y].key]);
    };
    auto refresh = [&](int rank) {
        for (int i = rank; i >= 0; --i)
        {
            const Id j = minimum[i + 1];
            minimum[i] = j;
            if (roots[i] != none && (j == none || smaller(roots[i], roots[j])))
                minimum[i] = i;
        }
    };

    // Pull two lists on every other level above rank 5. At rank 6 the
    // incoming lists are singletons: notify their owners exactly once.
    auto refill = [&](auto &self, Id x, int rank) -> void {
        Node &u = nodes[x];
        u.first = none;
        const int pulls = rank >= 6 && rank % 2 == 0 ? 2 : 1;
        for (int i = 0; i < pulls; ++i)
        {
            if (u.right != none && (u.left == none || smaller(u.right, u.left)))
                std::swap(u.left, u.right);
            if (u.left == none) break;
            Node &child = nodes[u.left];
            if (rank == 6) pending.push_back(child.first);
            if (u.first == none) u.first = child.first;
            else next[u.last] = child.first;
            u.last = child.last;
            u.key = child.key;
            self(self, u.left, rank - 1);
            if (child.first == none) u.left = none;
        }
    };

    auto insert = [&](T value) {
        const Id id = items.size();
        items.push_back(std::move(value));
        next.push_back(none);
        Id x = nodes.size();
        nodes.push_back({id, id, id, none, none});
        int rank = 0;
        while (roots[rank] != none)
        {
            nodes.push_back({none, none, none, roots[rank], x});
            x = nodes.size() - 1;
            roots[rank++] = none;
            refill(refill, x, rank);
        }
        roots[rank] = x;
        refresh(rank);
    };
    insert(std::move(root));
    for (Id i = 1; i < k && minimum[0] != none; ++i)
    {
        const int rank = static_cast<int>(minimum[0]);
        const Id x = roots[rank];
        auto &u = nodes[x];
        if (rank < 6) pending.push_back(u.first);
        u.first = next[u.first];
        if (u.first == none)
        {
            refill(refill, x, rank);
            if (u.first == none) roots[rank] = none;
            refresh(rank);
        }
        // Inserting a child may trigger more notifications. Copy the parent
        // before calling user code, since insert can reallocate items.
        while (!pending.empty())
        {
            const T parent = items[pending.back()];
            pending.pop_back();
#ifndef SKIP_RUNTIME_CHECKS
            int count = 0;
#endif
            children(parent, [&](T child) {
#ifndef SKIP_RUNTIME_CHECKS
                if (++count > 2 || less(child, parent))
                    throw std::invalid_argument("expected a heap-ordered binary tree");
#endif
                insert(std::move(child));
            });
        }
    }
    if (items.size() <= k) return items;

    // Median of medians keeps the final exact selection worst-case linear.
    auto select = [&](auto &self, auto begin, auto end, auto nth) -> void {
        while (end - begin > 24)
        {
            auto out = begin;
            for (auto group = begin; end - group >= 5; group += 5)
            {
                std::sort(group, group + 5, less);
                std::iter_swap(out++, group + 2);
            }
            const auto mid = begin + (out - begin) / 2;
            self(self, begin, out, mid);
            const T pivot = *mid;
            const auto lo = std::partition(begin, end, [&](const T &v) { return less(v, pivot); });
            const auto hi = std::partition(lo, end, [&](const T &v) { return !less(pivot, v); });
            if (nth < lo) end = lo;
            else if (nth >= hi) begin = hi;
            else return;
        }
        std::sort(begin, end, less);
    };
    select(select, items.begin(), items.end(), items.begin() + k);
    items.erase(items.begin() + k, items.end());
    return items;
}

template<class Range, class Less = std::less<>>
std::vector<std::size_t> heap_select_indices(const Range &heap, std::size_t k, Less less = {})
{
    const std::size_t n = heap.size();
    if (!n) return {};
    return heap_select_k(std::size_t{0}, k, [n](std::size_t i, auto emit) {
        if (i >= n / 2) return;
        emit(2 * i + 1);
        if (2 * i + 2 < n) emit(2 * i + 2);
    }, [&](std::size_t a, std::size_t b) { return less(heap[a], heap[b]); });
}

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
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

int main()
{
    int x{}, y{}, z{}, k{};
    verify_in >> x >> y >> z >> k;
    using Sum = std::int64_t;
    std::vector<Sum> a(x), b(y), c(z), pairs;
    for (auto &v : a) verify_in >> v;
    for (auto &v : b) verify_in >> v;
    for (auto &v : c) verify_in >> v;
    for (auto u : a)
        for (auto v : b) pairs.push_back(u + v);
    std::sort(pairs.begin(), pairs.end(), std::greater<>{});
    std::sort(c.begin(), c.end(), std::greater<>{});
    using Point = std::pair<int, int>;
    auto value = [&](Point p) { return pairs[p.first] + c[p.second]; };
    auto selected = sirkit::heap_select_k(Point{0, 0}, k, [&](Point p, auto emit) {
        auto [i, j] = p;
        if (j + 1 < z) emit(Point{i, j + 1});
        if (j == 0 && i + 1 < x * y) emit(Point{i + 1, 0});
    }, [&](Point p, Point q) { return value(p) > value(q); });
    std::vector<Sum> answers;
    for (auto p : selected) answers.push_back(value(p));
    std::sort(answers.begin(), answers.end(), std::greater<>{});
    for (auto v : answers) verify_out << v << '\n';
}
