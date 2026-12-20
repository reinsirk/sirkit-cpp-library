#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: bdcdc58897f09e5e679adeacc2c8834911652b3902d637cef329b8992b720ea7
// Verify: https://judge.yosupo.jp/problem/static_range_count_distinct
// Submission: https://judge.yosupo.jp/submission/424983

// Library: Algorithm/Offline_Distinct_Count.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（最終出現位置とFenwick Tree）: https://img.atcoder.jp/abc174/editorial.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/offline_distinct_count.md
//
// API一覧
// DistinctCountQuery{left,right}: 0始まりの半開区間[left,right)。0<=left<=right<=N。
// offline_distinct_count(values,queries): 区間内の値の種類数をクエリ順に返す。値は符号付き64ビット全域。
// 空区間は0。O((N+Q) log(N+2))時間・O(N+Q)領域。検査有効時、無効な区間はstd::out_of_range。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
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
#ifndef SIRKIT_OFFLINE_DISTINCT_COUNT_DEFINED
#define SIRKIT_OFFLINE_DISTINCT_COUNT_DEFINED

struct DistinctCountQuery
{
    std::size_t left;
    std::size_t right;
};

namespace detail
{
inline bool CanPackDistinctPositions(std::uint64_t span, std::size_t size) noexcept
{
    return span <= std::numeric_limits<std::uint32_t>::max() && size <= std::numeric_limits<std::uint32_t>::max();
}

inline void SortDistinctPositions(std::vector<std::uint64_t> &ordered, std::uint64_t span)
{
    if (ordered.size() < 1024)
    {
        std::sort(ordered.begin(), ordered.end());
        return;
    }
    constexpr unsigned kBits = 10;
    constexpr unsigned kBuckets = 1U << kBits;
    constexpr unsigned kMask = kBuckets - 1;
    const auto bits = std::bit_width(span);
    std::vector<std::uint64_t> buffer(ordered.size());
    // 入力は添字順なので、安定な基数ソートでは値を表す上位32ビットだけを使えばよい。
    for (unsigned shift = 32; shift < 32 + bits; shift += kBits)
    {
        std::array<std::uint32_t, kBuckets> positions{};
        for (const auto entry : ordered)
        {
            ++positions[(entry >> shift) & kMask];
        }
        std::uint32_t offset = 0;
        for (auto &position : positions)
        {
            offset += std::exchange(position, offset);
        }
        for (const auto entry : ordered)
        {
            buffer[positions[(entry >> shift) & kMask]++] = entry;
        }
        ordered.swap(buffer);
    }
}

inline std::vector<std::size_t> DistinctPreviousPositions(std::span<const std::int64_t> values)
{
    const auto n = values.size();
    std::vector<std::size_t> previous(n, n);
    auto minimum = values.front(), maximum = minimum;
    for (auto x : values)
    {
        minimum = std::min(minimum, x);
        maximum = std::max(maximum, x);
    }
    // 符号なしの差で、INT64_MINからINT64_MAXまでの幅も表せる。
    const auto key = [low = static_cast<std::uint64_t>(minimum)](std::int64_t value)
    {
        return static_cast<std::uint64_t>(value) - low;
    };
    const auto span = key(maximum);
    if (span < n)
    {
        std::vector<std::size_t> last(static_cast<std::size_t>(span) + 1, n);
        for (std::size_t i = 0; i < n; ++i)
        {
            previous[i] = std::exchange(last[static_cast<std::size_t>(key(values[i]))], i);
        }
        return previous;
    }
    // 値域が広くても種類が少なければ、小さな表で直前の位置が求まる。
    // 探索は各値5回まで。衝突が集中したら、列全体を従来通り整列する。
    constexpr unsigned kSlotBits = 12;
    constexpr std::size_t kSlots = 1U << kSlotBits;
    if (n >= kSlots)
    {
        std::vector<std::size_t> slots(kSlots, n);
        std::size_t i = 0;
        for (; i < n; ++i)
        {
            const auto hash = key(values[i]) * std::uint64_t{0x9e3779b97f4a7c15ULL};
            auto slot = static_cast<std::size_t>(hash >> (64 - kSlotBits));
            int probes = 0;
            while (slots[slot] != n && values[slots[slot]] != values[i])
            {
                if (++probes == 5) break;
                slot = (slot + 1) % kSlots;
            }
            if (probes == 5) break;
            previous[i] = std::exchange(slots[slot], i);
        }
        if (i == n) return previous;
        // 途中まで書いた値は正しい。初出位置の n も変わっていない。
    }
    if (CanPackDistinctPositions(span, n))
    {
        std::vector<std::uint64_t> ordered(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            ordered[i] = (key(values[i]) << 32) | i;
        }
        SortDistinctPositions(ordered, span);
        for (std::size_t i = 1; i < n; ++i)
        {
            if ((ordered[i - 1] >> 32) == (ordered[i] >> 32))
            {
                previous[static_cast<std::uint32_t>(ordered[i])] = static_cast<std::uint32_t>(ordered[i - 1]);
            }
        }
        return previous;
    }

    // 値の幅または添字が32ビットに収まらなければ、元の型のまま整列する。
    std::vector<std::pair<std::int64_t, std::size_t>> ordered(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        ordered[i] = {values[i], i};
    }
    std::sort(ordered.begin(), ordered.end());
    for (std::size_t i = 1; i < n; ++i)
    {
        if (ordered[i - 1].first == ordered[i].first)
        {
            previous[ordered[i].second] = ordered[i - 1].second;
        }
    }
    return previous;
}

// 右端ごとの連結リストを未回答の answer[id] に置く。
// 1語に収まる場合は左端も同居させ、照会時のランダムアクセスを減らす。
struct DistinctQueryLinks
{
    const bool packed;

