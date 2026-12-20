#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 44e7f5fa9bee76e0c0a96fef14ed92d8274d1e4c75119cbda1bc564e55ee200e
// Verify: https://atcoder.jp/contests/abc346/tasks/abc346_f
// Submission: https://atcoder.jp/contests/abc346/submissions/81517005

// Library: String/Repeated_Subsequence.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（周期列での照会）: https://atcoder.jp/contests/abc346/tasks/abc346_f
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/repeated_subsequence.md
//
// API一覧
// RepeatedSubsequenceIndex(cycle): 各バイトの出現位置を記録。O(n+256)時間・領域、nはcycleの長さ。コピーは独立し、移動元は空。
// contains_expanded(copies,target,repetitions): cycleをcopies回並べた列に、targetの各バイトをその場でrepetitions個に増やした部分列があるか。
// max_repetition(copies,target,limit): 条件を満たす0以上limit以下の最大repetitions。limit既定はUINT64_MAX、空targetはlimit。
// max_repetitionは頻出バイトの照会を64バイト単位でまとめる。追加領域はO(1+target.size())。
// 空列・0回の照会可。回数はuint64_t。繰り返した文字列を実体化しない。
// mをtargetの長さとし、contains_expandedはO(1+m*log(n+2))、max_repetitionはO(1+m*log(n+2)*log(limit+2))時間。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_REPEATED_SUBSEQUENCE_DEFINED
#define SIRKIT_REPEATED_SUBSEQUENCE_DEFINED

class RepeatedSubsequenceIndex
{
    using Count = std::uint64_t;
    std::array<std::vector<std::size_t>, 256> positions_;

    // 64バイトの区間より前の出現数と、区間内の出現位置。
    struct Block
    {
        Count before = 0;
        Count mask = 0;
    };
    using Ranks = std::array<std::vector<Block>, 256>;

    [[nodiscard]] Count rank(unsigned char byte, std::size_t offset, const Ranks *ranks) const
    {
        if (ranks && !(*ranks)[byte].empty())
        {
            const auto &block = (*ranks)[byte][offset / 64];
            const Count mask = (Count{1} << (offset % 64)) - 1;
            return block.before + static_cast<Count>(std::popcount(block.mask & mask));
        }
        const auto &positions = positions_[byte];
        return static_cast<Count>(std::lower_bound(positions.begin(), positions.end(), offset) - positions.begin());
    }

public:
    explicit RepeatedSubsequenceIndex(std::string_view cycle)
    {
        for (std::size_t i = 0; i < cycle.size(); ++i)
        {
            positions_[static_cast<unsigned char>(cycle[i])].push_back(i);
        }
    }

    RepeatedSubsequenceIndex(const RepeatedSubsequenceIndex &) = default;

    RepeatedSubsequenceIndex(RepeatedSubsequenceIndex &&other) noexcept
    {
        positions_.swap(other.positions_);
    }

    RepeatedSubsequenceIndex &operator=(RepeatedSubsequenceIndex other) noexcept
    {
        positions_.swap(other.positions_);
        return *this;
    }

