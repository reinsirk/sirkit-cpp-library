#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 208a4a2a1b7af6837d039ad944b85ea9ab42f2f6fbf5a6a1a882ab7ab9d438c4
// Verify: https://atcoder.jp/contests/abc209/tasks/abc209_e
// Submission: https://atcoder.jp/contests/abc209/submissions/81729026

// Library: Graph/Directed_Game.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/directed_game.md
//
// API一覧
// solve_directed_game(n,edges): 2人が有向辺を交互にたどり、動けない側が負けるゲームを解く。
//   edgesは0始まりの(from,to)。同じ頂点や辺を再訪可。時間・領域O(n+m)。
//   各頂点のDirectedGamePosition{outcome,plies,next}を返す。
//   outcomeは手番側のwin/lose/draw。無限に続けて互いに負けを避けられるならdraw。
//   pliesは勝者が早く終わらせ、敗者が粘る場合の残り手数。drawなら-1。
//   nextはその手数を達成できる移動先。drawでは引き分けを保つ行先。終端は-1。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DIRECTED_GAME_DEFINED
#define SIRKIT_DIRECTED_GAME_DEFINED

enum class DirectedGameOutcome : std::uint8_t
{
    win,
    lose,
    draw,
};

struct DirectedGamePosition
{
    DirectedGameOutcome outcome = DirectedGameOutcome::draw;
    int plies = -1;
    int next = -1;
};

inline std::vector<DirectedGamePosition> solve_directed_game(
    int n, std::span<const std::pair<int, int>> edges)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0)
    {
        throw std::invalid_argument("directed game: negative vertex count");
    }
#endif
    using Outcome = DirectedGameOutcome;
    if (edges.empty())
    {
        return std::vector<DirectedGamePosition>(n, {Outcome::lose, 0, -1});
    }

    // 入辺が2本までなら始点を直接保存し、3本目からは {kList, リスト番号} に切り替える。
    constexpr int kEmpty = -1;
    constexpr int kList = -2;
    std::vector<DirectedGamePosition> result(n);
    std::vector<std::size_t> remaining(n);
    std::vector<std::array<int, 2>> rows(n, {kEmpty, kEmpty});
    std::vector<std::vector<int>> lists;
    lists.reserve(std::min<std::size_t>(n, edges.size() / 3));
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("directed game: endpoint out of range");
        }
#endif
        if (remaining[u]++ == 0)
        {
            result[u].next = v;
        }

        auto &[first, second] = rows[v];
        if (first == kList)
        {
            lists[second].push_back(u);
        }
        else if (first == kEmpty)
        {
            first = u;
        }
        else if (second == kEmpty)
        {
            second = u;
        }
        else
        {
            auto &list = lists.emplace_back();
            list.reserve(4);
            list.push_back(first);
            list.push_back(second);
            list.push_back(u);
            first = kList;
            second = static_cast<int>(lists.size() - 1);
        }
    }

    // 入辺を持つ頂点だけが他の局面に結果を伝える。
    std::vector<int> pending;
    pending.reserve(std::min<std::size_t>(n, edges.size()));
    int undecided = n;
    for (int v = 0; v < n; ++v)
    {
        if (remaining[v] == 0)
        {
            result[v] = {Outcome::lose, 0, -1};
            --undecided;
            if (rows[v][0] != kEmpty)
            {
                pending.push_back(v);
            }
        }
    }

    const auto incoming = [&](int v) -> std::span<const int>
    {
        const auto &[first, second] = rows[v];
        if (first == kList)
        {
            return lists[second];
        }
        return {rows[v].data(), second == kEmpty ? 1u : 2u};
    };
    // remaining が 0 の頂点は確定済み。負けへの最初の辺、または勝ちへの最後の辺で確定する。
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        const int v = pending[i];
        const auto position = result[v];
        const bool win = position.outcome == Outcome::win;
        for (int u : incoming(v))
        {
            auto &count = remaining[u];
            if (count == 0 || (win && --count != 0))
            {
                continue;
            }
            count = 0;
            result[u] = {win ? Outcome::lose : Outcome::win, position.plies + 1, v};
            --undecided;
            if (rows[u][0] != kEmpty)
            {
                pending.push_back(u);
            }
        }
    }

    // 終端に入る辺がなければ、最初に記録した辺で引き分けを保てる。
    // 勝敗が伝わった場合は、引き分け同士の辺を逆順にたどって入力順で最初の辺を残す。
    if (undecided != 0 && !pending.empty())
    {
        for (std::size_t i = edges.size(); i > 0; --i)
        {
            const auto [u, v] = edges[i - 1];
            if (remaining[u] != 0 && remaining[v] != 0)
            {
                result[u].next = v;
            }
        }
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


#include <string>
#include <string_view>
#include <utility>
#include <vector>

int main()
{
    constexpr int kAlphabet = 52;
    constexpr int kVertices = kAlphabet * kAlphabet * kAlphabet;
    const auto id = [](std::string_view triple)
    {
        int encoded = 0;
        for (const char ch : triple)
        {
            const int value = ch >= 'a' ? 26 + ch - 'a' : ch - 'A';
            encoded = encoded * kAlphabet + value;
        }
        return encoded;
    };

    int n{};
    verify_in >> n;
    std::vector<std::pair<int, int>> edges;
    edges.reserve(n);
    for (int i = 0; i < n; ++i)
    {
        std::string word;
        verify_in >> word;
        const std::string_view view(word);
        edges.emplace_back(id(view.substr(0, 3)), id(view.substr(view.size() - 3)));
    }
    using Outcome = sirkit::DirectedGameOutcome;
    const auto positions = sirkit::solve_directed_game(kVertices, edges);
    for (const auto &edge : edges)
    {
        switch (positions[edge.second].outcome)
        {
        case Outcome::lose:
            verify_out << "Takahashi\n";
            break;
        case Outcome::win:
            verify_out << "Aoki\n";
            break;
        case Outcome::draw:
            verify_out << "Draw\n";
            break;
        }
    }
}
