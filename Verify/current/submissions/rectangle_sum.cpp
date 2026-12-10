#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 4403b5a31aac4ffe40e081177ec09044daad08f447da6fe7aef10662cf68c8ce
// Verify: https://judge.yosupo.jp/problem/rectangle_sum
// Submission: https://judge.yosupo.jp/submission/422834

// Library: Geometry/Rectangle_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://ei1333.github.io/library/other/static-point-add-rectangle-sum.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rectangle_sum.md
//
// API一覧
// RectangleSumPoint{x,y,weight}: 重み付きの格子点。座標・重みは符号付き64ビット。同じ座標の点も個別に加算。
// RectangleSumQuery{left,bottom,right,top}: 半開長方形[left,right)×[bottom,top)。空なら和は0。
// rectangle_sum(points,queries): 各長方形内の和をクエリ順に返す。O((N+Q) log(N+Q+1))時間・O(N+Q)領域。
// 和は2^64を法とし、符号付き64ビットに対応させて返す。検査有効時、左右または上下が逆ならstd::invalid_argument。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RECTANGLE_SUM_DEFINED
#define SIRKIT_RECTANGLE_SUM_DEFINED

struct RectangleSumPoint
{
    std::int64_t x;
    std::int64_t y;
    std::int64_t weight;
};

struct RectangleSumQuery
{
    std::int64_t left;
    std::int64_t bottom;
    std::int64_t right;
    std::int64_t top;
};

namespace detail
{
inline std::size_t CheckedRectangleSumEventCount(std::size_t queries, std::size_t capacity)
{
    if (queries > capacity / 2)
    {
        throw std::length_error("rectangle_sum: query count");
    }
    return 2 * queries;
}

template <class Record, class Key>
void SortRectangleCoordinates(std::vector<Record> &records, Key key)
{
    if (records.size() < 4096)
    {
        std::ranges::sort(records, {}, key);
        return;
    }
    if (std::ranges::is_sorted(records, {}, key))
    {
        return;
    }
    const auto bounds = std::ranges::minmax_element(records, {}, key);
    const auto origin = static_cast<std::uint64_t>(std::invoke(key, *bounds.min));
    const auto span = static_cast<std::uint64_t>(std::invoke(key, *bounds.max)) - origin;
    const auto width = std::bit_width(span);

    // 座標の最小値を原点とし、全要素で共通の上位桁を処理しない。
    constexpr unsigned digit_bits = 8;
    constexpr std::size_t buckets = std::size_t{1} << digit_bits;
    std::vector<Record> buffer(records.size());
    for (unsigned shift = 0; shift < width; shift += digit_bits)
    {
        const auto digit = [&](const Record &item)
        {
            return ((static_cast<std::uint64_t>(std::invoke(key, item)) - origin) >> shift) & (buckets - 1);
        };
        std::array<std::size_t, buckets> offsets{};
        for (const auto &item : records)
        {
            ++offsets[digit(item)];
        }
        std::size_t position = 0;
        for (auto &offset : offsets)
        {
            const auto count = offset;
            offset = position;
            position += count;
        }
        for (const auto &item : records)
        {
            buffer[offsets[digit(item)]++] = item;
        }
        records.swap(buffer);
    }
}

template <class Coordinate>
class RectangleRanks
{
public:
    explicit RectangleRanks(std::span<const Coordinate> sorted) : keys_(sorted)
    {
        constexpr unsigned digits = 12;
        if (keys_.size() < (std::size_t{1} << digits))
        {
            return;
        }
        const auto span = offset(keys_.back());
        const auto width = std::bit_width(span);
        shift_ = width > digits ? static_cast<unsigned>(width - digits) : 0;
        const auto last = static_cast<std::size_t>(span >> shift_);
        cuts_.resize(last + 2);
        std::size_t i = 0;
        for (std::size_t bucket = 0; bucket <= last; ++bucket)
        {
            const auto left = static_cast<std::uint64_t>(bucket) << shift_;
            // 最終バケットの左端も最大座標以下。
            while (offset(keys_[i]) < left)
            {
                ++i;
            }
            cuts_[bucket] = i;
        }
        cuts_.back() = keys_.size();
    }

