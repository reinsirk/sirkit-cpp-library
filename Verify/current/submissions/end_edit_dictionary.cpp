#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: d9187189f3f78d8cea620091af5399ff7dca529c6b019242ac47b1b111d3de46
// Verify: https://atcoder.jp/contests/abc377/tasks/abc377_g
// Submission: https://atcoder.jp/contests/abc377/submissions/81729034

// Library: String/End_Edit_Dictionary.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（接頭辞ごとの最短語）: https://atcoder.jp/contests/abc377/editorial/11244
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/end_edit_dictionary.md
//
// API一覧
// EndEditDictionary(): 末尾の削除と追記で最も近い登録語を探す空の辞書。操作は1バイト単位。
// insert(word): 語を登録し、0始まりの登録IDを返す。重複・空語を許す。
// nearest(word,erase_cost=1,append_cost=1): 最小費用の語を返す。同額なら最小ID。空の辞書ならnullopt。
// EndEditMatch{id,common,distance}: 登録ID、最長共通接頭辞のバイト数、最小費用。==で比較可。
// nearest_then_insert(同じ引数): 登録前のnearestの結果を返し、wordを登録する。
// size()/empty(): 登録数/空かをO(1)で返す。clear(): 全登録を消しIDを0に戻す。確保枠は保持。
// 費用は正のuint32_t。0ならinvalid_argument。SKIP_RUNTIME_CHECKSではこの検査だけを省略。
// 登録数、異なる非空接頭辞の総数、入力語の長さは各INT32_MAX以下。超過時はlength_error。
// 長さLの照会はO(1+L)時間、登録は同じ償却時間。コピーは独立、移動元は空。
// 異なる非空接頭辞数をPとして、clear・コピーはO(1+P)時間。使用領域はPの最大値に対しO(1+P)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_END_EDIT_DICTIONARY_DEFINED
#define SIRKIT_END_EDIT_DICTIONARY_DEFINED

struct EndEditMatch
{
    std::size_t id;
    std::size_t common;
    std::uint64_t distance;

    bool operator==(const EndEditMatch &) const = default;
};

namespace detail
{
inline std::uint32_t end_edit_size(std::size_t count, std::size_t extra)
{
    constexpr auto limit = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    if (extra > limit - count)
    {
        throw std::length_error("EndEditDictionary: too many entries, prefixes or bytes");
    }
    return static_cast<std::uint32_t>(count + extra);
}
} // namespace detail

class EndEditDictionary
{
    using Index = std::uint32_t;
    static constexpr unsigned kDense = 3;
    struct Node
    {
        // degreeは子の数を3で打ち切る。3ならfirstに上位4ビット用の表の番号を置く。
        Index first{}, second{}, parent{};
        // startは親からの辺の先頭を示すbytes_の添字、depthは根からの総バイト数。
        Index start{}, depth{};
        // この頂点以下で最短の語を1つ覚え、同じ長さなら最小IDを優先する。
        Index length = std::numeric_limits<Index>::max();
        Index id{};
        std::uint8_t degree{}, first_byte{}, second_byte{};
    };
    struct Position
    {
        Index node{}, depth{};
    };
    struct Cursor : Position
    {
        EndEditMatch answer{};
    };
    std::vector<Node> nodes_;
    std::vector<char> bytes_;
    std::vector<std::array<Index, 16>> tables_;
    Index count_{};

    // 子が2個までなら次の頂点を直接持つ。3個以上なら上位4ビットと下位4ビットで表を引く。
    Index child(const Node &u, std::uint8_t key) const
    {
        if (u.degree < 2)
        {
            return u.first_byte == key ? u.first : 0;
        }
        if (u.degree == 2)
        {
            return (u.first_byte == key) * u.first + (u.second_byte == key) * u.second;
        }
        const auto row = tables_[u.first][key >> 4];
        return row == 0 ? 0 : tables_[row][key & 15];
    }

    Index &slot(const Node &u, std::uint8_t key)
    {
        // 表を追加する場合の領域はaddで確保済み。上位の表を先に作るので、行番号0は未使用。
        auto &row = tables_[u.first][key >> 4];
        if (row == 0)
        {
            row = static_cast<Index>(tables_.size());
            tables_.emplace_back();
        }
        return tables_[row][key & 15];
    }

