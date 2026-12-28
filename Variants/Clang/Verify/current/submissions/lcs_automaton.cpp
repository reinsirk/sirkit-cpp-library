#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://atcoder.jp/contests/abc391/tasks/abc391_g

// Library: String/LCS_Automaton.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: String/LCS_Automaton.cpp
// 参考: ABC391 G 公式解説 https://atcoder.jp/contests/abc391/editorial/12087
// L. Allison, T. I. Dix (1986) https://www.cantab.net/users/mmlist/ll/Publications/1986IPL/
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/lcs_automaton.md
//
// API一覧
// LCSAutomaton(pattern): N=固定文字列のバイト数。0<=N<=64。O(N+256)時間、O(256)領域。
// size()/start(): Nと初期状態0を返す。状態は下位Nビットで表す。O(1)。
// step(mask,c)/advance(mask,text): 1バイト/文字列を読んだ次の状態。O(1)/O(1+|text|)。
// length(mask)/prefix_length(mask,end): 固定文字列全体/先頭endバイトとのLCS長。O(1)。
// reachable(alphabet,max_states=65536): 重複を除いたバイト集合から到達可能な遷移表Tableを作る。
// D=状態数、K=固定文字列とalphabetに共通のバイトの種類数、E=遷移先をまとめた辺数。
// 平均O(256+|alphabet|+D*(K+1))時間、O(256+D+E)領域。初期状態込みで上限超過時はlength_error。
// Table::size()/mask(id)/length(id)/step(id,c): 状態数/状態のビット列/LCS長/次のID。初期IDは0。O(1)。
// Table::transitions(id): 遷移先toとバイト数multiplicityの一覧をspanで返す。O(1)。
// Table::distribution<Count>(m): 長さmの語をLCS長別に数える。O(N+D+m*(D+E))時間、O(N+D)追加領域。
// Countは総数が収まる整数型か剰余型。長さ64と状態数の制限は検査省略時も有効。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory_resource>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_LCS_AUTOMATON_DEFINED
#define SIRKIT_LCS_AUTOMATON_DEFINED

class LCSAutomaton
{
    static_assert(std::numeric_limits<unsigned char>::digits == 8);

public:
    using Mask = std::uint64_t;

    struct Transition
    {
        std::uint32_t to;
        int multiplicity;
    };

    class Table
    {
        friend class LCSAutomaton;

        struct Row
        {
            Mask mask;
            Mask moves;
            std::size_t first;
            std::uint32_t reached;
            std::uint16_t count;
            std::uint16_t loops;
        };

        std::size_t width_;
        // 0は集合外、1は固定文字列に出現しないバイト、2以上はビット番号+2。
        std::array<std::uint8_t, 256> code_{};
        std::vector<Row> rows_;
        std::vector<Transition> edges_;

        explicit Table(std::size_t width) : width_(width)
        {
        }

        [[nodiscard]] const Row &row(std::size_t id) const
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (id >= size())
            {
                throw std::out_of_range("LCSAutomaton::Table: state id");
            }
#endif
            return rows_[id];
        }

    public:
        [[nodiscard]] std::size_t size() const noexcept
        {
            return rows_.size();
        }

        [[nodiscard]] Mask mask(std::size_t id) const
        {
            return row(id).mask;
        }

        [[nodiscard]] int length(std::size_t id) const
        {
            return std::popcount(mask(id));
        }

        [[nodiscard]] std::uint32_t step(std::size_t id, char c) const
        {
            const auto &source = row(id);
            const auto code = code_[static_cast<unsigned char>(c)];
#ifndef SKIP_RUNTIME_CHECKS
            if (code == 0)
            {
                throw std::invalid_argument("LCSAutomaton::Table: byte outside alphabet");
            }
#endif
            const Mask bit = code < 2 ? 0 : Mask{1} << (code - 2);
            if ((source.moves & bit) == 0)
            {
                return static_cast<std::uint32_t>(id);
            }
            const auto offset = std::popcount(source.moves & (bit - 1));
            return edges_[source.first + offset].to;
        }

        [[nodiscard]] std::span<const Transition> transitions(std::size_t id) const
        {
            const auto &source = row(id);
            return std::span<const Transition>(edges_).subspan(source.first, source.count + (source.loops != 0));
        }

