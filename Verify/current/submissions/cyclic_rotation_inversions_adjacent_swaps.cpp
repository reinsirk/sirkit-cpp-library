#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: a3acdafdf5ee44d641b9f38b9faecc9d330ef7a81904ade248cf4ff17a748077
// Verify: https://atcoder.jp/contests/arc218/tasks/arc218_e
// Submission: https://atcoder.jp/contests/arc218/submissions/81741290

// Library: Algorithm/Cyclic_Inversion_Statistics.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（単調な区間の利用）: https://doi.org/10.4230/LIPIcs.ESA.2018.4
// 参考（巡回シフトの転倒数の差分）: https://atcoder.jp/contests/arc218/editorial/19876
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/cyclic_inversion_statistics.md
//
// API一覧
// CyclicInversionStatistics(values,less={}): 長さnの列から構築。O(1+n log(r+1))時間・O(n+1)領域。
// rは左から順に非減少または狭義減少の区間を最大限に延ばして分割したときの区間数。
// valuesは長さが分かるランダムアクセス範囲。lessは既定でstd::less<>。同値の組は転倒に含まない。
// inversion_count(): 現在の転倒数。rotation_inversion_sum(): 全n個の左巡回シフトの転倒数の和。各O(1)。
// left_rotation_counts(): 0回からn-1回の左巡回シフトの転倒数を順に返す。O(n+1)時間・領域。
// swap_adjacent(i): 0始まりの位置iとi+1を交換。O(1)。末尾と先頭の交換は扱わない。
// size()/empty(): 長さ/空か。O(1)。集計値はint64_t。n<=2642246、空構築可、ムーブ元は空。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_CYCLIC_INVERSION_STATISTICS_DEFINED
#define SIRKIT_CYCLIC_INVERSION_STATISTICS_DEFINED

namespace detail
{
inline constexpr int kMaxCyclicInversionLength = 2'642'246;

inline void check_cyclic_inversion_length(auto n)
{
    // n個の転倒数をすべて足した上限 n*n*(n-1)/2 が int64_t に収まる。
    if (n > kMaxCyclicInversionLength)
    {
        throw std::length_error("CyclicInversionStatistics: input too long");
    }
}
} // namespace detail

class CyclicInversionStatistics
{
    std::vector<int> rotation_changes_;
    std::int64_t inversions_ = 0;
    std::int64_t rotation_sum_ = 0;

    // 異なる値が少なければ、値の代表位置だけを整列して添字のマージを省く。
    int count_prefix(int n, std::vector<int> &positions, const auto &less)
    {
        constexpr int kLimit = 512;
        const int budget = std::min(kLimit, n / 128);
        struct Key
        {
            int index, id;
        };
        std::array<Key, kLimit> order;
        // id は発見順、order は比較順。代表位置の挿入後も既存の id は変わらない。
        int used = 0;
        int length = 0;
        for (; length < n; ++length)
        {
            const int i = length;
            // 挿入位置の候補は [0,used]。前半が短い奇数幅でも長い方の幅にそろえて進める。
            int lo = 0;
            for (int span = used + 1; span > 1; span -= span / 2)
            {
                const int step = span / 2;
                lo += less(order[lo + step - 1].index, i) ? step : 0;
            }
            if (lo == used || less(i, order[lo].index))
            {
                if (used == budget)
                {
                    break;
                }
                std::move_backward(order.begin() + lo, order.begin() + used, order.begin() + used + 1);
                order[lo] = {i, used++};
            }
            rotation_changes_[i] = order[lo].id;
        }
        if (length < n / 16)
        {
            return 0;
        }
        // ここからは順位を固定できる。既出の頻度を小さな Fenwick 木で数える。
        std::array<int, kLimit> keys;
        for (int i = 0; i < used; ++i)
        {
            keys[order[i].id] = i;
        }
        std::array<int, kLimit> delta{};
        std::array<int, kLimit + 1> tree{};
        for (int i = 0; i < length; ++i)
        {
            const int key = keys[rotation_changes_[i]];
            ++delta[key];
            int larger = i;
            for (int j = key + 1; j > 0; j &= j - 1)
            {
                larger -= tree[j];
            }
            inversions_ += larger;
            for (int j = key + 1; j <= used; j += j & -j)
            {
                ++tree[j];
            }
        }
        int begin = 0;
        for (int i = 0; i < used; ++i)
        {
            const int end = begin + delta[i];
            delta[i] = length == n ? n - begin - end : begin;
            begin = end;
        }
        if (length == n)
        {
            for (auto &x : rotation_changes_)
            {
                x = delta[keys[x]];
            }
        }
        else
        {
            // 末尾近くで上限を超えても、計数済みの先頭部分を整列済みの一区間として使う。
            positions.resize(n);
            for (int i = 0; i < length; ++i)
            {
                positions[delta[keys[rotation_changes_[i]]]++] = i;
            }
        }
        return length;
    }