    [[nodiscard]] std::size_t lower(std::int64_t bound) const
    {
        auto first = keys_.begin(), last = keys_.end();
        if (!cuts_.empty())
        {
            if (bound <= keys_.front())
            {
                return 0;
            }
            if (keys_.back() < bound)
            {
                return keys_.size();
            }
            const auto bucket = static_cast<std::size_t>(offset(bound) >> shift_);
            first += cuts_[bucket];
            last = keys_.begin() + cuts_[bucket + 1];
        }
        return static_cast<std::size_t>(std::lower_bound(first, last, bound) - keys_.begin());
    }

private:
    [[nodiscard]] std::uint64_t offset(std::int64_t key) const noexcept
    {
        return static_cast<std::uint64_t>(key) - static_cast<std::uint64_t>(keys_.front());
    }

    std::span<const Coordinate> keys_;
    std::vector<std::size_t> cuts_;
    unsigned shift_ = 0;
};

// 各段で8区間をまとめ、ブロック内の先頭からの和を保持する。
class RectangleSweepSums
{
    static constexpr std::size_t kRadix = 8;
    using Block = std::array<std::uint64_t, kRadix>;
    std::array<std::size_t, std::numeric_limits<std::size_t>::digits / 3 + 1> starts_{};
    std::size_t height_ = 0;
    std::vector<Block> tree_;

public:
    explicit RectangleSweepSums(std::size_t length)
    {
        std::size_t blocks = 0;
        for (; length != 0; length /= kRadix)
        {
            starts_[height_++] = blocks;
            blocks += length / kRadix + 1;
        }
        tree_.resize(blocks);
    }

    void add(std::size_t position, std::uint64_t weight) noexcept
    {
        for (std::size_t level = 0; level < height_; ++level)
        {
            auto &block = tree_[starts_[level] + position / kRadix];
            const auto index = position % kRadix;
            for (std::size_t i = 0; i < kRadix; ++i)
            {
                block[i] += index < i ? weight : 0;
            }
            position /= kRadix;
        }
    }

    [[nodiscard]] std::uint64_t sum(std::size_t left, std::size_t right) const noexcept
    {
        std::uint64_t weight = 0;
        for (std::size_t level = 0; level < height_ && left != right; ++level)
        {
            const auto start = starts_[level];
            weight += tree_[start + right / kRadix][right % kRadix] -
                      tree_[start + left / kRadix][left % kRadix];
            left /= kRadix;
            right /= kRadix;
        }
        return weight;
    }
};

template <class Coordinate, class Index>
std::vector<std::int64_t> SumRectangles(std::span<const RectangleSumPoint> points,
                                       std::span<const RectangleSumQuery> queries)
{
    struct CompactPoint
    {
        Coordinate x, y;
        std::int64_t weight;
    };
    using StoredPoint = std::conditional_t<std::same_as<Coordinate, std::int64_t>, RectangleSumPoint, CompactPoint>;
    auto ordered = [&]
    {
        if constexpr (std::same_as<StoredPoint, RectangleSumPoint>)
        {
            return std::vector(points.begin(), points.end());
        }
        else
        {
            std::vector<StoredPoint> result;
            result.reserve(points.size());
            for (const auto &[x, y, weight] : points)
            {
                result.push_back({static_cast<Coordinate>(x), static_cast<Coordinate>(y), weight});
            }
            return result;
        }
    }();
    SortRectangleCoordinates(ordered, &StoredPoint::y);
    std::vector<Coordinate> ys;
    ys.reserve(ordered.size());
    for (auto &point : ordered)
    {
        if (ys.empty() || ys.back() != point.y)
        {
            ys.push_back(point.y);
        }
        // 元のyはysに保持し、走査時に使う添字をコピー側へ格納する。
        point.y = static_cast<Coordinate>(ys.size() - 1);
    }
    const RectangleRanks<Coordinate> ranks(ys);

    struct Event
    {
        Coordinate x;
        Index begin;
        Index end;
        Index id_and_side;
    };
    std::vector<Event> events;
    events.reserve(CheckedRectangleSumEventCount(queries.size(), events.max_size()));
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto &[left, bottom, right, top] = queries[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || bottom > top)
        {
            throw std::invalid_argument("rectangle_sum: reversed rectangle");
        }
#endif
        if (left == right || bottom == top)
        {
            continue;
        }
        const auto begin = ranks.lower(bottom);
        const auto end = ranks.lower(top);
        if (begin == end)
        {
            continue;
        }
        events.push_back({static_cast<Coordinate>(left), static_cast<Index>(begin), static_cast<Index>(end),
                          static_cast<Index>(2 * i)});
        events.push_back({static_cast<Coordinate>(right), static_cast<Index>(begin), static_cast<Index>(end),
                          static_cast<Index>(2 * i + 1)});
    }

