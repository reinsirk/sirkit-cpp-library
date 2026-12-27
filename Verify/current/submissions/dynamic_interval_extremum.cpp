#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 3029596f5db147f334405ff234423acc8b7e65b1f22ab8ab02a3fac0c8dd1f19
// Verify: https://atcoder.jp/contests/abc342/tasks/abc342_g
// Submission: https://atcoder.jp/contests/abc342/submissions/81728741

// Library: DataStructure/Dynamic_Interval_Extremum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（区間分解と削除可能なヒープ）: https://atcoder.jp/contests/abc342/editorial/9373
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_interval_extremum.md
//
// API一覧
// DynamicIntervalExtremum<T,Compare=std::less<>>(n=0, compare={}): [0,n)上の空の区間集合。O(n+1)時間・領域。
// Tはstd::copy_constructibleを満たす。比較器はconstで呼べる狭義弱順序。std::less<>で最大、std::greater<>で最小、同値なら小さいIDを優先。
// mはclear以降の追加件数。値の操作と比較はO(1)とする。領域は削除済みの値とIDを含めてO(n+1+m log(n+2))。
// insert(l,r,value): [l,r)に値を登録し、0始まりの連番IDを返す。空区間も登録可。償却O(log(n+2) log(m+2))。
// erase(id): 登録を削除し、削除できたかを返す。削除済みならfalse。O(1)。
// query(i): 点iを含む区間の極値をstd::optional<Result>で返す。Result{value,id}はコピー。なければnullopt。
// 削除済みのd件を回収するときO(log(n+2)+d log(m+2))。回収費用を追加に含めると償却O(log(n+2))。
// length()/size()/empty()/active(id): 点の個数/登録中の区間数/空判定/登録中か。各O(1)。
// clear(): 長さを保ち、履歴も解放して次のIDを0に戻す。O(n+1+m log(n+2))。
// コピーはO(n+1+m log(n+2))、比較器のみ共有。移動構築はO(1)、移動元は長さ0。追加・比較に失敗しても登録は保つ。
// SKIP_RUNTIME_CHECKSで端点、点、IDの範囲検査を省く。領域の上限は常に検査。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_INTERVAL_EXTREMUM_DEFINED
#define SIRKIT_DYNAMIC_INTERVAL_EXTREMUM_DEFINED

template <class T, class Compare = std::less<>>
class DynamicIntervalExtremum
{
    using Heap = std::vector<std::size_t>;
    struct Record
    {
        T value;
        bool whole = false;
        bool active = true;
    };

    std::vector<Heap> nodes_;
    std::vector<Record> records_;
    std::shared_ptr<const Compare> compare_;
    std::size_t size_ = 0, whole_ = 0;

    bool better(std::size_t a, std::size_t b) const
    {
        // 小さいIDが勝つには同値で十分。大きいIDが勝つには値が上回る必要がある。
        const auto &x = records_[a].value;
        const auto &y = records_[b].value;
        if (a < b)
        {
            return !(*compare_)(x, y);
        }
        return (*compare_)(y, x);
    }

    void post(std::size_t id, std::size_t l, std::size_t r)
    {
        struct Pending
        {
            Heap *heap;
            std::size_t target;
        };
        // 各段に高々2個。書き込んだ先頭count個だけを逆順にたどる。
        std::array<Pending, 2 * std::numeric_limits<std::size_t>::digits> path;
        std::size_t count = 0;
        auto prepare = [&](std::size_t node)
        {
            auto &h = nodes_[node];
            // 新しいIDが同値で勝つことはない。比較と領域確保がすべて済むまで既存のIDを動かさない。
            const auto &items = records_;
            auto p = h.size();
            while (p && (*compare_)(items[h[(p - 1) / 2]].value, items[id].value))
            {
                p = (p - 1) / 2;
            }
            h.push_back(id);
            path[count++] = {&h, p};
        };
        try
        {
            // 葉の深さが異なっていても、全点は根だけで表せる。
            if (records_[id].whole)
            {
                prepare(1);
            }
            else
            {
                for (l += length(), r += length(); l < r; l /= 2, r /= 2)
                {
                    if (l & 1)
                    {
                        prepare(l++);
                    }
                    if (r & 1)
                    {
                        prepare(--r);
                    }
                }
            }
        }
        catch (...)
        {
            while (count)
            {
                path[--count].heap->pop_back();
            }
            throw;
        }
        while (count)
        {
            auto [h, target] = path[--count];
            for (auto p = h->size() - 1; p != target; p = (p - 1) / 2)
            {
                (*h)[p] = (*h)[(p - 1) / 2];
            }
            (*h)[target] = id;
        }
    }

