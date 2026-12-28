// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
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
