#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/majority_voting

// Library: DataStructure/Range_Majority.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: DataStructure/Range_Majority.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_majority.md
//
// API一覧
// RangeMajoritySet<T>{position,value}: 指定位置の値を置き換える。
// RangeMajorityQuery{left,right}: 半開区間[left,right)の過半数を問い合わせる。
// RangeMajorityOperation<T>: 上の2操作を保持するstd::variant。
// range_majority_queries(values,operations): 操作を順に適用し、問い合わせの答えだけを順番に返す。
// 区間長の半分を超える値を返し、空区間や該当する値がなければnullopt。元のvaluesは変更しない。
// 要素数n、操作数q、更新数u。n+u≤2^32−1。時間O((n+q)log(n+u+2))、領域O(n+q)。
// 計算量は値のコピー・比較をO(1)と数える。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_MAJORITY_DEFINED
#define SIRKIT_RANGE_MAJORITY_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckRangeMajorityCapacity(std::size_t n, std::size_t updates, std::size_t location_limit,
                                       std::size_t candidate_limit)
{
    if (n > std::min(location_limit, candidate_limit / 2))
    {
        throw std::length_error("range_majority_queries: sequence too large");
    }
    if (updates > location_limit - n)
    {
        throw std::length_error("range_majority_queries: too many updates");
    }
}
} // namespace detail

template <class T>
struct RangeMajoritySet
{
    std::size_t position;
    T value;
};

struct RangeMajorityQuery
{
    std::size_t left, right;
};

template <class T>
using RangeMajorityOperation = std::variant<RangeMajoritySet<T>, RangeMajorityQuery>;

