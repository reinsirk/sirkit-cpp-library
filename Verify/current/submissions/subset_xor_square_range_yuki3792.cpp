#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ae260d3632d6937a76c98bd3c0043d9e28a1a3fa16938cf0ca79a316d4280809
// Verify: https://yukicoder.me/problems/no/3792
// Submission: https://yukicoder.me/submissions/1208843

// Library: DataStructure/Subset_Xor_Square_Range.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Verify問題）: https://yukicoder.me/problems/no/3792
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subset_xor_square_range.md
//
// API一覧
// SubsetXorSquareRange<Bits, Mod>(values): uint32_t の列を保持する。構築時間と領域は O(1+n Bits)。
// ビット幅 Bits は 1〜32（既定 30）、値は 2^Bits 未満。Mod は正の uint32_t（既定 998244353）。
// size(), empty(), get(i): 長さ、空かどうか、添字 i の値を返す。添字は 0 始まり。各 O(1)。
// set(i, value): 添字 i の値を置き換える。O(Bits log(n+1))。
// sum_squares(l, r): [l, r) の添字の選び方ごとに XOR を 2 乗し、総和を Mod で割った余りを返す。
// 同じ値でも添字が違えば区別する。空区間の答えは 0。O(1+Bits log(n+1))。
// SKIP_RUNTIME_CHECKS を定義すると、添字、区間、値の範囲の検査を省く。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBSET_XOR_SQUARE_RANGE
#define SIRKIT_SUBSET_XOR_SQUARE_RANGE

template <int Bits = 30, std::uint32_t Mod = 998244353>
class SubsetXorSquareRange
{
    static_assert(1 <= Bits && Bits <= 32);
    static_assert(Mod != 0);
    static constexpr auto kAll = std::numeric_limits<std::uint32_t>::max() >> (32 - Bits);

    // 0 行目に区間の OR、第 j 行の下位 j ビットに「どこかで第 j ビットと値が異なる位置」を記録する。
    // 9・17・25 ビットでは第 1 行の 1 ビットを 0 行目の最上位に格納し、第 2 行以降を 1 行ずらす。
    // 残りの行数は 8 の倍数に切り上げ、余分な行の係数は 0 とする。
    static constexpr bool kPacked = Bits > 8 && Bits % 8 == 1;
    static constexpr int kRows = Bits == 1 ? 1 : (Bits - kPacked + 7) / 8 * 8;
    using Word = std::conditional_t<(Bits == 1 || Bits > 16), std::uint32_t,
                                    std::conditional_t<(Bits <= 8), std::uint8_t, std::uint16_t>>;
    static constexpr auto kAlignment = Bits > 9 ? 32 : (Bits == 9 ? 16 : alignof(Word));
    struct alignas(kAlignment) Columns : std::array<Word, kRows>
    {
    };
    static constexpr int kFlag = std::numeric_limits<Word>::digits - 1;
    static constexpr auto kMasks = []
    {
        Columns masks{};
        for (int j = 1 + kPacked; j < Bits; ++j)
        {
            masks[j - kPacked] = static_cast<Word>(std::uint32_t{1} << j);
        }
        return masks;
    }();

    // 幅が広いときは 4 要素ごとにまとめ、各要素の全行を木の葉に持つのを避ける。
    static constexpr std::size_t kBlock = Bits <= 16 ? 1 : 4;
    std::vector<std::uint32_t> values_;
    std::vector<Columns> tree_;
    std::vector<std::uint32_t> two_powers_;

    static Columns join(const Columns &a, const Columns &b)
    {
        Columns c;
        for (int j = 0; j < kRows; ++j)
        {
            c[j] = a[j] | b[j];
        }
        return c;
    }

    static constexpr std::uint32_t encode(std::uint32_t v)
    {
        if constexpr (kPacked)
        {
            v |= ((v ^ (v >> 1)) & 1U) << kFlag;
        }
        return v;
    }

    static constexpr void append(Columns &c, std::uint32_t v)
    {
        // 第 j ビットが 1 なら v を反転する。第 j ビットと値が異なる位置に 1 が立つ。
        const auto w = static_cast<Word>(v);
        for (int j = 0; j < kRows; ++j)
        {
            c[j] |= static_cast<Word>((w & kMasks[j]) ? ~w : w);
        }
    }

    static Columns singleton(std::uint32_t v)
    {
        if constexpr (Bits <= 9)
        {
            static constexpr auto table = []
            {
                std::array<Columns, 1U << Bits> result{};
                for (std::size_t i = 0; i < result.size(); ++i)
                {
                    append(result[i], encode(static_cast<std::uint32_t>(i)));
                }
                return result;
            }();
            return table[v];
        }
        else
        {
            // 上下のバイトを別々に表引きして、どの行で反転するかを決める。
            static constexpr auto masks = []
            {
                std::array<std::array<Word, 8>, 256> result{};
                for (std::size_t byte = 0; byte < 256; ++byte)
                {
                    for (int j = 0; j < 8; ++j)
                    {
                        if ((byte >> j) & 1U)
                        {
                            result[byte][j] = std::numeric_limits<Word>::max();
                        }
                    }
                }
                return result;
            }();
            Columns c;
            for (int i = 0; i < kRows; i += 8)
            {
                // 0 行目は反転せず、v 自身を残す。
                const auto &a = masks[((v & ~1U) >> i) & 255U];
                for (int j = 0; j < 8; ++j)
                {
                    c[i + j] = static_cast<Word>(v ^ a[j]);
                }
            }
            return c;
        }
    }

