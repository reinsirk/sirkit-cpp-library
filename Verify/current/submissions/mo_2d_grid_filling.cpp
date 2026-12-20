#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 7d7b278027894f1e95f9a6e249d1b729202849264cb947ef7afcacc55502f545
// Verify: https://atcoder.jp/contests/abc278/tasks/abc278_e
// Submission: https://atcoder.jp/contests/abc278/submissions/81489129

// Library: Algorithm/Mo_2D.cpp
// SPDX-License-Identifier: CC0-1.0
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
    int h{}, w{}, n{}, x{}, y{};
    verify_in >> h >> w >> n >> x >> y;
    std::vector<int> grid(h * w), outside(n + 1);
    int distinct = 0;
    for (int &value : grid)
    {
        verify_in >> value;
        if (++outside[value] == 1) ++distinct;
    }

    Mo2D mo(h, w);
    for (int i = 0; i + x <= h; ++i)
        for (int j = 0; j + y <= w; ++j)
            mo.add_query(i, j, i + x, j + y);

    std::vector<int> answers(mo.query_count());
    // 塗りつぶした領域が広がると、外側に残る個数は減る。
    mo.run([&](int i, int j) { distinct -= --outside[grid[i * w + j]] == 0; },
           [&](int i, int j) { distinct += ++outside[grid[i * w + j]] == 1; },
           [&](std::size_t id) { answers[id] = distinct; }, 1, 1);
    for (std::size_t id = 0; id < answers.size(); ++id)
        verify_out << answers[id] << ((id + 1) % (w - y + 1) ? ' ' : '\n');
}