template <class T>
std::vector<std::optional<T>> range_majority_queries(
    const std::vector<T> &values, std::span<const std::type_identity_t<RangeMajorityOperation<T>>> operations)
{
    using Index = std::uint32_t;
    struct Location
    {
        T value;
        Index position, event;
    };
    struct Vote
    {
        Index group = 0;
        Index balance = 0;
    };
    const auto n = values.size();
    constexpr auto kMaxIndex = std::numeric_limits<Index>::max();
    std::vector<Location> locations;
    std::vector<Vote> candidates;
    const auto capacity = std::min<std::size_t>(kMaxIndex, locations.max_size());

    std::size_t updates = 0;
    for (const auto &operation : operations)
    {
        updates += std::holds_alternative<RangeMajoritySet<T>>(operation);
    }
    detail::CheckRangeMajorityCapacity(n, updates, capacity, candidates.max_size());
    locations.reserve(n + updates);
    for (std::size_t i = 0; i < n; ++i)
    {
        locations.emplace_back(values[i], static_cast<Index>(i), static_cast<Index>(i));
    }
    for (const auto &operation : operations)
    {
        if (const auto *set = std::get_if<RangeMajoritySet<T>>(&operation))
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (set->position >= n)
            {
                throw std::out_of_range("range_majority_queries: invalid position");
            }
#endif
            locations.emplace_back(set->value, static_cast<Index>(set->position),
                                   static_cast<Index>(locations.size()));
        }
#ifndef SKIP_RUNTIME_CHECKS
        else
        {
            const auto [left, right] = std::get<RangeMajorityQuery>(operation);
            if (left > right || right > n)
            {
                throw std::out_of_range("range_majority_queries: invalid interval");
            }
        }
#endif
    }
    // 同じ値の中だけ位置順が必要。負の整数も符号なしのビット列でまとめられる。
    const auto sort_locations = [&]
    {
        if constexpr (std::is_integral_v<T> && sizeof(T) <= 4)
        {
            if (locations.size() >= 4096)
            {
                const auto bits = std::bit_width(static_cast<Index>(n - 1));
                const auto key = [bits](const Location &p)
                {
                    return (static_cast<std::uint64_t>(static_cast<Index>(p.value)) << bits) | p.position;
                };
                // 全座標で共通の桁は安定整列しても順序が変わらない。
                const auto first = key(locations.front());
                std::uint64_t varying = 0;
                for (const auto &p : locations)
                {
                    varying |= first ^ key(p);
                }
                std::vector<Location> buffer(locations.size());
                for (unsigned shift = 0; shift < 64; shift += 11)
                {
                    if (((varying >> shift) & 2047) == 0)
                    {
                        continue;
                    }
                    const auto digit = [&](const Location &p)
                    {
                        return (key(p) >> shift) & 2047;
                    };
                    Index offsets[2048]{};
                    for (const auto &p : locations)
                    {
                        ++offsets[digit(p)];
                    }
                    Index total = 0;
                    for (auto &offset : offsets)
                    {
                        const auto count = offset;
                        offset = total;
                        total += count;
                    }
                    for (const auto &p : locations)
                    {
                        buffer[offsets[digit(p)]++] = p;
                    }
                    locations.swap(buffer);
                }
                return;
            }
        }
        std::sort(locations.begin(), locations.end(), [](const Location &a, const Location &b)
        {
            return a.value == b.value ? a.position < b.position : a.value < b.value;
        });
    };
    if (updates != 0 || !std::is_sorted(values.begin(), values.end()))
    {
        sort_locations();
    }

    const auto combine = [](Vote a, Vote b) -> Vote
    {
        if (a.group == b.group)
        {
            return {a.group, a.balance + b.balance};
        }
        return a.balance > b.balance ? Vote{a.group, a.balance - b.balance} : Vote{b.group, b.balance - a.balance};
    };

    // 初期値と更新ごとに別の座標を与え、各位置で有効な座標は常に一つだけにする。
    std::vector<Index> replacement(updates), current(n), group_of(locations.size());
    std::vector<std::uint64_t> active(locations.size() / 64 + 1);
    std::vector<Index> counts(active.size());
    std::vector<Index> group_begin;
    candidates.resize(2 * n);
    for (std::size_t i = 0; i < locations.size(); ++i)
    {
        const auto &[value, position, event] = locations[i];
        if (i == 0 || locations[i - 1].value != value)
        {
            group_begin.push_back(static_cast<Index>(i));
        }
        const auto group = static_cast<Index>(group_begin.size() - 1);
        group_of[i] = group;
        if (event < n)
        {
            current[position] = static_cast<Index>(i);
            candidates[n + position] = {group, 1};
            active[i / 64] |= std::uint64_t{1} << (i % 64);
        }
        else
        {
            replacement[event - n] = static_cast<Index>(i);
        }
    }
    group_begin.push_back(static_cast<Index>(locations.size()));

    for (auto i = n; i > 1;)
    {
        --i;
        candidates[i] = combine(candidates[2 * i], candidates[2 * i + 1]);
    }
    for (std::size_t i = 0; i < counts.size(); ++i)
    {
        counts[i] += std::popcount(active[i]);
        const auto parent = i | (i + 1);
        if (parent < counts.size())
        {
            counts[parent] += counts[i];
        }
    }

    const auto modify = [&]<bool Add>(std::size_t index)
    {
        active[index / 64] ^= std::uint64_t{1} << (index % 64);
        for (index /= 64; index < counts.size(); index |= index + 1)
        {
            if constexpr (Add)
            {
                ++counts[index];
            }
            else
            {
                --counts[index];
            }
        }
    };
    const auto prefix_count = [&](std::size_t end)
    {
        const auto mask = (std::uint64_t{1} << (end % 64)) - 1;
        Index count = std::popcount(active[end / 64] & mask);
        end /= 64;
        for (; end != 0; end &= end - 1)
        {
            count += counts[end - 1];
        }
        return count;
    };

    std::vector<std::optional<T>> result;
    std::size_t update_id = 0;
    result.reserve(operations.size() - updates);
    for (const auto &operation : operations)
    {
        if (const auto *set = std::get_if<RangeMajoritySet<T>>(&operation))
        {
            auto &slot = current[set->position];
            const auto next = replacement[update_id++];
            if (group_of[slot] == group_of[next])
            {
                continue;
            }
            modify.template operator()<false>(slot);
            modify.template operator()<true>(next);
            slot = next;

            auto i = n + set->position;
            candidates[i] = {group_of[slot], 1};
            for (i /= 2; i != 0; i /= 2)
            {
                const auto vote = combine(candidates[2 * i], candidates[2 * i + 1]);
                if (vote.balance == candidates[i].balance && vote.group == candidates[i].group)
                {
                    break;
                }
                candidates[i] = vote;
            }
            continue;
        }

        const auto [left, right] = std::get<RangeMajorityQuery>(operation);
        Vote candidate;
        // 異なる値を対にして消しても、過半数の値は消え切らない。
        for (auto a = left + n, b = right + n; a < b; a /= 2, b /= 2)
        {
            if (a % 2 != 0)
            {
                candidate = combine(candidate, candidates[a++]);
            }
            if (b % 2 != 0)
            {
                candidate = combine(candidate, candidates[--b]);
            }
        }
        if (candidate.balance == 0)
        {
            result.emplace_back(std::nullopt);
            continue;
        }

        const auto begin = locations.begin() + group_begin[candidate.group];
        const auto end = locations.begin() + group_begin[static_cast<std::size_t>(candidate.group) + 1];
        const auto half = (right - left) / 2;
        if (candidate.balance <= half)
        {
            if (static_cast<std::size_t>(end - begin) <= half)
            {
                result.emplace_back(std::nullopt);
                continue;
            }
            const auto position_less = [](const Location &coordinate, std::size_t position)
            {
                return coordinate.position < position;
            };
            const auto a = static_cast<std::size_t>(std::lower_bound(begin, end, left, position_less) - locations.begin());
            const auto b = static_cast<std::size_t>(std::lower_bound(begin, end, right, position_less) - locations.begin());
            if (prefix_count(b) - prefix_count(a) <= half)
            {
                result.emplace_back(std::nullopt);
                continue;
            }
        }
        result.emplace_back(begin->value);
    }
    return result;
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


#include <cstddef>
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
    std::vector<RangeMajorityOperation<int>> operations;
    operations.reserve(q);
    for (int i = 0; i < q; ++i)
    {
        int type = 0;
        verify_in >> type;
        if (type == 0)
        {
            std::size_t position = 0;
            int value = 0;
            verify_in >> position >> value;
            operations.emplace_back(RangeMajoritySet<int>{position, value});
        }
        else
        {
            std::size_t left = 0, right = 0;
            verify_in >> left >> right;
            operations.emplace_back(RangeMajorityQuery{left, right});
        }
    }
    for (const auto &answer : range_majority_queries(values, operations))
    {
        verify_out << answer.value_or(-1) << '\n';
    }
}