    // 末尾のIDが入る位置を先に求め、比較が例外を送出してもヒープを保つ。
    void pop(Heap &h) const
    {
        const auto n = h.size() - 1;
        std::size_t p = 0;
        while (p < n / 2)
        {
            auto child = p * 2 + 1;
            if (child + 1 < n && better(h[child + 1], h[child]))
            {
                ++child;
            }
            if (!better(h[child], h.back()))
            {
                break;
            }
            p = child;
        }
        // pから根へ戻りながら、通った子を1段ずつ繰り上げる。
        auto item = h.back();
        while (p)
        {
            std::swap(h[p], item);
            p = (p - 1) / 2;
        }
        h.front() = item;
        h.pop_back();
    }

public:
    struct Result
    {
        T value;
        std::size_t id;
    };

    explicit DynamicIntervalExtremum(std::size_t n = 0, Compare compare = {})
        : compare_(std::make_shared<const Compare>(std::move(compare)))
    {
        if (n > nodes_.max_size() / 2)
        {
            throw std::length_error("DynamicIntervalExtremum: length");
        }
        nodes_.resize(n * 2);
    }

    DynamicIntervalExtremum(const DynamicIntervalExtremum &) = default;
    DynamicIntervalExtremum(DynamicIntervalExtremum &&other) noexcept
        : compare_(other.compare_)
    {
        nodes_.swap(other.nodes_);
        records_.swap(other.records_);
        std::swap(size_, other.size_);
        std::swap(whole_, other.whole_);
    }

    DynamicIntervalExtremum &operator=(DynamicIntervalExtremum other) noexcept
    {
        nodes_.swap(other.nodes_);
        records_.swap(other.records_);
        compare_.swap(other.compare_);
        std::swap(size_, other.size_);
        std::swap(whole_, other.whole_);
        return *this;
    }

    std::size_t length() const noexcept
    {
        return nodes_.size() / 2;
    }

    std::size_t size() const noexcept
    {
        return size_;
    }

    bool empty() const noexcept
    {
        return size_ == 0;
    }

    bool active(std::size_t id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= records_.size())
        {
            throw std::out_of_range("DynamicIntervalExtremum: id");
        }
#endif
        return records_[id].active;
    }

    std::size_t insert(std::size_t l, std::size_t r, T value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > length())
        {
            throw std::out_of_range("DynamicIntervalExtremum: interval");
        }
#endif
        const auto id = records_.size();
        const bool whole = l == 0 && r == length() && l < r;
        records_.push_back({std::move(value), whole});
        try
        {
            post(id, l, r);
        }
        catch (...)
        {
            records_.pop_back();
            throw;
        }
        whole_ += whole;
        ++size_;
        return id;
    }

    bool erase(std::size_t id)
    {
        if (!active(id))
        {
            return false;
        }
        records_[id].active = false;
        whole_ -= records_[id].whole;
        --size_;
        return true;
    }

    std::optional<Result> query(std::size_t i)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= length())
        {
            throw std::out_of_range("DynamicIntervalExtremum: point");
        }
#endif
        if (empty())
        {
            return std::nullopt;
        }
        auto best = records_.size();
        // 有効な区間がすべて全体を覆うときは、根のヒープだけで答えが決まる。
        for (auto v = whole_ == size_ ? 1 : i + length(); v; v /= 2)
        {
            auto &h = nodes_[v];
            if (!h.empty())
            {
                while (!records_[h.front()].active)
                {
                    pop(h);
                    if (h.empty())
                    {
                        break;
                    }
                }
                if (!h.empty() && (best == records_.size() || better(h.front(), best)))
                {
                    best = h.front();
                }
            }
        }
        if (best == records_.size())
        {
            return std::nullopt;
        }
        return Result{records_[best].value, best};
    }

    void clear() noexcept
    {
        for (auto &node : nodes_)
        {
            Heap{}.swap(node);
        }
        std::vector<Record>{}.swap(records_);
        size_ = whole_ = 0;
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

#include <algorithm>
#include <cstddef>
#include <vector>

int main()
{
    int n{}, q{};
    verify_in >> n;
    std::vector<int> initial(n);
    for (int &a : initial)
    {
        verify_in >> a;
    }
    sirkit::DynamicIntervalExtremum<int> ranges(n);
    verify_in >> q;
    std::vector<std::size_t> id(q);
    for (int i = 0; i < q; ++i)
    {
        int type{}, x{};
        verify_in >> type >> x;
        if (type == 1)
        {
            int right{}, value{};
            verify_in >> right >> value;
            id[i] = ranges.insert(x - 1, right, value);
        }
        else if (type == 2)
        {
            ranges.erase(id[x - 1]);
        }
        else
        {
            const auto top = ranges.query(x - 1);
            const int a = initial[x - 1];
            verify_out << (top ? std::max(a, top->value) : a) << '\n';
        }
    }
}