    // 長さ 3 以下なら非空の部分集合は高々 7 個。30 ビット以下なら 7 個分を足してから余りを取れる。
    static std::uint64_t term(std::uint32_t v)
    {
        if constexpr (Bits <= 30)
        {
            return std::uint64_t{v} * v;
        }
        else
        {
            return square(v);
        }
    }

    static std::uint32_t square(std::uint32_t v)
    {
        return static_cast<std::uint32_t>(std::uint64_t{v} * v % Mod);
    }

    // K = 2^Bits - 1 とし、X^2 = K*X - X*(K-X) と分ける。
    // 各桁が 1 の回数も、2 桁が異なる回数も、0 回か全体の半数。
    // 2^(m-1) をくくると、K と区間 OR の積から、異なる桁の組 i < j ごとに 2^(i+j) を引けばよい。
    static std::uint32_t factor(const Columns &c)
    {
        std::uint64_t diff = kPacked ? 2U * (static_cast<std::uint32_t>(c[0]) >> kFlag) : 0;
        for (int j = 0; j < kRows; ++j)
        {
            const std::uint32_t w = kMasks[j];
            diff += std::uint64_t{c[j] & (w - 1U)} * w;
        }
        return static_cast<std::uint32_t>((std::uint64_t{c[0] & kAll} * kAll - diff) % Mod);
    }

#ifndef SKIP_RUNTIME_CHECKS
    static void check_value(std::uint32_t value)
    {
        if (value > kAll)
        {
            throw std::invalid_argument("SubsetXorSquareRange: value outside configured bit width");
        }
    }
#endif

    [[nodiscard]] std::size_t blocks() const noexcept
    {
        return tree_.size() / 2;
    }

    [[nodiscard]] std::uint32_t value_at(std::size_t i) const
    {
        if constexpr (kBlock == 1)
        {
            return tree_[i + blocks()][0] & kAll;
        }
        else
        {
            return values_[i] & kAll;
        }
    }