        template <class Count>
        [[nodiscard]] std::vector<Count> distribution(std::size_t m) const
        {
            std::vector<Count> answer(width_ + 1);
            if (rows_.empty())
            {
                return answer;
            }
            if (m == 0)
            {
                answer[0] = Count{1};
                return answer;
            }
            if (edges_.empty())
            {
                return answer;
            }
            // 他の各状態からは高々1本。自己ループを含む加算項はD+255個以下。
            constexpr bool reduce_once = requires {
                typename std::enable_if_t<(Count::mod() > 1 && Count::mod() <= 2147483647)>;
                requires std::is_integral_v<decltype(Count::mod())>;
                Count(std::uint64_t{});
            };
            using Accumulator = std::conditional_t<reduce_once, std::uint64_t, Count>;
            std::vector<Accumulator> current(size()), next(size());
            current[0] = Accumulator{1};
            std::size_t reached = 1;
            for (std::size_t t = 0; t < m; ++t)
            {
                for (std::size_t id = 0; id < reached; ++id)
                {
                    next[id] = current[id] * rows_[id].loops;
                }
                for (std::size_t id = 0; id < reached; ++id)
                {
                    const auto &source = rows_[id];
                    for (int j = 0; j < source.count; ++j)
                    {
                        next[edges_[source.first + j].to] += current[id];
                    }
                }
                // 幅優先順なので、最後に処理した状態の登録数が次に必要な範囲となる。
                reached = rows_[reached - 1].reached;
                if constexpr (reduce_once)
                {
                    for (std::size_t id = 0; id < reached; ++id)
                    {
                        next[id] %= Count::mod();
                    }
                }
                current.swap(next);
            }
            for (std::size_t id = 0; id < reached; ++id)
            {
                answer[length(id)] += Count(current[id]);
            }
            return answer;
        }
    };

private:
    std::size_t width_;
    std::array<Mask, 256> matches_{};

    static constexpr Mask low_bits(std::size_t count) noexcept
    {
        return count == 64 ? ~Mask{0} : (Mask{1} << count) - 1;
    }

    void check_mask(Mask mask) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (mask > low_bits(width_))
        {
            throw std::out_of_range("LCSAutomaton: state mask");
        }
#else
        static_cast<void>(mask);
#endif
    }

    static constexpr Mask next_mask(Mask mask, Mask matches) noexcept
    {
        // 各区間で最も低い候補ビットを残す。借りと最上位の桁あふれは捨てる。
        const Mask candidates = mask | matches;
        return candidates & ~(candidates - ((mask << 1) | 1));
    }

