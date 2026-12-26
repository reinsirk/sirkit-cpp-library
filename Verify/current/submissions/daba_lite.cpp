#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 08c12fe479213eeec654d49ecf33ae1e00b0772cce479cea7d1fc523418236c8
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/queue_operate_all_composite
// Submission: https://judge.yosupo.jp/submission/427390

// Library: DataStructure/DABA_Lite.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（DABA Lite、§6）: https://arxiv.org/abs/2009.13768
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/daba_lite.md
//
// API一覧
// DabaLite<T, Op>(capacity, identity, op=Op{}): 固定容量の空キュー。構築は O(capacity+1) 時間・領域。
// identity は左右の単位元。op(a,b) は const で呼べる結合演算。非可換でもよい。
// push_back(value) で末尾に追加、pop_front() で先頭を削除。満杯への追加と空からの削除は不可。
// all_prod() は先頭から順に合成した値。空なら identity。追加、削除、集約の結合は各最大 3、2、1 回。
// size(), capacity(), empty(), full(), clear() は要素数、容量、空判定、満杯判定、全削除。領域は再利用。
// 値の操作と結合を定数時間として各操作は最悪 O(1)。個々の元の値は取り出せない。
// T と Op はコピー可能で T のムーブ代入は noexcept。コピーは独立、移動元は容量 0。代入には例外を投げない交換が必要。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DABA_LITE_DEFINED
#define SIRKIT_DABA_LITE_DEFINED
template <class T, class Op>
class DabaLite
{
    static_assert(std::is_nothrow_move_assignable_v<T>);

    struct Cell
    {
        T value;
    };
    struct Window
    {
        std::size_t head = 0, end = 0; // 先頭と次に追加する位置
        std::size_t front = 0, back = 0; // 前半と後半の長さ
        std::size_t left = 0, right = 0; // 組み直しの両端。等しければ完了。
    };
    [[no_unique_address]] Op op_;
    T identity_, frozen_, tail_;
    std::size_t capacity_;
    // 自明な型は書き込むまで触れない。ほかの型は既定構築を要求せず、単位元から作る。
    static constexpr bool kTrivial = std::is_trivially_default_constructible_v<T> &&
                                     std::is_trivially_copyable_v<T> && std::is_trivially_copy_assignable_v<T>;
    using Cells = std::conditional_t<kTrivial, std::unique_ptr<Cell[]>, std::vector<Cell>>;
    Cells cells_;
    Window window_;

    static Cells make_cells(std::size_t capacity, const T &identity)
    {
        if constexpr (kTrivial)
        {
            return std::make_unique_for_overwrite<Cell[]>(capacity);
        }
        else
        {
            return Cells(capacity, Cell{identity});
        }
    }

    std::size_t successor(std::size_t i) const noexcept
    {
        return i + 1 == capacity() ? 0 : i + 1;
    }

    std::size_t predecessor(std::size_t i) const noexcept
    {
        return i == 0 ? capacity() - 1 : i - 1;
    }

    T join(const T &a, const T &b) const
    {
        return op_(a, b);
    }

    template <bool Insert>
    void advance(Window next, T &tail)
    {
        const auto gap = next.front - next.back;
        if (gap == 0) [[unlikely]]
        {
            // 前後が同じ長さになったら後半の積を固定し、両端から作り直す。
            T &first = cells_[next.head].value;
            first = join(first, tail);
            frozen_ = std::move(tail);
            // 左端と右端の積は確定した。未処理なのは半開区間 [left, right)。
            next.right = predecessor(next.end);
            next.left = successor(next.head);
            next.front += next.back;
            next.back = 0;
        }
        else
        {
            if (next.left != next.right)
            {
                const auto left = successor(next.left);
                T &a = cells_[next.left].value;
                const auto right = predecessor(next.right);
                T &b = cells_[right].value;
                // 両方の演算が成功してから書き戻す。
                T left_product = join(a, frozen_);
                if (left == right)
                {
                    // 最後に必要な右側の積は、組み直し開始時の後半全体の積。
                    b = std::move(frozen_);
                }
                else
                {
                    b = join(b, cells_[next.right].value);
                }
                next.right = right;
                next.left = left;
                a = std::move(left_product);
            }
            if constexpr (Insert)
            {
                tail_ = std::move(tail);
            }
        }
        window_ = next;
    }

public:
    explicit DabaLite(std::size_t capacity, const T &identity, Op op = Op{})
        : op_(std::move_if_noexcept(op)), identity_(identity), frozen_(identity), tail_(identity),
          capacity_(capacity), cells_(make_cells(capacity, identity))
    {
    }