    template <bool Query>
    [[nodiscard]] auto locate(std::string_view word, Index erase_cost, Index append_cost) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (erase_cost == 0 || append_cost == 0)
        {
            throw std::invalid_argument("EndEditDictionary: costs must be positive");
        }
#endif
        const auto length = detail::end_edit_size(0, word.size());
        std::conditional_t<Query, Cursor, Position> at;
        if (count_ == 0)
        {
            return at;
        }
        // 全ての辺が末尾の頂点までの一本道なら、最長語の延長はまとめて照合できる。
        if (length >= bytes_.size() && nodes_.back().depth == bytes_.size() &&
            (bytes_.empty() || std::memcmp(bytes_.data(), word.data(), bytes_.size()) == 0))
        {
            at.node = static_cast<Index>(nodes_.size() - 1);
            at.depth = nodes_.back().depth;
            if constexpr (Query)
            {
                at.answer = {nodes_.back().id, at.depth, std::uint64_t(length - at.depth) * erase_cost};
            }
            return at;
        }
        // 一致した接頭辞を残し、入力の残りを消して代表語の残りを足す。
        const auto consider = [&](const Node &node)
        {
            if constexpr (Query)
            {
                const auto cost = std::uint64_t(length - at.depth) * erase_cost +
                                  std::uint64_t(node.length - at.depth) * append_cost;
                if (cost < at.answer.distance ||
                    (cost == at.answer.distance && node.id < at.answer.id))
                {
                    at.answer = {node.id, at.depth, cost};
                }
            }
        };
        if constexpr (Query)
        {
            const auto &root = nodes_.front();
            at.answer = {root.id, 0, std::uint64_t(length) * erase_cost + std::uint64_t(root.length) * append_cost};
        }
        while (at.depth < length)
        {
            const auto key = static_cast<std::uint8_t>(word[at.depth]);
            const Index next = child(nodes_[at.node], key);
            if (next == 0)
            {
                return at;
            }
            at.node = next;
            ++at.depth;
            const auto &v = nodes_[next];
            if (v.depth != at.depth)
            {
                const auto end = std::min(v.depth, length);
                const auto *label = bytes_.data() + v.start + 1;
                const auto *suffix = word.data() + at.depth;
                const auto span = end - at.depth;
                if (std::memcmp(label, suffix, span) != 0)
                {
                    // spanバイト内に不一致があるので、そこで必ず止まる。
                    Index common = 0;
                    while (label[common] == suffix[common])
                    {
                        ++common;
                    }
                    at.depth += common;
                    consider(v);
                    return at;
                }
                at.depth = end;
            }
            consider(v);
        }
        return at;
    }

    // 頂点を置き換えず、元の辺の途中に分岐点を作る。
    Index split(Index index, Index depth)
    {
        auto &old = nodes_[index];
        const Index mid = static_cast<Index>(nodes_.size());
        auto branch = old;
        branch.depth = depth;
        branch.first = index;
        branch.second = 0;
        branch.degree = 1;
        auto &parent = nodes_[old.parent];
        if (parent.degree == kDense)
        {
            slot(parent, static_cast<std::uint8_t>(bytes_[old.start])) = mid;
        }
        else if (parent.first == index)
        {
            parent.first = mid;
        }
        else
        {
            parent.second = mid;
        }
        old.start += depth - parent.depth;
        old.parent = mid;
        branch.first_byte = static_cast<std::uint8_t>(bytes_[old.start]);
        nodes_.push_back(branch);
        return mid;
    }

    void attach(Index parent, std::string_view word)
    {
        auto &u = nodes_[parent];
        const Index index = static_cast<Index>(nodes_.size());
        auto &leaf = nodes_.emplace_back();
        leaf.parent = parent;
        leaf.start = static_cast<Index>(bytes_.size());
        leaf.depth = leaf.length = static_cast<Index>(word.size());
        leaf.id = count_;
        const auto key = static_cast<std::uint8_t>(word[u.depth]);
        const auto suffix = word.substr(u.depth);
        bytes_.insert(bytes_.end(), suffix.begin(), suffix.end());
        if (u.degree < 2)
        {
            u.second = u.first;
            u.second_byte = u.first_byte;
            u.first = index;
            u.first_byte = key;
            ++u.degree;
            return;
        }
        if (u.degree == 2)
        {
            const Index first = u.first;
            u.degree = kDense;
            u.first = static_cast<Index>(tables_.size());
            tables_.emplace_back();
            slot(u, u.first_byte) = first;
            slot(u, u.second_byte) = u.second;
        }
        slot(u, key) = index;
    }

    template <class T>
    static void prepare(std::vector<T> &items, std::size_t needed, std::size_t initial)
    {
        if (needed > items.capacity())
        {
            const auto growth = items.capacity() + items.capacity() / 2 + 1;
            items.reserve(std::max({initial, growth, needed}));
        }
    }

    void add(std::string_view word, Position at)
    {
        const Index next_count = detail::end_edit_size(count_, 1);
        const bool branch = count_ != 0 && at.depth < nodes_[at.node].depth;
        const bool leaf = at.depth < word.size();
        // 変更前に必要な領域を確保する。圧縮した辺の長さの合計は異なる非空接頭辞の総数。
        const auto prefixes = detail::end_edit_size(bytes_.size(), word.size() - at.depth);
        prepare(nodes_, nodes_.size() + (count_ == 0) + branch + leaf, 8);
        prepare(bytes_, prefixes, 64);
        if (leaf && count_ != 0 && !branch && nodes_[at.node].degree >= 2)
        {
            // 子が2個から3個になるとき、上位の表1枚と下位の表が最大3枚増える。
            prepare(tables_, tables_.size() + 4, 4);
        }
        if (count_ == 0)
        {
            nodes_.emplace_back();
        }
        if (branch)
        {
            at.node = split(at.node, at.depth);
        }
        if (leaf)
        {
            attach(at.node, word);
        }
        // 新しい語のIDは必ず大きい。長さが同じなら今までの代表を残す。
        for (Index u = at.node; nodes_[u].length > word.size(); u = nodes_[u].parent)
        {
            nodes_[u].length = static_cast<Index>(word.size());
            nodes_[u].id = count_;
            if (u == 0)
            {
                break;
            }
        }
        count_ = next_count;
    }

    void swap(EndEditDictionary &other) noexcept
    {
        nodes_.swap(other.nodes_);
        bytes_.swap(other.bytes_);
        tables_.swap(other.tables_);
        std::swap(count_, other.count_);
    }