    [[nodiscard]] bool contains_expanded(Count copies, std::string_view target, Count repetitions) const
    {
        if (repetitions == 0 || target.empty())
        {
            return true;
        }
        return fits(copies, target, repetitions, nullptr);
    }

private:
    [[nodiscard]] bool fits(Count copies, std::string_view target, Count repetitions, const Ranks *ranks) const
    {
        Count copy = 0;
        std::size_t offset = 0;
        for (const char byte : target)
        {
            const auto &positions = positions_[static_cast<unsigned char>(byte)];
            if (positions.empty())
            {
                return false;
            }
            const Count frequency = positions.size();
            const Count start = rank(static_cast<unsigned char>(byte), offset, ranks);
            Count advance = (repetitions - 1) / frequency;
            const Count remainder = (repetitions - 1) % frequency;
            const Count available = frequency - start;
            // 周期内の出現番号と周期を分け、回数と文字列長の積を取らない。
            const bool wrap = remainder >= available;
            advance += wrap;
            const Count position = wrap ? remainder - available : start + remainder;
            if (advance >= copies - copy)
            {
                return false;
            }
            copy += advance;
            offset = positions[static_cast<std::size_t>(position)] + 1;
        }
        return true;
    }

public:
    [[nodiscard]] Count max_repetition(Count copies, std::string_view target,
                                       Count limit = std::numeric_limits<Count>::max()) const
    {
        if (target.empty())
        {
            return limit;
        }
        if (copies == 0 || limit == 0)
        {
            return 0;
        }
        std::array<Count, 256> needed{};
        for (const char byte : target)
        {
            ++needed[static_cast<unsigned char>(byte)];
        }
        Count high = limit;
        Count largest = 0;
        for (std::size_t byte = 0; byte < needed.size(); ++byte)
        {
            if (needed[byte] == 0)
            {
                continue;
            }
            const Count frequency = positions_[byte].size();
            largest = std::max(largest, frequency);
            if (frequency <= std::numeric_limits<Count>::max() / copies)
            {
                high = std::min(high, frequency * copies / needed[byte]);
            }
        }
        if (contains_expanded(copies, target, high))
        {
            return high;
        }
        if (target.size() < 64 || high < 8)
        {
            return search(copies, target, 0, high - 1, nullptr);
        }
        std::size_t length = 0;
        for (const auto &list : positions_)
        {
            length += list.size();
        }
        Count low = 0;
        --high;
        narrow_bounds(copies, target.size(), needed, largest, low, high);
        Ranks ranks;
        // offset が周期末尾ちょうどのときも引けるようにする。
        const auto blocks = length / 64 + 1;
        for (std::size_t byte = 0; byte < needed.size(); ++byte)
        {
            // 表の初期化と出現位置の走査を、目標中の出現数に比例する範囲に抑える。
            if (needed[byte] < (blocks + 3) / 4 || positions_[byte].size() < 16 ||
                positions_[byte].size() / 16 > needed[byte])
            {
                continue;
            }
            auto &table = ranks[byte];
            table.resize(blocks);
            for (const auto pos : positions_[byte])
            {
                table[pos / 64].mask |= Count{1} << (pos % 64);
            }
            Count before = 0;
            for (auto &block : table)
            {
                block.before = before;
                before += static_cast<Count>(std::popcount(block.mask));
            }
        }
        return search(copies, target, low, high, &ranks);
    }

private:
    void narrow_bounds(Count copies, Count size, const std::array<Count, 256> &needed,
                       Count largest, Count &low, Count &high) const
    {
        // 1バイト分の照合で進む周期数は (mid-1)/frequency またはその次の整数。
        // 探索範囲が広いうちは、出現順を調べずに上下界だけで絞れることが多い。
        while (high - low > largest)
        {
            const Count mid = low + (high - low) / 2;
            Count remaining = copies;
            for (std::size_t byte = 0; byte < needed.size(); ++byte)
            {
                if (needed[byte] == 0)
                {
                    continue;
                }
                const Count steps = (mid - 1) / positions_[byte].size();
                if (steps > (remaining - 1) / needed[byte])
                {
                    remaining = 0;
                    break;
                }
                remaining -= steps * needed[byte];
            }
            if (remaining == 0)
            {
                high = mid - 1;
            }
            else if (remaining > size)
            {
                low = mid;
            }
            else
            {
                // 反復数を最大頻度ぶん変えると、各商が少なくとも1ずつ変わる。
                low = mid - std::min(mid - low, largest);
                high = mid + std::min(high - mid, largest - 1);
                break;
            }
        }
    }

    [[nodiscard]] Count search(Count copies, std::string_view target, Count low, Count high, const Ranks *ranks) const
    {
        while (low < high)
        {
            const Count distance = high - low;
            const Count mid = low + distance / 2 + distance % 2;
            if (fits(copies, target, mid, ranks))
            {
                low = mid;
            }
            else
            {
                high = mid - 1;
            }
        }
        return low;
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
#include <string>

int main()
{
    std::uint64_t copies{};
    std::string cycle, target;
    verify_in >> copies >> cycle >> target;
    const sirkit::RepeatedSubsequenceIndex index(cycle);
    verify_out << index.max_repetition(copies, target) << '\n';
}