    DabaLite(const DabaLite &other)
        : op_(other.op_), identity_(other.identity_), frozen_(other.frozen_), tail_(other.tail_),
          capacity_(other.capacity_), cells_(make_cells(capacity_, identity_)), window_(other.window_)
    {
        // 未使用の領域は読まず、折り返しを含む現在の窓だけを複製する。
        std::size_t pos = window_.head;
        for (std::size_t i = 0; i < size(); ++i)
        {
            cells_[pos] = std::as_const(other.cells_[pos]);
            if (++pos == capacity_)
            {
                pos = 0;
            }
        }
    }

    DabaLite(DabaLite &&other) noexcept(std::is_nothrow_copy_constructible_v<Op> && std::is_nothrow_copy_constructible_v<T>)
        : op_(std::as_const(other.op_)), identity_(std::as_const(other.identity_)),
          frozen_(std::as_const(other.frozen_)), tail_(std::as_const(other.tail_)),
          capacity_(std::exchange(other.capacity_, 0)), window_(std::exchange(other.window_, Window{}))
    {
        cells_.swap(other.cells_);
    }

    DabaLite &operator=(DabaLite other) noexcept
    {
        static_assert(std::is_nothrow_swappable_v<T> && std::is_nothrow_swappable_v<Op>);
        using std::swap;
        swap(op_, other.op_);
        swap(identity_, other.identity_);
        swap(frozen_, other.frozen_);
        swap(tail_, other.tail_);
        cells_.swap(other.cells_);
        swap(capacity_, other.capacity_);
        swap(window_, other.window_);
        return *this;
    }

    std::size_t size() const noexcept
    {
        return window_.front + window_.back;
    }

    std::size_t capacity() const noexcept
    {
        return capacity_;
    }

    bool empty() const noexcept
    {
        return window_.front == 0;
    }

    bool full() const noexcept
    {
        return size() == capacity();
    }

    void clear() noexcept
    {
        window_ = {};
    }

    void push_back(const T &value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (full())
        {
            throw std::length_error("DabaLite: full");
        }
#endif
        cells_[window_.end].value = value;
        const auto end = successor(window_.end);
        // 要素数が0または1なら追加した時点で前半全体の積が完成する。
        if (window_.front <= 1)
        {
            if (window_.front != 0)
            {
                T &first = cells_[window_.head].value;
                first = join(first, value);
            }
            window_.end = end;
            ++window_.front;
            return;
        }
        auto next = window_;
        T tail = next.back == 0 ? value : join(tail_, value);
        next.end = end;
        ++next.back;
        advance<true>(next, tail);
    }

    void pop_front()
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (empty())
        {
            throw std::out_of_range("DabaLite: empty");
        }
#endif
        auto next = window_;
        // 空でなければ前半の方が長い。前半が1個のとき、後半は空。
        if (next.front == 1)
        {
            clear();
            return;
        }
        next.head = successor(next.head);
        --next.front;
        if (next.front == 1)
        {
            if (next.back != 0)
            {
                T &first = cells_[next.head].value;
                first = join(first, tail_);
                next.front = 2;
                next.back = 0;
            }
            window_ = next;
            return;
        }
        advance<false>(next, tail_);
    }

    T all_prod() const
    {
        if (empty())
        {
            return identity_;
        }
        const T &first = cells_[window_.head].value;
        return window_.back == 0 ? first : join(first, tail_);
    }
};
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_DISABLE_MMAP)
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
#include <immintrin.h>
#endif

namespace
{
// 操作番号は1桁、ほかの整数は1〜9桁。1区切りなら1操作は最長22バイト。
class QueueInput
{
    static constexpr unsigned powers[] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000};
    static constexpr std::size_t kBlock = 1 << 16;
    // 操作番号と区切りの2バイト、続く2項の一括読込の32バイト。
    static constexpr std::ptrdiff_t kReadAhead = 2 + 32;
    // 先頭より8バイト前まで、末尾より32バイト先まで読めるようにする。
    unsigned char storage_[8 + kBlock + 32]{};
    unsigned char *const data_ = storage_ + 8;
    const unsigned char *begin_ = data_, *pos_ = data_, *end_ = data_;
    const unsigned char *map_end_ = nullptr;
#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_DISABLE_MMAP)
    void *mapping_ = MAP_FAILED;
    std::size_t mapped_size_ = 0;
    static constexpr std::size_t kChunk = 512 * 1024;

    // end_ は次に領域を返す目安にも使う。kReadAhead バイトを切ったときに
    // 先頭の kChunk バイトを返しても、直前8バイトを参照できる位置まで進めておく。
    void set_window_end()
    {
        const auto left = static_cast<std::size_t>(map_end_ - begin_);
        constexpr auto keep = kChunk + kReadAhead + 8;
        end_ = begin_ + (left < keep ? left : keep);
    }
#endif