    DistinctQueryLinks(std::size_t length, std::size_t count)
        : packed(std::numeric_limits<std::size_t>::digits >= 64 && CanPackDistinctPositions(length, count))
    {
    }

    std::size_t encode(std::size_t left, std::size_t next) const
    {
        return packed ? static_cast<std::size_t>((std::uint64_t{left} << 32) | next) : next;
    }

    std::pair<std::size_t, std::size_t> decode(std::size_t link, const DistinctCountQuery &query) const
    {
        if (packed) return {std::uint64_t{link} >> 32, static_cast<std::uint32_t>(link)};
        return {query.left, link};
    }
};
} // namespace detail

inline std::vector<std::size_t> offline_distinct_count(std::span<const std::int64_t> values,
                                                       std::span<const DistinctCountQuery> queries)
{
    std::size_t n = 0;
    for (const auto &[left, right] : queries)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > values.size())
        {
            throw std::out_of_range("offline_distinct_count: query range");
        }
#endif
        if (left != right)
        {
            n = std::max(n, right);
        }
    }
    const auto no_query = queries.size();
    std::vector<std::size_t> answer(no_query);
    if (n == 0)
    {
        return answer;
    }

    const auto previous = detail::DistinctPreviousPositions(values.first(n));
    // 各右端での最新位置が1語に収まるなら、区間ごとに直接数える。
    if (n <= 64)
    {
        std::array<std::uint64_t, 65> latest;
        latest[0] = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            latest[i + 1] = latest[i] | (std::uint64_t{1} << i);
            if (previous[i] != n) latest[i + 1] &= ~(std::uint64_t{1} << previous[i]);
        }
        for (std::size_t id = 0; id < no_query; ++id)
        {
            const auto [l, r] = queries[id];
            if (l != r) answer[id] = std::popcount(latest[r] >> l);
        }
        return answer;
    }
    const detail::DistinctQueryLinks links(n, no_query);
    std::vector<std::size_t> head(n, no_query);
    for (std::size_t id = 0; id < no_query; ++id)
    {
        const auto &[left, right] = queries[id];
        if (left != right)
        {
            const auto next = std::exchange(head[right - 1], id);
            answer[id] = links.encode(left, next);
        }
    }

    // 各位置は一度だけ最新でなくなる。64位置を1語にまとめ、
    // Fenwick木には語ごとの印の個数を入れる。
    const auto words = (n - 1) / 64 + 1;
    std::vector<std::uint64_t> marks(words);
    std::vector<std::size_t> tree(words);
    std::size_t total = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto old = previous[i];
        if (old == n)
        {
            ++total;
        }
        else
        {
            marks[old / 64] |= std::uint64_t{1} << (old % 64);
            for (auto word = old / 64; word < words; word |= word + 1)
            {
                ++tree[word];
            }
        }
        for (auto id = head[i]; id != no_query;)
        {
            const auto [left, next] = links.decode(answer[id], queries[id]);
            const auto mask = (std::uint64_t{1} << (left % 64)) - 1;
            std::size_t outside = std::popcount(marks[left / 64] & mask);
            for (auto word = left / 64; word != 0; word &= word - 1)
            {
                outside += tree[word - 1];
            }
            answer[id] = total + outside - left;
            id = next;
        }
    }
    return answer;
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

// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions) || dimensions[1] == 0)
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    std::vector<std::uint32_t> fields(n);
    if (!input.read(fields))
    {
        return 0;
    }
    const std::vector<std::int64_t> values(fields.begin(), fields.end());
    constexpr std::size_t kBatch = 1024;
    // 短い列なら前処理を繰り返す費用が小さいので、照会をまとめて出力する。
    const bool emit_by_batch = n <= 32;
    std::array<std::uint32_t, 2 * kBatch> buffer;
    std::vector<sirkit::DistinctCountQuery> queries;
    queries.reserve(emit_by_batch ? std::min<std::size_t>(q, kBatch) : q);
    const auto emit = [&]
    {
        for (const auto count : sirkit::offline_distinct_count(values, queries))
        {
            verify_out << count << '\n';
        }
    };
    for (std::size_t remaining = q; remaining != 0;)
    {
        const auto count = std::min(kBatch, remaining);
        const auto block = std::span(buffer).first(2 * count);
        if (!input.read(block))
        {
            return 0;
        }
        for (std::size_t i = 0; i < block.size(); i += 2)
        {
            queries.push_back({block[i], block[i + 1]});
        }
        if (emit_by_batch)
        {
            emit();
            queries.clear();
        }
        remaining -= count;
    }
    if (!emit_by_batch)
    {
        emit();
    }
}