public:
    explicit LCSAutomaton(std::string_view pattern) : width_(pattern.size())
    {
        if (width_ > 64)
        {
            throw std::length_error("LCSAutomaton: more than 64 bytes");
        }
        for (std::size_t i = 0; i < width_; ++i)
        {
            matches_[static_cast<unsigned char>(pattern[i])] |= Mask{1} << i;
        }
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return width_;
    }

    [[nodiscard]] static constexpr Mask start() noexcept
    {
        return 0;
    }

    [[nodiscard]] Mask step(Mask mask, char c) const
    {
        check_mask(mask);
        return next_mask(mask, matches_[static_cast<unsigned char>(c)]);
    }

    [[nodiscard]] Mask advance(Mask mask, std::string_view text) const
    {
        check_mask(mask);
        // 全桁が1なら以降の入力で変化しない。長い入力でまとめて判定する。
        while (text.size() >= 256)
        {
            if (mask == low_bits(width_))
            {
                return mask;
            }
            for (std::size_t i = 0; i < 256; ++i)
            {
                mask = next_mask(mask, matches_[static_cast<unsigned char>(text[i])]);
            }
            text.remove_prefix(256);
        }
        for (const char c : text)
        {
            mask = next_mask(mask, matches_[static_cast<unsigned char>(c)]);
        }
        return mask;
    }

    [[nodiscard]] int length(Mask mask) const
    {
        check_mask(mask);
        return std::popcount(mask);
    }

    [[nodiscard]] int prefix_length(Mask mask, std::size_t end) const
    {
        check_mask(mask);
#ifndef SKIP_RUNTIME_CHECKS
        if (end > width_)
        {
            throw std::out_of_range("LCSAutomaton: prefix end");
        }
#endif
        return std::popcount(mask & low_bits(end));
    }

    [[nodiscard]] Table reachable(std::string_view alphabet, std::size_t max_states = 65536) const
    {
        Table table(width_);
        std::array<Mask, 64> symbols;
        std::array<unsigned char, 64> characters;
        int distinct = 0, active = 0;
        for (const unsigned char c : alphabet)
        {
            if (table.code_[c] != 0)
            {
                continue;
            }
            ++distinct;
            if (matches_[c] == 0)
            {
                table.code_[c] = 1;
            }
            else
            {
                table.code_[c] = static_cast<std::uint8_t>(active + 2);
                characters[active] = c;
                symbols[active++] = matches_[c];
            }
        }

        const auto limit = std::min<std::size_t>(max_states, std::numeric_limits<std::uint32_t>::max());
        // 各文字ごとに先頭から残す個数を選ぶと、それぞれ異なる状態に到達する。
        Mask columns = 0;
        const auto bits = static_cast<int>(std::bit_width(limit));
        int earliest_end = 64, latest_start = 0;
        std::size_t lower = 1;
        for (int i = 0; i < active; ++i)
        {
            columns |= symbols[i];
            const auto frequency = std::popcount(symbols[i]);
            const auto choices = static_cast<std::size_t>(1 + frequency);
            if (lower > limit / choices)
            {
                throw std::length_error("LCSAutomaton: state limit");
            }
            lower *= choices;
            if (frequency >= bits)
            {
                earliest_end = std::min(earliest_end, static_cast<int>(std::bit_width(symbols[i])));
                latest_start = std::max(latest_start, std::countr_zero(symbols[i]));
            }
        }
        // 出現範囲が重ならない2文字をa、bとする。bかbaを繰り返すと、bの先頭bits桁を自由に選べる。
        if (earliest_end <= latest_start)
        {
            throw std::length_error("LCSAutomaton: state limit");
        }
        constexpr int kDenseBits = 20;
        const auto capacity = std::min<std::size_t>(lower, 65536);
        table.rows_.reserve(capacity);
        // 予約する辺数は、各文字の全出現位置が選ばれている割合を1/(出現数+1)と見積もる。
        std::size_t edge_capacity = capacity * (active + 1);
        for (int i = 0; i < active; ++i)
        {
            edge_capacity -= capacity / (1 + std::popcount(symbols[i]));
        }
        table.edges_.reserve(edge_capacity);
        std::vector<std::uint32_t> dense;
        // 検索用の節点は列挙中だけ使い、最後にまとめて解放する。
        std::pmr::monotonic_buffer_resource arena;
        std::pmr::unordered_map<Mask, std::uint32_t> sparse(&arena);
        constexpr auto unseen = std::numeric_limits<std::uint32_t>::max();
        const int width = std::popcount(columns);
        std::array<Mask, kDenseBits> original;
        bool compact = false;
        // 配列の大きさを到達状態数の定数倍に抑え、疎なときはハッシュ表を使う。
        if (width <= kDenseBits && (Mask{1} << width) <= 32 * capacity)
        {
            dense.assign(Mask{1} << width, unseen);
            // 使用できない文字の桁は常に0。状態番号の検索から外し、出力時に戻す。
            compact = columns != low_bits(width);
            if (compact)
            {
                int index = 0;
                for (Mask rest = columns; rest != 0; rest &= rest - 1)
                {
                    original[index++] = rest & -rest;
                }
                for (int i = 0; i < active; ++i)
                {
                    Mask value = 0;
                    for (int j = 0; j < width; ++j)
                    {
                        value |= static_cast<Mask>((symbols[i] & original[j]) != 0) << j;
                    }
                    symbols[i] = value;
                }
            }
        }
        else
        {
            sparse.reserve(capacity);
        }
        // 各文字が1回だけ現れるなら、動かせる文字は状態で0になっている位置と一致する。
        const bool unique = !dense.empty() && width == active;
        if (unique)
        {
            for (int i = 0; i < active; ++i)
            {
                table.code_[characters[i]] = static_cast<std::uint8_t>(std::countr_zero(symbols[i]) + 2);
            }
        }
        const auto append = [&](Mask mask)
        {
            if (table.size() == limit)
            {
                throw std::length_error("LCSAutomaton: state limit");
            }
            const auto id = static_cast<std::uint32_t>(table.size());
            table.rows_.push_back({mask, 0, 0, 0, 0, 0});
            return id;
        };
        const auto dense_id = [&](Mask mask)
        {
            auto &id = dense[mask];
            if (id == unseen)
            {
                id = append(mask);
            }
            return id;
        };
        const auto intern = [&](Mask mask)
        {
            if (!dense.empty())
            {
                return dense_id(mask);
            }
            const auto [where, added] = sparse.try_emplace(mask, static_cast<std::uint32_t>(table.size()));
            if (added)
            {
                append(mask);
            }
            return where->second;
        };
        intern(start());
        for (std::size_t id = 0; id < table.size(); ++id)
        {
            const auto mask = table.rows_[id].mask;
            const auto first = table.edges_.size();
            Mask moves = 0;
            if (unique)
            {
                moves = low_bits(width) ^ mask;
                for (Mask rest = moves; rest != 0; rest &= rest - 1)
                {
                    table.edges_.push_back({dense_id(next_mask(mask, rest & -rest)), 1});
                }
            }
            else
            {
                for (int i = 0; i < active; ++i)
                {
                    const auto to = next_mask(mask, symbols[i]);
                    if (to != mask)
                    {
                        // 新しく立ったビットから読んだ文字が分かる。自己ループだけをまとめる。
                        moves |= Mask{1} << i;
                        table.edges_.push_back({intern(to), 1});
                    }
                }
            }
            const int loops = distinct - std::popcount(moves);
            if (loops != 0)
            {
                table.edges_.push_back({static_cast<std::uint32_t>(id), loops});
            }
            Mask expanded = mask;
            if (compact)
            {
                expanded = 0;
                for (Mask rest = mask; rest != 0; rest &= rest - 1)
                {
                    expanded |= original[std::countr_zero(rest)];
                }
            }
            table.rows_[id] = {expanded, moves, first, static_cast<std::uint32_t>(table.size()),
                               static_cast<std::uint16_t>(distinct - loops), static_cast<std::uint16_t>(loops)};
        }
        return table;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


// Library: Math/ModInt.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Math/ModInt.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/modint.md
// API一覧
// StaticModInt<M> は固定法 M > 0。ModInt998244353 と ModInt1000000007 はその別名。
// DynamicModInt<Id> は Id ごとに法を共有する。ModInt は DynamicModInt<-1>。
// set_mod(m) は動的な法を設定する。初期値は 998244353。変更前の値は再利用しない。
// mod() は法、val() は標準剰余を返す。raw(v) は 0 <= v < mod() の値から作る。
// 整数からの変換、単項 +/-、加減乗算、++、--、等値比較は O(1)。
// pow(n) は非負整数乗で O(log(n+2))。inv() と除算は法と互いに素な値に対し O(log(m+1))。
// PrimeField との互換用に固定法では modulus と value() も使える。
// SKIP_RUNTIME_CHECKS で法・raw・指数・逆元の実行時検査を省略する。
#include <concepts>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace sirkit
{
#ifndef SIRKIT_MOD_INT_BASE_DEFINED
#define SIRKIT_MOD_INT_BASE_DEFINED
namespace detail
{
template <std::uint32_t M>
struct ModIntModulus
{
    static constexpr std::uint32_t modulus = M;
};

template <>
struct ModIntModulus<0>
{
};

// M == 0 は実行時に法を指定する型にだけ使う。
template <std::uint32_t M, int Id>
class ModIntBase : public ModIntModulus<M>
{
    inline static int current_modulus_ = 998244353;
    using Value = std::conditional_t<(M > std::numeric_limits<int>::max()), std::uint32_t, int>;
    std::uint32_t value_ = 0;

public:
    static constexpr Value mod()
    {
        if constexpr (M == 0)
            return current_modulus_;
        else
            return M;
    }

    static void set_mod(int m) requires(M == 0)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (m <= 0)
            throw std::invalid_argument("ModInt: nonpositive modulus");
#endif
        current_modulus_ = m;
    }

    constexpr ModIntBase() = default;

    template <std::integral I>
    constexpr ModIntBase(I x)
    {
        if constexpr (std::signed_integral<I>)
        {
            const auto r = x % static_cast<std::int64_t>(mod());
            value_ = static_cast<std::uint32_t>(r < 0 ? r + mod() : r);
        }
        else
            value_ = static_cast<std::uint32_t>(x % static_cast<std::uint32_t>(mod()));
    }

    static constexpr ModIntBase raw(Value v)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::uint32_t>(v) >= static_cast<std::uint32_t>(mod()))
            throw std::out_of_range("ModInt: raw value outside [0, mod())");
#endif
        ModIntBase result;
        result.value_ = static_cast<std::uint32_t>(v);
        return result;
    }

    constexpr Value val() const { return static_cast<Value>(value_); }
    constexpr std::uint32_t value() const requires(M != 0) { return value_; }

    constexpr ModIntBase &operator+=(ModIntBase rhs)
    {
        const auto sum = std::uint64_t{value_} + rhs.value_;
        const auto m = static_cast<std::uint32_t>(mod());
        value_ = static_cast<std::uint32_t>(sum < m ? sum : sum - m);
        return *this;
    }

    constexpr ModIntBase &operator-=(ModIntBase rhs)
    {
        if (value_ < rhs.value_)
            value_ = static_cast<std::uint32_t>(mod()) - (rhs.value_ - value_);
        else
            value_ -= rhs.value_;
        return *this;
    }

    constexpr ModIntBase &operator*=(ModIntBase rhs)
    {
        value_ = static_cast<std::uint32_t>(std::uint64_t{value_} * rhs.value_ % mod());
        return *this;
    }

    constexpr ModIntBase &operator/=(ModIntBase rhs) { return *this *= rhs.inv(); }
    constexpr ModIntBase operator+() const { return *this; }
    constexpr ModIntBase operator-() const { return ModIntBase{} - *this; }
    constexpr ModIntBase &operator++() { return *this += 1; }
    constexpr ModIntBase &operator--() { return *this -= 1; }
    constexpr ModIntBase operator++(int)
    {
        const auto old = *this;
        ++*this;
        return old;
    }
    constexpr ModIntBase operator--(int)
    {
        const auto old = *this;
        --*this;
        return old;
    }

    template <std::integral I>
    constexpr ModIntBase pow(I n) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (std::signed_integral<I>)
            if (n < 0)
                throw std::invalid_argument("ModInt: negative exponent");
#endif
        auto exponent = n;
        ModIntBase result = 1, base = *this;
        while (exponent != 0)
        {
            if (exponent & 1)
                result *= base;
            base *= base;
            exponent >>= 1;
        }
        return result;
    }

    constexpr ModIntBase inv() const
    {
        // a, b と元の値に掛ける係数 x, y を並行して更新する。
        std::int64_t a = mod(), b = value_, x = 0, y = 1;
        while (b != 0)
        {
            const auto q = a / b;
            const auto r = a - q * b;
            const auto next = x - q * y;
            a = b;
            b = r;
            x = y;
            y = next;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (a != 1)
            throw std::domain_error("ModInt: inverse does not exist");
#endif
        return ModIntBase(x);
    }

    friend constexpr ModIntBase operator+(ModIntBase a, ModIntBase b) { return a += b; }
    friend constexpr ModIntBase operator-(ModIntBase a, ModIntBase b) { return a -= b; }
    friend constexpr ModIntBase operator*(ModIntBase a, ModIntBase b) { return a *= b; }
    friend constexpr ModIntBase operator/(ModIntBase a, ModIntBase b) { return a /= b; }
    friend constexpr bool operator==(ModIntBase a, ModIntBase b) { return a.value_ == b.value_; }
};
} // namespace detail
#endif

#ifndef SIRKIT_MOD_INT_DEFINED
#define SIRKIT_MOD_INT_DEFINED
template <std::uint32_t M>
    requires(M > 0)
using StaticModInt = detail::ModIntBase<M, 0>;

template <int Id = -1>
using DynamicModInt = detail::ModIntBase<0, Id>;

using ModInt998244353 = StaticModInt<998244353>;
using ModInt1000000007 = StaticModInt<1000000007>;
using ModInt = DynamicModInt<>;
#endif
} // namespace sirkit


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
#include <string>

int main()
{
    int n = 0;
    std::size_t m = 0;
    std::string pattern;
    verify_in >> n >> m >> pattern;
    const auto table = sirkit::LCSAutomaton(pattern).reachable("abcdefghijklmnopqrstuvwxyz");
    const auto answer = table.distribution<sirkit::ModInt998244353>(m);
    for (int i = 0; i <= n; ++i)
    {
        verify_out << answer[i].val() << (i == n ? '\n' : ' ');
    }
}