public:
    EndEditDictionary() = default;
    EndEditDictionary(const EndEditDictionary &) = default;
    EndEditDictionary(EndEditDictionary &&other) noexcept
    {
        swap(other);
    }
    EndEditDictionary &operator=(EndEditDictionary other) noexcept
    {
        swap(other);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return count_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return count_ == 0;
    }

    void clear() noexcept
    {
        nodes_.clear();
        bytes_.clear();
        tables_.clear();
        count_ = 0;
    }

    std::size_t insert(std::string_view word)
    {
        const auto at = locate<false>(word, 1, 1);
        if (at.depth == word.size() && count_ != 0 && nodes_[at.node].length == word.size())
        {
            count_ = detail::end_edit_size(count_, 1);
        }
        else
        {
            add(word, at);
        }
        return count_ - 1;
    }

    [[nodiscard]] std::optional<EndEditMatch> nearest(
        std::string_view word, std::uint32_t erase_cost = 1, std::uint32_t append_cost = 1) const
    {
        const auto at = locate<true>(word, erase_cost, append_cost);
        if (empty())
        {
            return std::nullopt;
        }
        return at.answer;
    }

    std::optional<EndEditMatch> nearest_then_insert(
        std::string_view word, std::uint32_t erase_cost = 1, std::uint32_t append_cost = 1)
    {
        const auto at = locate<true>(word, erase_cost, append_cost);
        if (empty())
        {
            add(word, at);
            return std::nullopt;
        }
        if (at.answer.distance == 0)
        {
            count_ = detail::end_edit_size(count_, 1);
        }
        else
        {
            add(word, at);
        }
        return at.answer;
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

#include <string>

int main()
{
    int n{};
    verify_in >> n;
    sirkit::EndEditDictionary words;
    words.insert("");
    std::string word;
    for (int i = 0; i < n; ++i)
    {
        verify_in >> word;
        verify_out << words.nearest_then_insert(word)->distance << '\n';
    }
}
