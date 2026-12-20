#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/cartesian_tree

// Library: Graph/Cartesian_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Cartesian_Tree.cpp
// 参考: https://nyaannyaan.github.io/library/tree/cartesian-tree.hpp.html
// 最小元を根とする区間分割と単調stackの構成を参考に独立実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/cartesian_tree.md
// API一覧
// CartesianTree(): 空。CartesianTree(span[,compare]) / CartesianTree(vector[,compare]): 値列から構築。
// build(span[,compare]) / build(vector[,compare]): 木を再構築。既定compareはstd::less<>。
//   strict weak orderingのcompare(a,b)がtrueならaを優先。同値なら左の添字が先祖になる。
//   頂点番号は入力の添字。入力値/comparatorは保持せず、入力を書き換えない。vector<bool>は対象外。
//   長さn<=INT32_MAX、時間O(n)（比較O(n)回）・所有O(n)・新しい木を除く追加作業O(1)。再帰なし。
// size()/empty(): 頂点数/空か、root(): 根のstd::int32_t添字（空なら-1）。各O(1)。
// parent(v)/left_child(v)/right_child(v): std::int32_t添字、根の親/存在しない子は-1。
// children(v): {左の子,右の子}。parents()/left_children()/right_children(): const span。各O(1)。
// clear(): 空にする。copyはO(n)で独立、代入/buildは失敗時に旧木とviewを維持する。
//   comparatorの外部状態は戻さない。比較中に本体/入力を変更・移動しない。
// move元は空/root=-1。swapはO(1)。viewはbuild成功/clear/代入/所有権移動まで有効。
// 番号/負数の検査はSKIP_RUNTIME_CHECKSで除外。添字容量保護は常に維持する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_CARTESIAN_TREE_DEFINED
#define SIRKIT_CARTESIAN_TREE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline void CheckCartesianIndexCount(std::size_t size) {
    if (size > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        throw std::length_error("CartesianTree index capacity");
}
}
class CartesianTree {
    std::vector<std::int32_t> parents_, left_, right_;
    std::int32_t root_ = -1;
    void check_vertex([[maybe_unused]] std::int32_t vertex) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= size())
            throw std::out_of_range("CartesianTree vertex");
#endif
    }
public:
    CartesianTree() = default;
    template<class T, std::size_t Extent, class Compare = std::less<>>
    explicit CartesianTree(std::span<T, Extent> values, Compare&& compare = Compare{}) {
        build(values, std::forward<Compare>(compare));
    }
    template<class T, class Allocator, class Compare = std::less<>>
    requires (!std::is_same_v<T, bool>)
    explicit CartesianTree(const std::vector<T, Allocator>& values, Compare&& compare = Compare{}) {
        build(values, std::forward<Compare>(compare));
    }
    CartesianTree(const CartesianTree&) = default;
    CartesianTree& operator=(const CartesianTree& other) {
        if (this != &other) { CartesianTree copy(other); swap(copy); }
        return *this;
    }
    CartesianTree(CartesianTree&& other) noexcept { swap(other); }
    CartesianTree& operator=(CartesianTree&& other) noexcept {
        if (this != &other) { CartesianTree moved(std::move(other)); swap(moved); }
        return *this;
    }
    void swap(CartesianTree& other) noexcept {
        parents_.swap(other.parents_); left_.swap(other.left_); right_.swap(other.right_);
        std::swap(root_, other.root_);
    }
    friend void swap(CartesianTree& a, CartesianTree& b) noexcept { a.swap(b); }
    template<class T, std::size_t Extent, class Compare = std::less<>>
    void build(std::span<T, Extent> values, Compare&& compare = Compare{}) {
        const auto n = values.size();
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckCartesianIndexCount(n);
        CartesianTree next;
        next.parents_.reserve(n);
        next.left_.reserve(n);
        next.right_.assign(n, -1);
        for (std::size_t i = 0; i < n; ++i) {
            const auto vertex = static_cast<std::int32_t>(i);
            // 右端から根への親リンクが単調スタックを兼ねる。
            auto parent = vertex - 1;
            std::int32_t removed = -1;
            while (parent != -1 && std::invoke(compare, std::as_const(values[i]),
                    std::as_const(values[static_cast<std::size_t>(parent)]))) {
                removed = parent;
                // 左の子がなければ、挿入時の直前の頂点が今も親。
                parent = next.left_[static_cast<std::size_t>(removed)] == -1
                    ? removed - 1 : next.parents_[static_cast<std::size_t>(removed)];
            }
            next.parents_.push_back(parent);
            next.left_.push_back(removed);
            if (parent == -1) next.root_ = vertex;
            else next.right_[static_cast<std::size_t>(parent)] = vertex;
            if (removed != -1) next.parents_[static_cast<std::size_t>(removed)] = vertex;
        }
        swap(next);
    }
    template<class T, class Allocator, class Compare = std::less<>>
    requires (!std::is_same_v<T, bool>)
    void build(const std::vector<T, Allocator>& values, Compare&& compare = Compare{}) {
        build(std::span<const T>(values.data(), values.size()), std::forward<Compare>(compare));
    }
    std::size_t size() const noexcept { return parents_.size(); }
    bool empty() const noexcept { return parents_.empty(); }
    std::int32_t root() const noexcept { return root_; }
    std::int32_t parent(std::int32_t vertex) const { check_vertex(vertex); return parents_[static_cast<std::size_t>(vertex)]; }
    std::int32_t left_child(std::int32_t vertex) const { check_vertex(vertex); return left_[static_cast<std::size_t>(vertex)]; }
    std::int32_t right_child(std::int32_t vertex) const { check_vertex(vertex); return right_[static_cast<std::size_t>(vertex)]; }
    std::pair<std::int32_t, std::int32_t> children(std::int32_t vertex) const {
        check_vertex(vertex); const auto i = static_cast<std::size_t>(vertex); return {left_[i], right_[i]};
    }
    std::span<const std::int32_t> parents() const noexcept { return parents_; }
    std::span<const std::int32_t> left_children() const noexcept { return left_; }
    std::span<const std::int32_t> right_children() const noexcept { return right_; }
    void clear() noexcept { parents_.clear(); left_.clear(); right_.clear(); root_ = -1; }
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

#include <cstddef>
#include <cstdint>
#include <vector>
int main() {
    std::int32_t n{}; verify_in >> n;
    std::vector<std::int32_t> values(static_cast<std::size_t>(n));
    for (auto& value : values) verify_in >> value;
    CartesianTree tree(values);
    for (std::int32_t i = 0; i < n; ++i)
        verify_out << (i == tree.root() ? i : tree.parent(i)) << (i + 1 == n ? '\n' : ' ');
}