    std::vector<std::int64_t> answer(queries.size());
    if (events.empty())
    {
        return answer;
    }
    SortRectangleCoordinates(ordered, &StoredPoint::x);
    SortRectangleCoordinates(events, &Event::x);

    // 符号なしの加減算で途中の和を2^64を法として扱う。
    RectangleSweepSums sums(ys.size());
    std::size_t next = 0;
    for (const auto &[x, begin, end, id_and_side] : events)
    {
        // 境界と同じxの点はこの時点ではまだ加算しない。
        while (next < ordered.size() && ordered[next].x < x)
        {
            const auto &[px, rank, weight] = ordered[next++];
            sums.add(static_cast<std::size_t>(rank), static_cast<std::uint64_t>(weight));
        }
        const auto sum = sums.sum(begin, end);
        auto &value = answer[id_and_side / 2];
        const auto unsigned_value = std::bit_cast<std::uint64_t>(value);
        value = std::bit_cast<std::int64_t>(id_and_side % 2 == 0 ? unsigned_value - sum : unsigned_value + sum);
    }
    return answer;
}

inline bool CanCompactRectangleCounts(std::size_t points, std::size_t queries) noexcept
{
    constexpr auto limit = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    return points >= 4096 && points <= limit && queries <= limit;
}
} // namespace detail

inline std::vector<std::int64_t> rectangle_sum(std::span<const RectangleSumPoint> points,
                                               std::span<const RectangleSumQuery> queries)
{
    if (queries.empty())
    {
        return {};
    }
    constexpr auto kMinimum = std::numeric_limits<std::int32_t>::min();
    constexpr auto kMaximum = std::numeric_limits<std::int32_t>::max();
    const auto fits = [](std::int64_t x) { return kMinimum <= x && x <= kMaximum; };
    // 座標と番号が収まる場合は、整列中に運ぶ点とイベントを小さくする。
    if (detail::CanCompactRectangleCounts(points.size(), queries.size()) &&
        std::ranges::all_of(points, [&](const auto &point) { return fits(point.x) && fits(point.y); }) &&
        std::ranges::all_of(queries, [&](const auto &query)
                            { return fits(query.left) && fits(query.right) && fits(query.bottom) && fits(query.top); }))
    {
        return detail::SumRectangles<std::int32_t, std::uint32_t>(points,queries);
    }
    return detail::SumRectangles<std::int64_t, std::size_t>(points,queries);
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
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> sizes{};
    if (!input.read(sizes))
    {
        return 0;
    }
    const auto [n, q] = sizes;
    constexpr std::size_t kBatch = 1024;
    std::array<std::uint32_t, 4 * kBatch> fields;
    const auto read_rows = [&]<class Row, std::size_t... Column>(
        std::vector<Row> &rows, std::size_t count, std::index_sequence<Column...>)
    {
        constexpr auto columns = sizeof...(Column);
        rows.reserve(count);
        while (count != 0)
        {
            const auto length = std::min(kBatch, count);
            const auto data = std::span(fields).first(columns * length);
            if (!input.read(data))
            {
                return false;
            }
            for (std::size_t i = 0; i < data.size(); i += columns)
            {
                rows.push_back(Row{data[i + Column]...});
            }
            count -= length;
        }
        return true;
    };
    std::vector<RectangleSumPoint> points;
    std::vector<RectangleSumQuery> queries;
    if (!read_rows(points, n, std::make_index_sequence<3>{}) ||
        !read_rows(queries, q, std::make_index_sequence<4>{}))
    {
        return 0;
    }
    for (std::int64_t value : rectangle_sum(points, queries))
    {
        verify_out << value << '\n';
    }
}
