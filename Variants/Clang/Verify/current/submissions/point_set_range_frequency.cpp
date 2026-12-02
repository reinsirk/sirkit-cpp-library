#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/point_set_range_frequency

// Library: DataStructure/Point_Set_Range_Frequency.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: DataStructure/Point_Set_Range_Frequency.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/point_set_range_frequency.md
//
// API一覧
// PointSetRangeFrequency: std::vectorを渡して要素型を推論できる。
// PointSetRangeFrequency<T>(values): 整数列で初期化する。O(n log(n+1))時間、O(n)領域。
// size(): 要素数を返す。O(1)。
// get(i): 添字iの値を返す。O(1)。
// set(i,value): 添字iの値を置き換える。O(log(n+1))。
// count(l,r,value): 半開区間[l,r)でのvalueの出現回数を返す。O(log(n+1))。
// 添字は0始まり。初期列にない値も指定できる。空区間の答えは0。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_POINT_SET_RANGE_FREQUENCY_DEFINED
#define SIRKIT_POINT_SET_RANGE_FREQUENCY_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckPointSetRangeFrequencySize(std::size_t size, std::size_t limit)
{
    if (size > limit)
    {
        throw std::length_error("PointSetRangeFrequency: too many values");
    }
}
} // namespace detail

template <std::integral T = std::int64_t>
class PointSetRangeFrequency
{
public:
    explicit PointSetRangeFrequency(std::span<const T> values)
    {
        // 添字0は空ノード。添字i+1は列の要素iに対応する。
        /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckPointSetRangeFrequencySize(values.size(), std::numeric_limits<Index>::max() - 1);
        nodes_.reserve(values.size() + 1);
        nodes_.emplace_back();
        for (const auto value : values)
        {
            nodes_.emplace_back(value);
        }

        std::vector<Index> order(values.size());
        std::iota(order.begin(), order.end(), Index{1});
        std::sort(order.begin(), order.end(), [this](Index a, Index b)
                  {
                      return Less(a, b);
                  });
        root_ = Build(order);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return nodes_.size() - static_cast<std::size_t>(!nodes_.empty());
    }

    [[nodiscard]] T get(std::size_t i) const
    {
        CheckIndex(i);
        return nodes_[i + 1].value;
    }

    void set(std::size_t i, T value)
    {
        CheckIndex(i);
        const auto item = static_cast<Index>(i + 1);
        auto &node = nodes_[item];
        if (node.value == value)
        {
            return;
        }

        root_ = Erase(root_, item);
        node = Node{value, 0, 0, 1, 1};
        root_ = Insert(root_, item);
    }

    [[nodiscard]] std::size_t count(std::size_t left, std::size_t right, T value) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("PointSetRangeFrequency: invalid range");
        }
#endif
        if (left == right)
        {
            return 0;
        }
        return Rank(value, right) - Rank(value, left);
    }

private:
    using Index = std::uint32_t;

    struct Node
    {
        T value{};
        Index left = 0, right = 0, count = 0, height = 0;
    };

    std::vector<Node> nodes_;
    Index root_ = 0;

    void CheckIndex(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("PointSetRangeFrequency: invalid index");
        }
#else
        (void)i;
#endif
    }

    bool Less(Index a, Index b) const
    {
        const auto a_value = nodes_[a].value;
        const auto b_value = nodes_[b].value;
        return a_value < b_value || (a_value == b_value && a < b);
    }

    void Pull(Index root)
    {
        auto &node = nodes_[root];
        const auto &left = nodes_[node.left];
        const auto &right = nodes_[node.right];
        node.count = left.count + right.count + 1;
        node.height = std::max(left.height, right.height) + 1;
    }

    Index RotateLeft(Index root)
    {
        auto &node = nodes_[root];
        const auto pivot = node.right;
        node.right = nodes_[pivot].left;
        nodes_[pivot].left = root;
        Pull(root);
        Pull(pivot);
        return pivot;
    }

    Index RotateRight(Index root)
    {
        auto &node = nodes_[root];
        const auto pivot = node.left;
        node.left = nodes_[pivot].right;
        nodes_[pivot].right = root;
        Pull(root);
        Pull(pivot);
        return pivot;
    }

    Index Balance(Index root)
    {
        Pull(root);
        auto &node = nodes_[root];
        const auto &left = nodes_[node.left];
        const auto &right = nodes_[node.right];
        if (left.height > right.height + 1)
        {
            if (nodes_[left.right].height > nodes_[left.left].height)
            {
                node.left = RotateLeft(node.left);
            }
            return RotateRight(root);
        }
        if (right.height > left.height + 1)
        {
            if (nodes_[right.left].height > nodes_[right.right].height)
            {
                node.right = RotateRight(node.right);
            }
            return RotateLeft(root);
        }
        return root;
    }

    Index Build(std::span<const Index> order)
    {
        if (order.empty())
        {
            return 0;
        }
        const auto middle = order.size() / 2;
        const auto root = order[middle];
        nodes_[root].left = Build(order.first(middle));
        nodes_[root].right = Build(order.subspan(middle + 1));
        Pull(root);
        return root;
    }

    Index Insert(Index root, Index item)
    {
        if (root == 0)
        {
            return item;
        }
        auto &node = nodes_[root];
        if (Less(item, root))
        {
            node.left = Insert(node.left, item);
        }
        else
        {
            node.right = Insert(node.right, item);
        }
        return Balance(root);
    }

    Index ExtractMinimum(Index root, Index &minimum)
    {
        auto &node = nodes_[root];
        if (node.left == 0)
        {
            minimum = root;
            return node.right;
        }
        node.left = ExtractMinimum(node.left, minimum);
        return Balance(root);
    }

    Index Erase(Index root, Index item)
    {
        auto &node = nodes_[root];
        if (root == item)
        {
            if (node.left == 0)
            {
                return node.right;
            }
            if (node.right == 0)
            {
                return node.left;
            }

            Index successor = 0;
            const auto new_right = ExtractMinimum(node.right, successor);
            nodes_[successor].left = node.left;
            nodes_[successor].right = new_right;
            return Balance(successor);
        }
        if (Less(item, root))
        {
            node.left = Erase(node.left, item);
        }
        else
        {
            node.right = Erase(node.right, item);
        }
        return Balance(root);
    }

    // (value, bound) より小さい (値,添字) の組を数える。
    std::size_t Rank(T value, std::size_t bound) const
    {
        std::size_t result = 0;
        auto root = root_;
        while (root != 0)
        {
            const auto &node = nodes_[root];
            if (node.value < value || (node.value == value && root - 1 < bound))
            {
                result += nodes_[node.left].count + 1;
                root = node.right;
            }
            else
            {
                root = node.left;
            }
        }
        return result;
    }
};

template <std::integral T, class Allocator>
PointSetRangeFrequency(const std::vector<T, Allocator> &)
    -> PointSetRangeFrequency<T>;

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
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<int> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    PointSetRangeFrequency<int> frequency(values);
    while (q-- > 0)
    {
        int type = 0, first = 0, second = 0;
        verify_in >> type >> first >> second;
        if (type == 0)
        {
            frequency.set(first, second);
        }
        else
        {
            int value = 0;
            verify_in >> value;
            verify_out << frequency.count(first, second, value) << '\n';
        }
    }
}