    [[nodiscard]] Columns block(std::size_t index) const
    {
        const auto i = index * kBlock;
        Columns result;
        const auto a = values_[i], b = values_[i + 1], c = values_[i + 2], d = values_[i + 3];

        for (int j = 0; j < kRows; ++j)
        {
            const auto w = kMasks[j];
            result[j] = (a & w ? ~a : a) | (b & w ? ~b : b) | (c & w ? ~c : c) | (d & w ? ~d : d);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t range_factor(std::size_t l, std::size_t r) const
    {
        if (l == 0 && r == size())
        {
            if (!tree_[1][0])
            {
                return 0;
            }
            return factor(tree_[1]);
        }
        if constexpr (Bits > 8)
        {
            if (r - l <= 6)
            {
                // 既に現れた桁の全てが同時に立つか、どれも立たないとき、
                // 同じ要素で初めて立った桁はその後も同じ列になる。
                std::uint32_t active = 0;
                bool simple = true;
                std::uint64_t total = 0;
                for (auto i = l; i < r; ++i)
                {
                    const auto v = value_at(i);
                    const auto novel = v & ~active;
                    const auto overlap = v & active;
                    simple &= (overlap == 0) | (overlap == active);
                    active |= v;
                    // 新しい組の 2 乗と、それまでの各組との積を足す。
                    total += std::uint64_t{novel} * active;
                }
                if (simple)
                {
                    return static_cast<std::uint32_t>(total % Mod);
                }
                if constexpr (kBlock > 1)
                {
                    Columns c{};
                    for (std::size_t i = 0; i < 4; ++i)
                    {
                        append(c, values_[l + i]);
                    }
                    if (r - l > 4)
                    {
                        append(c, values_[l + 4]);
                    }
                    if (r - l > 5)
                    {
                        append(c, values_[l + 5]);
                    }
                    return factor(c);
                }
            }
        }
        if (!tree_[1][0])
        {
            return 0;
        }
        const auto a = (l + kBlock - 1) / kBlock, b = r / kBlock;
        auto x = blocks() + a, y = blocks() + b;
        // 長さが 2*kBlock-1 以上なら、必ず1ブロック以上を含む。
        // 完全に含まれる節点の値が根と同じなら、木の中の他の要素を加えても OR は変わらない。
        const auto width = std::bit_floor((y - x + 1) / 2);
        const auto inside = (x + width - 1) >> std::countr_zero(width);
        if (tree_[inside] == tree_[1])
        {
            return factor(tree_[1]);
        }
        Columns c;
        c.fill(0);
        for (; x < y; x /= 2, y /= 2)
        {
            if (x & 1U)
            {
                c = join(c, tree_[x++]);
            }
            if (y & 1U)
            {
                c = join(c, tree_[--y]);
            }
        }
        if constexpr (kBlock > 1)
        {
            for (; l < a * kBlock; ++l)
            {
                append(c, values_[l]);
            }
            for (; r > b * kBlock; --r)
            {
                append(c, values_[r - 1]);
            }
        }
        return factor(c);
    }

public:
    // 末尾のブロックを埋める 0 はどの行の OR にも影響しない。
    explicit SubsetXorSquareRange(std::span<const std::uint32_t> values)
        : values_(kBlock == 1 ? 0 : ((values.size() + kBlock - 1) / kBlock) * kBlock),
          tree_(values.size() < kBlock ? 0 : 2 * ((values.size() + kBlock - 1) / kBlock)),
          two_powers_(values.size())
    {
        std::uint32_t power = 1 % Mod;
        const auto m = blocks();
        for (std::size_t i = 0; i < values.size(); ++i)
        {
#ifndef SKIP_RUNTIME_CHECKS
            check_value(values[i]);
#endif
            if constexpr (kBlock == 1)
            {
                tree_[m + i] = singleton(values[i]);
            }
            else
            {
                values_[i] = encode(values[i]);
            }
            two_powers_[i] = power;
            const auto next = std::uint64_t{power} * 2;
            power = static_cast<std::uint32_t>(next >= Mod ? next - Mod : next);
        }
        if constexpr (kBlock > 1)
        {
            for (std::size_t i = 0; i < m; ++i)
            {
                tree_[m + i] = block(i);
            }
        }
        for (std::size_t node = m; node > 1;)
        {
            --node;
            tree_[node] = join(tree_[2 * node], tree_[2 * node + 1]);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return two_powers_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return two_powers_.empty();
    }

    [[nodiscard]] std::uint32_t get(std::size_t index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= size())
        {
            throw std::out_of_range("SubsetXorSquareRange::get");
        }
#endif
        return value_at(index);
    }

    void set(std::size_t index, std::uint32_t value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= size())
        {
            throw std::out_of_range("SubsetXorSquareRange::set");
        }
        check_value(value);
#endif
        auto node = blocks() + index / kBlock;
        if constexpr (kBlock == 1)
        {
            if constexpr (Bits > 8)
            {
                if (size() <= 3)
                {
                    // 短い列は照会時に各値を直接読むため、葉の 0 行目だけを更新する。
                    tree_[node][0] = static_cast<Word>(value);
                    return;
                }
            }
            if constexpr (Bits <= 8)
            {
                // 行が少ないときは直前の結果を手元に残し、兄弟の値だけを読む。
                auto c = singleton(value);
                tree_[node] = c;
                while (node > 1)
                {
                    c = join(c, tree_[node ^ 1U]);
                    node /= 2;
                    tree_[node] = c;
                }
            }
            else
            {
                tree_[node] = singleton(value);
            }
        }
        else
        {
            value = encode(value);
            if (values_[index] == value)
            {
                return;
            }
            values_[index] = value;
            // 列全体が 4 要素に満たないときは、元の値だけで照会に答える。
            if (tree_.empty())
            {
                return;
            }
            tree_[node] = block(index / kBlock);
        }
        if constexpr (Bits > 8)
        {
            while (node > 1)
            {
                node /= 2;
                tree_[node] = join(tree_[2 * node], tree_[2 * node + 1]);
            }
        }
    }

    [[nodiscard]] std::uint32_t sum_squares(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("SubsetXorSquareRange::sum_squares");
        }
#endif
        const auto length = right - left;
        if (length == 0)
        {
            return 0;
        }
        if (length == 1)
        {
            return square(value_at(left));
        }
        if (length == 2)
        {
            const auto a = value_at(left), b = value_at(left + 1);
            return static_cast<std::uint32_t>((term(a) + term(b) + term(a ^ b)) % Mod);
        }
        if constexpr (Bits > 8)
        {
            if (length == 3)
            {
                const auto a = value_at(left), b = value_at(left + 1), c = value_at(left + 2);
                return static_cast<std::uint32_t>((term(a) + term(b) + term(c) + term(a ^ b) + term(b ^ c) + term(c ^ a) + term(a ^ b ^ c)) % Mod);
            }
        }
        return static_cast<std::uint32_t>(std::uint64_t{range_factor(left, right)} * two_powers_[length - 1] % Mod);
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

int main()
{
    std::size_t size{}, queries{};
    verify_in >> size >> queries;
    std::vector<std::uint32_t> values(size);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    sirkit::SubsetXorSquareRange<> squares(values);
    for (std::size_t i = 0; i < queries; ++i)
    {
        std::uint32_t type{}, value_or_right{};
        std::size_t index_or_left{};
        verify_in >> type >> index_or_left >> value_or_right;
        if (type == 1)
        {
            squares.set(index_or_left - 1, value_or_right);
        }
        else
        {
            verify_out << squares.sum_squares(index_or_left - 1, value_or_right) << '\n';
        }
    }
}