    // 連続した区間を隣同士で併合する。入力そのものは動かさず、添字だけを並べる。
    static std::int64_t order_and_count(int prefix, std::vector<int> &order, std::vector<int> &work, const auto &less)
    {
        const int n = static_cast<int>(order.size());
        std::int64_t total = 0;
        std::vector<int> ends;
        constexpr int kMinRun = 24;
        ends.reserve((order.size() + kMinRun - 1) / kMinRun);
        if (prefix > 0)
        {
            ends.push_back(prefix);
        }
        for (int start = prefix; start < n;)
        {
            int end = start + 1;
            if (end < n && less(end, start))
            {
                ++end;
                while (end < n && less(end, end - 1))
                {
                    ++end;
                }
                const std::int64_t length = end - start;
                total += length * (length - 1) / 2;
                std::reverse(order.begin() + start, order.begin() + end);
            }
            else
            {
                while (end < n && !less(end, end - 1))
                {
                    ++end;
                }
            }
            // 短い区間だけ挿入で伸ばし、マージの初期段数を減らす。
            while (end < n && end - start < kMinRun)
            {
                int dest = end;
                while (dest > start && less(end, order[dest - 1]))
                {
                    order[dest] = order[dest - 1];
                    --dest;
                }
                order[dest] = end;
                total += end - dest;
                ++end;
            }
            ends.push_back(end);
            start = end;
        }

        while (ends.size() > 1)
        {
            int start = 0;
            std::size_t next = 0;
            for (std::size_t pair = 0; pair < ends.size(); pair += 2)
            {
                const int middle = ends[pair];
                const int end = pair + 1 < ends.size() ? ends[pair + 1] : middle;
                int i = start;
                int j = middle;
                int dest = start;
                while (i < middle && j < end)
                {
                    // 同値なら左を先に取る。右を取るときだけ、左の残りすべてと転倒する。
                    if (less(order[j], order[i]))
                    {
                        total += middle - i;
                        work[dest++] = order[j++];
                    }
                    else
                    {
                        work[dest++] = order[i++];
                    }
                }
                auto out = std::copy(order.begin() + i, order.begin() + middle, work.begin() + dest);
                std::copy(order.begin() + j, order.begin() + end, out);
                ends[next++] = end;
                start = end;
            }
            ends.resize(next);
            order.swap(work);
        }
        return total;
    }

    template <class Visitor>
    void visit_left_rotations(Visitor visit) const
    {
        auto current = inversions_;
        for (const auto change : rotation_changes_)
        {
            visit(current);
            current += change;
        }
    }

public:
    CyclicInversionStatistics() = default;

    template <class Range, class Compare = std::less<>>
        requires std::ranges::random_access_range<const Range> && std::ranges::sized_range<const Range> && std::indirect_strict_weak_order<Compare, std::ranges::iterator_t<const Range>>
    explicit CyclicInversionStatistics(const Range &values, Compare less = {})
    {
        const auto length = std::ranges::size(values);
        detail::check_cyclic_inversion_length(length);
        const auto count = static_cast<std::size_t>(length);
        const int n = static_cast<int>(count);
        rotation_changes_.resize(count);
        const auto first = std::ranges::begin(values);
        const auto position_less = [&](int a, int b)
        {
            return std::invoke(less, first[a], first[b]);
        };
        std::vector<int> positions;
        const int prefix = n < 256 ? 0 : count_prefix(n, positions, position_less);
        if (prefix < n)
        {
            positions.resize(count);
            std::iota(positions.begin() + prefix, positions.end(), prefix);
            inversions_ += order_and_count(prefix, positions, rotation_changes_, position_less);
            for (std::size_t begin = 0; begin < count;)
            {
                std::size_t end = begin + 1;
                while (end < count && !position_less(positions[begin], positions[end]))
                {
                    ++end;
                }
                // 先頭の値を末尾へ移すと、より大きい値との組が増え、より小さい値との組が減る。
                const int change = n - static_cast<int>(end) - static_cast<int>(begin);
                for (std::size_t i = begin; i < end; ++i)
                {
                    rotation_changes_[static_cast<std::size_t>(positions[i])] = change;
                }
                begin = end;
            }
        }
        visit_left_rotations([&](std::int64_t value)
                             {
                                 rotation_sum_ += value;
                             });
    }