    // 残りの欄を読み切れる位置まで補充する。空白が続いたときもここで読み直す。
    void prepare()
    {
        for (;;)
        {
            if (end_ - pos_ < kReadAhead)
            {
                if (pos_ > end_) throw std::runtime_error("missing integer");
#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_DISABLE_MMAP)
                if (begin_ != data_ && end_ != map_end_)
                {
                    ::madvise(const_cast<unsigned char *>(begin_), kChunk, MADV_DONTNEED);
                    begin_ += kChunk;
                    set_window_end();
                    continue;
                }
#endif
                // マップの末尾では、実在するバイトだけを余白付きバッファに移す。
                const auto remaining = static_cast<std::size_t>(end_ - pos_);
                std::memmove(data_, pos_, remaining);
                begin_ = pos_ = data_;
                auto loaded = remaining;
                if (!map_end_)
                {
                    loaded += std::fread(data_ + remaining, 1, kBlock - remaining, stdin);
                }
                end_ = data_ + loaded;
                std::memset(data_ + loaded, 0, 32);
                if (!loaded) throw std::runtime_error("missing integer");
            }
            if (*pos_ > ' ') return;
            ++pos_;
        }
    }

public:
    QueueInput()
    {
#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_DISABLE_MMAP)
        // 大きな通常ファイルを先頭から読む場合だけマップし、パイプや失敗時は fread。
        struct stat info{};
        if (::fstat(STDIN_FILENO, &info) == 0 && S_ISREG(info.st_mode) &&
            info.st_size >= static_cast<std::ptrdiff_t>(kBlock) && info.st_size <= PTRDIFF_MAX &&
            ::lseek(STDIN_FILENO, 0, SEEK_CUR) == 0 && std::ftell(stdin) == 0)
        {
            mapped_size_ = static_cast<std::size_t>(info.st_size);
            mapping_ = ::mmap(nullptr, mapped_size_, PROT_READ, MAP_PRIVATE, STDIN_FILENO, 0);
            if (mapping_ != MAP_FAILED)
            {
                pos_ = begin_ = static_cast<const unsigned char *>(mapping_);
                map_end_ = pos_ + mapped_size_;
                set_window_end();
            }
        }
#endif
        prepare();
    }
    QueueInput(const QueueInput &) = delete;
    QueueInput &operator=(const QueueInput &) = delete;
    ~QueueInput()
    {
#if defined(__linux__) && defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_DISABLE_MMAP)
        if (mapping_ != MAP_FAILED) ::munmap(mapping_, mapped_size_);
#endif
    }

    unsigned type()
    {
        if (end_ - pos_ < kReadAhead || *pos_ <= ' ') [[unlikely]] prepare();
        const auto value = *pos_ - '0';
        pos_ += 2;
        return value;
    }

    std::array<std::uint32_t, 2> pair()
    {
        const auto *p = pos_;
        if (p[1] <= ' ' && p[3] <= ' ' && p[0] > ' ' && p[2] > ' ')
        {
            pos_ += 4;
            return {static_cast<unsigned>(p[0] - '0'), static_cast<unsigned>(p[2] - '0')};
        }
#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
        // 2つの整数の終端を同時に探す。空白が続いた場合は1個ずつ読み直す。
        const auto bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
        const auto delimiters = static_cast<unsigned>(_mm256_movemask_epi8(_mm256_cmpgt_epi8(_mm256_set1_epi8('0'), bytes)));
        const unsigned first = std::countr_zero(delimiters);
        const unsigned end = std::countr_zero(delimiters & (delimiters - 1));
        // 終端の8バイト手前から読むので、マップ先頭付近では通常の読取りへ戻す。
        if (first != 0 && end > first + 1 && p - begin_ >= 7)
        {
            const unsigned second = end - first - 1;
            pos_ += end + 1;
            // 各欄で先頭の1桁を除く下位8桁を右詰めにし、2桁、4桁、8桁とまとめる。
            static constexpr auto masks = []
            {
                std::array<std::uint64_t, 10> table{};
                for (int i = 2; i <= 9; ++i)
                    table[i] = 0x0f0f0f0f0f0f0f0fULL << (8 * (9 - i));
                return table;
            }();
            std::uint64_t lo, hi;
            std::memcpy(&lo, p + first - 8, 8);
            std::memcpy(&hi, p + end - 8, 8);
            auto digits = _mm_and_si128(_mm_set_epi64x(hi, lo), _mm_set_epi64x(masks[second], masks[first]));
            auto pairs = _mm_maddubs_epi16(digits, _mm_set1_epi16(0x010a));
            auto quads = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
            auto both = _mm_madd_epi16(_mm_packs_epi32(quads, quads), _mm_set1_epi32(0x00012710));
            return {static_cast<unsigned>(*p - '0') * powers[first - 1] + static_cast<unsigned>(_mm_cvtsi128_si32(both)),
                    static_cast<unsigned>(p[first + 1] - '0') * powers[second - 1] + static_cast<unsigned>(_mm_extract_epi32(both, 1))};
        }
#endif
        return {number(), number()};
    }

    std::uint32_t number()
    {
        if (*pos_ <= ' ') [[unlikely]] prepare();
        const auto *p = pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        if constexpr (std::endian::native == std::endian::little)
        {
            // 先頭の1桁を除くと8桁以内。数字ではビット4が立ち、空白と番兵では立たない。
            std::uint64_t word;
            std::memcpy(&word, p + 1, 8);
            const unsigned count = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            pos_ += count + 2;
            const unsigned head = *p - '0';
            word = (word << (8 * (8 - count))) & 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            return head * powers[count] + static_cast<unsigned>(quads) * 10000 + static_cast<unsigned>(quads >> 32);
        }
        std::uint32_t value = 0;
        while (*p > ' ') value = value * 10 + (*p++ - '0');
        pos_ = p + 1;
        return value;
    }
};

// 法は10億未満。3桁と改行を1組にしておき、上の組の改行は次の組で上書きする。
char *write_answer(char *out, std::uint32_t value)
{
    static constexpr auto table = []
    {
        std::array<char, 4000> digits{};
        for (unsigned i = 0; i < 1000; ++i)
        {
            digits[4 * i] = static_cast<char>('0' + i / 100);
            digits[4 * i + 1] = static_cast<char>('0' + i / 10 % 10);
            digits[4 * i + 2] = static_cast<char>('0' + i % 10);
            digits[4 * i + 3] = '\n';
        }
        return digits;
    }();
    if (value < 10)
    {
        *out++ = static_cast<char>('0' + value);
        *out++ = '\n';
        return out;
    }
    if (value < 1'000'000)
    {
        out = std::to_chars(out, out + 6, value).ptr;
        *out++ = '\n';
        return out;
    }
    // 上位3桁は先頭のゼロを省き、4バイト目には実際の桁数を持たせる。
    static constexpr auto leading = []
    {
        std::array<std::array<char, 4>, 1000> digits{};
        for (unsigned i = 0; i < 1000; ++i)
        {
            const unsigned skip = (i < 10) + (i < 100);
            for (unsigned j = skip; j < 3; ++j)
                digits[i][j - skip] = table[4 * i + j];
            digits[i][3] = static_cast<char>(3 - skip);
        }
        return digits;
    }();
    const auto first = leading[value / 1'000'000];
    std::memcpy(out, first.data(), 4);
    out += first[3];
    std::memcpy(out, table.data() + 4 * (value / 1000 % 1000), 4);
    std::memcpy(out + 3, table.data() + 4 * (value % 1000), 4);
    return out + 7;
}

struct Affine
{
    std::uint32_t a, b;
};
constexpr std::uint32_t kMod = 998244353;
} // namespace

int main()
{
    QueueInput in;
    std::array<char, 32768> buffer;
    auto *out = buffer.data();
    auto q = in.number();
    sirkit::DabaLite queue(q, Affine{1, 0}, [](Affine f, Affine g) -> Affine
    {
        const std::uint64_t a = g.a;
        return {static_cast<std::uint32_t>(a * f.a % kMod), static_cast<std::uint32_t>((a * f.b + g.b) % kMod)};
    });
    while (q-- != 0)
    {
        const auto type = in.type();
        if (type == 0)
        {
            const auto [a, b] = in.pair();
            queue.push_back({a, b});
        }
        else if (type == 1)
        {
            queue.pop_front();
        }
        else
        {
            const auto x = in.number();
            const auto [a, b] = queue.all_prod();
            if (out > buffer.data() + buffer.size() - 10)
            {
                const auto size = static_cast<std::size_t>(out - buffer.data());
                if (std::fwrite(buffer.data(), 1, size, stdout) != size) return 1;
                out = buffer.data();
            }
            out = write_answer(out, static_cast<std::uint32_t>((std::uint64_t{a} * x + b) % kMod));
        }
    }
    const auto size = static_cast<std::size_t>(out - buffer.data());
    return std::fwrite(buffer.data(), 1, size, stdout) == size ? 0 : 1;
}