    CyclicInversionStatistics(const CyclicInversionStatistics &) = default;

    CyclicInversionStatistics(CyclicInversionStatistics &&other) noexcept
        : rotation_changes_(std::move(other.rotation_changes_)),
          inversions_(std::exchange(other.inversions_, 0)), rotation_sum_(std::exchange(other.rotation_sum_, 0))
    {
        other.rotation_changes_.clear();
    }

    CyclicInversionStatistics &operator=(CyclicInversionStatistics other) noexcept
    {
        rotation_changes_.swap(other.rotation_changes_);
        std::swap(inversions_, other.inversions_);
        std::swap(rotation_sum_, other.rotation_sum_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return rotation_changes_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return rotation_changes_.empty();
    }

    [[nodiscard]] std::int64_t inversion_count() const noexcept
    {
        return inversions_;
    }

    [[nodiscard]] std::int64_t rotation_inversion_sum() const noexcept
    {
        return rotation_sum_;
    }

    [[nodiscard]] std::vector<std::int64_t> left_rotation_counts() const
    {
        std::vector<std::int64_t> result;
        result.reserve(size());
        visit_left_rotations([&](std::int64_t value)
                             {
                                 result.push_back(value);
                             });
        return result;
    }

    // 値が大きいほど差分は厳密に小さいので、差分だけで大小と同値を判定できる。
    // 隣り合う二つの回転差分の重みは1だけ異なる。
    void swap_adjacent(std::size_t position)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= size() || position + 1 >= size())
        {
            throw std::out_of_range("CyclicInversionStatistics: adjacent positions");
        }
#endif
        const auto first = rotation_changes_[position];
        const auto second = rotation_changes_[position + 1];
        const int difference = (first > second) - (first < second);
        inversions_ += difference;
        rotation_sum_ += static_cast<std::int64_t>(size()) * difference + second - first;
        std::swap(rotation_changes_[position], rotation_changes_[position + 1]);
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


#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
constexpr std::int64_t kMod = 998244353;

std::int64_t power(std::int64_t value, std::int64_t exponent)
{
    std::int64_t result = 1;
    while (exponent > 0)
    {
        if (exponent % 2 != 0)
        {
            result = result * value % kMod;
        }
        value = value * value % kMod;
        exponent /= 2;
    }
    return result;
}
}

int main()
{
    std::int64_t n{};
    int query_count{};
    verify_in >> n >> query_count;
    std::vector<int> values(static_cast<std::size_t>(n));
    for (auto &value : values)
    {
        verify_in >> value;
    }
    sirkit::CyclicInversionStatistics counts(values);
    const auto inv_n = power(n, kMod - 2);
    const auto total_pairs = n * (n - 1) / 2 % kMod;
    for (int query = 0; query < query_count; ++query)
    {
        std::size_t position{};
        std::int64_t steps{};
        verify_in >> position >> steps;
        counts.swap_adjacent(position - 1);

        const auto histories = power(n - 1, steps);
        const bool reversed = steps % 2 != 0;
        const auto sign = reversed ? kMod - 1 : 1;
        const auto common = (histories - sign + kMod) % kMod * inv_n % kMod;
        auto result = (common * (counts.rotation_inversion_sum() % kMod) + sign * (counts.inversion_count() % kMod)) % kMod;
        if (reversed)
        {
            result = (histories * total_pairs % kMod - result + kMod) % kMod;
        }
        verify_out << result << '\n';
    }
}
