#include <cstring>
#include <memory>
#include <optional>

#ifndef SIRKIT_BINARY_MATRIX_DEFINED
#define SIRKIT_BINARY_MATRIX_DEFINED
class BinaryMatrix {
public:
    struct LinearSolution;
private:
    std::size_t rows_ = 0, cols_ = 0, stride_ = 0;
    std::vector<std::uint64_t> data_;
    static std::size_t stride_for(std::size_t cols) noexcept { return cols / 64 + (cols % 64 != 0); }
    static std::size_t storage_size(std::size_t rows, std::size_t stride) {
        const auto limit = std::vector<std::uint64_t>().max_size();
        if (stride && rows > limit / stride) throw std::length_error("BinaryMatrix capacity");
        return rows * stride;
    }
    void check_row(std::size_t row) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (row >= rows_) throw std::out_of_range("BinaryMatrix row");
#else
        (void)row;
#endif
    }
    void check_position(std::size_t row, std::size_t col) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (row >= rows_ || col >= cols_) throw std::out_of_range("BinaryMatrix position");
#else
        (void)row; (void)col;
#endif
    }
    void check_same_shape(const BinaryMatrix& other) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (rows_ != other.rows_ || cols_ != other.cols_) throw std::invalid_argument("BinaryMatrix shape");
#else
        (void)other;
#endif
    }
    // 0と1が最下位ビットだけで異なる環境では各バイトの上位7ビットを一括で検査する。
    void check_bits([[maybe_unused]] std::string_view bits) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (bits.size() != cols_) throw std::invalid_argument("BinaryMatrix row length");
        std::size_t i = 0;
#if '0' % 2 == 0
        constexpr auto zeros = UINT64_C(0x0101010101010101) * '0';
        for (; cols_ - i >= 8; i += 8) {
            std::uint64_t chunk;
            std::memcpy(&chunk, bits.data() + i, sizeof(chunk));
            if ((chunk ^ zeros) & UINT64_C(0xfefefefefefefefe))
                throw std::invalid_argument("BinaryMatrix row bit");
        }
#endif
        for (; i < cols_; ++i)
            if (bits[i] != '0' && bits[i] != '1') throw std::invalid_argument("BinaryMatrix row bit");
#endif
    }
    void check_square() const {
#ifndef SKIP_RUNTIME_CHECKS
        if (rows_ != cols_) throw std::invalid_argument("BinaryMatrix square");
#endif
    }
    void xor_suffix(std::size_t target, std::size_t source, std::size_t first_word) noexcept {
        const auto t = target * stride_, s = source * stride_;
        for (std::size_t word = first_word; word < stride_; ++word) data_[t + word] ^= data_[s + word];
    }
    // 右行列の Bits 行の部分集合ごとに XOR を作る。各表の先頭は空集合で常に0。
    template <std::size_t Bits>
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    [[gnu::always_inline]]
#endif
    void multiply_blocks(const BinaryMatrix &other, BinaryMatrix &result, std::size_t begin, std::size_t inner) const
    {
        constexpr std::size_t tile = 64, entries = std::size_t{1} << Bits;
        constexpr std::size_t groups = Bits == 8 ? 8 : 4;
        const auto width = other.stride_;
        const auto pitch = entries * std::min(width, tile);
        std::vector<std::uint64_t> table(groups * pitch);
        for (std::size_t col = 0; col < width; col += tile)
        {
            const auto words = std::min(tile, width - col);
            for (std::size_t first = begin; first < inner; first += groups * Bits)
            {
                for (std::size_t bit = 0; bit < groups * Bits; ++bit)
                {
                    const auto *source = other.data_.data() + (first + bit) * width + col;
                    auto *group = table.data() + (bit / Bits) * pitch;
                    const auto offset = (std::size_t{1} << (bit % Bits)) * words;
                    for (std::size_t i = 0; i < offset; i += words)
                        for (std::size_t j = 0; j < words; ++j)
                            group[offset + i + j] = group[i + j] ^ source[j];
                }
                for (std::size_t row = 0; row < rows_; ++row)
                {
                    auto mask = data_[row * stride_ + first / 64] >> (first % 64);
                    const std::uint64_t *selected[groups];
                    for (std::size_t g = 0; g < groups; ++g)
                    {
                        selected[g] = table.data() + g * pitch + (mask & (entries - 1)) * words;
                        mask >>= Bits;
                    }
                    auto *out = result.data_.data() + row * width + col;
                    for (std::size_t j = 0; j < words; ++j)
                    {
                        auto value = selected[0][j] ^ selected[1][j] ^ selected[2][j] ^ selected[3][j];
                        if constexpr (groups == 8)
                            value ^= selected[4][j] ^ selected[5][j] ^ selected[6][j] ^ selected[7][j];
                        out[j] ^= value;
                    }
                }
            }
        }
    }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    // 左の各行で少ない側を数える。合計が多ければ結果を書き始める前に表方式に戻る。
    [[gnu::target("avx2")]]
    bool multiply_by_exceptions(const BinaryMatrix& other, BinaryMatrix& result, std::size_t inner) const {
        const auto blocks = inner / 64, width = other.stride_;
        auto budget = rows_ * blocks / 4;
        std::vector<unsigned char> complement(rows_);
        for (std::size_t i = 0; i < rows_; ++i) {
            std::size_t ones = 0;
            for (std::size_t k = 0; k < blocks; ++k)
                ones += std::popcount(data_[i * stride_ + k]);
            const auto smaller = std::min(ones, inner - ones);
            if (smaller > budget) return false;
            budget -= smaller;
            complement[i] = ones > inner / 2;
        }
        // 1が多い行では、右の全行の和から0の位置の行をもう一度 XOR して消す。
        std::vector<std::uint64_t> total(width);
        for (std::size_t k = 0; k < inner; ++k)
            xor_words(total.data(), width, total.data(), other.data_.data() + k * width);
        for (std::size_t i = 0; i < rows_; ++i) {
            auto* out = result.data_.data() + i * width;
            if (complement[i]) std::copy_n(total.data(), width, out);
            for (std::size_t k = 0; k < blocks; ++k) {
                auto bits = data_[i * stride_ + k];
                bits ^= std::uint64_t{0} - complement[i];
                while (bits) {
                    const auto row = k * 64 + std::countr_zero(bits);
                    xor_words(out, width, out, other.data_.data() + row * width);
                    bits &= bits - 1;
                }
            }
        }
        return true;
    }
    // 左行列から同じ位置の64ビットを連続して読めるようにする。
    // 出力は256列ずつ集計し、右行列の8組の表を合わせて64 KiBに収める。
    [[gnu::target("avx2")]]
    void multiply_panels(const BinaryMatrix& other, BinaryMatrix& result, std::size_t inner) const {
        if (multiply_by_exceptions(other, result, inner)) return;
        constexpr std::size_t words = 4, batch = 64;
        struct alignas(32) Strip { std::uint64_t data[words]; };
        const auto width = other.stride_, blocks = inner / 64;
        // 隣の組の書き込みが同じキャッシュセットに集中しないように64バイトの隙間を空ける。
        const auto pitch = rows_ + 8;
        auto keys = std::make_unique_for_overwrite<std::uint64_t[]>(pitch * std::min(blocks, batch));
        std::vector<Strip> table(8 * 256), sums(rows_);
        for (std::size_t first = 0; first < blocks; first += batch) {
            const auto count = std::min(blocks - first, batch);
            for (std::size_t row = 0; row < rows_; ++row)
                for (std::size_t k = 0; k < count; ++k)
                    keys[k * pitch + row] = data_[row * stride_ + first + k];
            for (std::size_t col = 0; col < width; col += words) {
                const auto bytes = std::min(width - col, words) * sizeof(std::uint64_t);
                for (std::size_t k = 0; k < count; ++k) {
                    for (std::size_t g = 0; g < 8; ++g) {
                        auto* part = table.data() + g * 256;
                        for (unsigned b = 0; b < 8; ++b) {
                            const auto row = (first + k) * 64 + g * 8 + b;
                            Strip src{};
                            const auto* ptr = other.data_.data() + row * width + col;
                            if (bytes == sizeof(Strip)) std::memcpy(src.data, ptr, sizeof(Strip));
                            else std::memcpy(src.data, ptr, bytes);
                            const unsigned offset = 1u << b;
                            for (unsigned i = 0; i < offset; ++i)
                                for (std::size_t j = 0; j < words; ++j)
                                    part[offset + i].data[j] = part[i].data[j] ^ src.data[j];
                        }
                    }
                    for (std::size_t row = 0; row < rows_; ++row) {
                        const auto* p = reinterpret_cast<const unsigned char*>(&keys[k * pitch + row]);
                        for (std::size_t j = 0; j < words; ++j)
                            sums[row].data[j] ^= table[p[0]].data[j] ^ table[256 + p[1]].data[j]
                                ^ table[512 + p[2]].data[j] ^ table[768 + p[3]].data[j]
                                ^ table[1024 + p[4]].data[j] ^ table[1280 + p[5]].data[j]
                                ^ table[1536 + p[6]].data[j] ^ table[1792 + p[7]].data[j];
                    }
                }
                for (std::size_t row = 0; row < rows_; ++row) {
                    auto* out = result.data_.data() + row * width + col;
                    if (!first) std::memcpy(out, sums[row].data, bytes);
                    else xor_words(out, bytes / sizeof(std::uint64_t), out, sums[row].data);
                    sums[row] = {};
                }
            }
        }
    }
    [[gnu::target("avx2")]]
    void multiply_narrow(const BinaryMatrix& other, BinaryMatrix& result,
                         std::size_t begin, std::size_t inner) const {
        multiply_blocks<4>(other, result, begin, inner);
    }
    [[gnu::target("avx2")]]
    void multiply_wide(const BinaryMatrix &other, BinaryMatrix &result, std::size_t inner) const
    {
        multiply_blocks<8>(other, result, 0, inner);
    }
#endif
    // 行の連続部分を固定長に分け、アラインメントによらずまとめて XOR する。
    template<class... Sources>
    static void xor_words(std::uint64_t* dst, std::size_t n, Sources... src) noexcept {
        constexpr std::size_t block = 2;
        while (n >= block) {
            std::uint64_t a[block]{};
            auto add = [&](const std::uint64_t* p) {
                std::uint64_t b[block];
                std::memcpy(b, p, sizeof b);
                for (std::size_t i = 0; i < block; ++i) a[i] ^= b[i];
            };
            (add(src), ...);
            std::memcpy(dst, a, sizeof a);
            dst += block;
            ((src += block), ...);
            n -= block;
        }
        if (n) *dst = (*src ^ ...);
    }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    // 各バイトを8個ずつ複製し、位置ごとに異なるビットを文字に展開する。
    [[gnu::target("avx2")]]
    static void unpack_row_avx2(char* dst, const std::uint64_t* src, std::size_t words) noexcept {
        const auto repeat = _mm256_setr_epi64x(0, 0x0101010101010101LL,
                                               0x0202020202020202LL, 0x0303030303030303LL);
        const auto bit = _mm256_set1_epi64x(std::bit_cast<std::int64_t>(UINT64_C(0x8040201008040201)));
        for (std::size_t i = 0; i < words; ++i) {
            for (unsigned half = 0; half < 2; ++half) {
                const auto x = _mm256_set1_epi32(static_cast<int>(src[i] >> (half * 32)));
                const auto bytes = _mm256_shuffle_epi8(x, repeat);
                const auto ones = _mm256_cmpeq_epi8(_mm256_and_si256(bytes, bit), bit);
                const auto digits = _mm256_sub_epi8(_mm256_set1_epi8('0'), ones);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst + i * 64 + half * 32), digits);
            }
        }
    }
    // 32文字分の比較結果を1ビットずつ取り出し、下位から順に並べる。
    [[gnu::target("avx2")]]
    static void pack_row_avx2(std::uint64_t* dst, const char* text, std::size_t words) noexcept {
        const auto one = _mm256_set1_epi8('1');
        for (std::size_t i = 0; i < words; ++i) {
            const auto* p = text + i * 64;
            const auto lo = _mm256_cmpeq_epi8(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p)), one);
            const auto hi = _mm256_cmpeq_epi8(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p + 32)), one);
            dst[i] = static_cast<std::uint32_t>(_mm256_movemask_epi8(lo))
                   | (static_cast<std::uint64_t>(_mm256_movemask_epi8(hi)) << 32);
        }
    }
    [[gnu::target("avx2")]]
    void apply_determinant_avx2(std::size_t first, std::size_t col, const std::uint64_t* table) noexcept {
        const auto word = col / 64, length = stride_ - word;
        for (auto row = first; row < rows_; ++row) {
            auto* dst = data_.data() + row * stride_ + word;
            const auto m = static_cast<std::uint32_t>(*dst >> (col % 64));
            if (!m) continue;
            const auto* a = table + (m & 255u) * stride_;
            const auto* b = table + (256 + ((m >> 8) & 255u)) * stride_;
            const auto* c = table + (512 + ((m >> 16) & 255u)) * stride_;
            const auto* d = table + (768 + (m >> 24)) * stride_;
            std::size_t j = 0;
            for (; j + 4 <= length; j += 4) {
                using V = __m256i;
                auto x = _mm256_loadu_si256(reinterpret_cast<const V*>(dst + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(a + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(b + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(c + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(d + j));
                _mm256_storeu_si256(reinterpret_cast<V*>(dst + j), x);
            }
            for (; j < length; ++j) dst[j] ^= a[j] ^ b[j] ^ c[j] ^ d[j];
        }
    }
#endif
    // 行列式は32列、それ以外は8列ずつ支点を集めて残りの行を一括更新する。
    enum class Elimination { determinant, rank, solve, inverse };
    template <Elimination Mode>
    static std::size_t eliminate_blocks(BinaryMatrix& work, BinaryMatrix* companion,
            std::vector<std::uint8_t>* rhs, std::vector<std::size_t>* pivots) {
        constexpr bool Det = Mode == Elimination::determinant;
        constexpr unsigned step = Det ? 32 : 8;
        constexpr unsigned full = Det ? 0xffffffffu : 255u;
        constexpr bool Inverse = Mode == Elimination::inverse;
        constexpr bool Reduced = Mode == Elimination::solve;
        const auto width = work.stride_;
        BinaryMatrix table(Det ? 0 : 256, work.cols_);
        BinaryMatrix extra(Inverse ? 256 : 0, work.cols_);
        std::uint8_t values[256]{};
        std::size_t rank = 0;
        for (std::size_t col = 0; col < work.cols_ && rank < work.rows_; col += step) {
            const auto word = col / 64;
            auto key = [&](std::size_t row) {
                return static_cast<unsigned>(work.data_[row * width + word] >> (col % 64)) & full;
            };
            auto add = [&](std::size_t row, std::size_t source) {
                if (Det) {
                    auto* dst = work.data_.data() + row * width + word;
                    xor_words(dst, width - word, dst, work.data_.data() + source * width + word);
                } else work.xor_suffix(row, source, word);
                if (Inverse) companion->xor_suffix(row, source, 0);
                if (rhs) (*rhs)[row] ^= (*rhs)[source];
            };
            const auto first = rank;
            std::size_t pivot[step]{};
            unsigned mask = 0;
            auto exchange = [&](std::size_t x, std::size_t y) {
                work.swap_rows(x, y);
                if (Inverse) companion->swap_rows(x, y);
                if (rhs) std::swap((*rhs)[x], (*rhs)[y]);
            };
            // 支点列を単位行列に保ち、独立な行を1回の走査で集める。
            auto next = rank;
            for (; next < work.rows_ && mask != full; ++next) {
                if (!key(next)) continue;
                for (auto bits = key(next) & mask; bits; bits &= bits - 1)
                    add(next, pivot[std::countr_zero(bits)]);
                const auto bits = key(next);
                if (!bits) continue;
                const auto i = std::countr_zero(bits);
                const auto bit = 1u << i;
                for (auto k = first; k < rank; ++k) if (key(k) & bit) add(k, next);
                exchange(rank, next);
                mask |= bit;
                pivot[i] = rank++;
            }
            // 未確定の右辺の行 i は列 i までしか使わない。支点は [0,next) から
            // 選んだので、下の行へ足すときも右辺の先頭 next ビットだけでよい。
            const auto active = (next + 63) / 64;
            // 正方行列で支点のない列があれば、後続の列を調べても正則にはならない。
            if ((Inverse || Det) && rank < std::min(col + step, work.cols_)) return rank;
            if (!mask) continue;
            // 階数だけなら支点行の並べ替えは不要。
            if (Mode == Elimination::solve || Inverse) {
                // 列順に戻す。交換で後ろに移る支点の位置だけを更新する。
                auto dest = first;
                for (auto bits = mask; bits; bits &= bits - 1) {
                    const auto i = std::countr_zero(bits);
                    const auto source = pivot[i];
                    pivot[std::countr_zero(key(dest) & mask)] = source;
                    exchange(dest, source);
                    pivot[i] = dest++;
                    if (pivots) pivots->push_back(col + static_cast<std::size_t>(i));
                }
            }
            // 下に消す係数がなければ、左右の表を作らず次の列へ進める。
            if (!Reduced) while (next < work.rows_ && !key(next)) ++next;
            if (!Reduced && next == work.rows_) continue;
            if (Det) {
                // ここまで来るのは32列すべてに支点があるときだけ。8列ずつ4表に分ける。
                constexpr std::size_t groups = 4, entries = 256;
                // 直接加算の回数を制限し、疎な場合だけ表の構築を省く。
                unsigned additions = 0;
                for (; next < work.rows_ && additions < 64; ++next) {
                    for (auto bits = key(next); bits; bits &= bits - 1) {
                        add(next, pivot[std::countr_zero(bits)]);
                        ++additions;
                    }
                }
                if (next == work.rows_) continue;
                if (table.empty()) table.reset(groups * entries, work.cols_);
                auto* base = table.data_.data() + word;
                for (unsigned g = 0; g < groups; ++g) {
                    auto* group = base + g * entries * width;
                    for (unsigned m = 1; m < entries; ++m) {
                        const auto p = pivot[g * 8 + std::countr_zero(m)];
                        xor_words(group + m * width, width - word, group + (m & (m - 1)) * width,
                                  work.data_.data() + p * width + word);
                    }
                }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
                if (width - word >= 4 && __builtin_cpu_supports("avx2")) {
                    work.apply_determinant_avx2(next, col, base);
                    continue;
                }
#endif
                for (auto row = next; row < work.rows_; ++row) {
                    const auto m = key(row);
                    if (!m) continue;
                    auto* dst = work.data_.data() + row * width + word;
                    xor_words(dst, width - word, dst,
                              base + (m & 255u) * width,
                              base + (256 + ((m >> 8) & 255u)) * width,
                              base + (512 + ((m >> 16) & 255u)) * width,
                              base + (768 + (m >> 24)) * width);
                }
                continue;
            }
            // 支点列が単位行列なので、そこに立つビットが加える行を直接指定する。
            for (unsigned s = 0; s != mask;) {
                s = (s - mask) & mask;
                const auto prev = s & (s - 1);
                const auto row = pivot[std::countr_zero(s)];
                auto fill = [&](BinaryMatrix& dst, const BinaryMatrix& src, std::size_t start, std::size_t end) {
                    xor_words(dst.data_.data() + s * width + start, end - start,
                              dst.data_.data() + prev * width + start, src.data_.data() + row * width + start);
                };
                fill(table, work, word, width);
                if (Inverse) fill(extra, *companion, 0, active);
                if (rhs) values[s] = values[prev] ^ (*rhs)[row];
            }
            // すでに調べた非支点行はこの範囲が0。前のブロックの支点行と未走査の行だけが残る。
            auto apply = [&](std::size_t begin, std::size_t end) {
                for (auto row = begin; row < end; ++row) {
                    const auto s = key(row) & mask;
                    if (!s) continue;
                    auto* out = work.data_.data() + row * width + word;
                    xor_words(out, width - word, out, table.data_.data() + s * width + word);
                    if (Inverse) {
                        auto* right = companion->data_.data() + row * width;
                        xor_words(right, active, right, extra.data_.data() + s * width);
                    }
                    if (rhs) (*rhs)[row] ^= values[s];
                }
            };
            if (Reduced) apply(0, first);
            apply(next, work.rows_);
        }
        // 逆行列では対角の各ブロックが単位行列。右端から順に解くと、
        // 左辺は係数を読むだけでよく、更新するのは右辺だけになる。
        if (Inverse) {
            // 前進消去の表を再利用し、隣り合う2組をまとめて上の行に反映する。
            auto build = [&](BinaryMatrix& dst, std::size_t col) {
                const unsigned count = 1u << std::min<std::size_t>(8, work.cols_ - col);
                for (unsigned s = 1; s < count; ++s) {
                    const auto prev = s & (s - 1);
                    const auto row = col + std::countr_zero(s);
                    xor_words(dst.data_.data() + s * width, width, dst.data_.data() + prev * width,
                              companion->data_.data() + row * width);
                }
            };
            for (auto end = work.cols_; end > 8;) {
                const auto right = (end - 1) / 8 * 8;
                const auto left = right - 8;
                auto key = [&](std::size_t row, std::size_t col) {
                    return (work.data_[row * width + col / 64] >> (col % 64)) & 255u;
                };
                // 更新先が少なければ、最大510行の表を埋めるより直接足す方が安い。
                // 右の組を左の組に反映してから上の行を解くため、行番号の降順で処理する。
                constexpr std::size_t threshold = 16;
                std::size_t targets[threshold], count = 0;
                end = left;
                for (std::size_t row = 0; row < right; ++row) {
                    if (!key(row, right) && (row >= left || !key(row, left))) continue;
                    targets[count++] = row;
                    if (count == threshold) break;
                }
                if (count < threshold) {
                    while (count) {
                        const auto row = targets[--count];
                        auto add = [&](std::size_t col) {
                            for (auto bits = key(row, col); bits; bits &= bits - 1)
                                companion->xor_suffix(row, col + std::countr_zero(bits), 0);
                        };
                        add(right);
                        if (row < left) add(left);
                    }
                    continue;
                }
                const auto first = targets[0];
                build(extra, right);
                // 左の8行を確定してから、その組合せを求める。
                for (auto row = left; row < right; ++row) {
                    const auto s = key(row, right);
                    for (std::size_t j = 0; j < width; ++j)
                        companion->data_[row * width + j] ^= extra.data_[s * width + j];
                }
                build(table, left);
                for (auto row = first; row < left; ++row) {
                    const auto lo = key(row, left), hi = key(row, right);
                    if (!(lo | hi)) continue;
                    auto* out = companion->data_.data() + row * width;
                    xor_words(out, width, out, table.data_.data() + lo * width,
                              extra.data_.data() + hi * width);
                }
            }
        }
        return rank;
    }
    static std::size_t eliminate(BinaryMatrix& work, BinaryMatrix* companion,
                                             std::vector<std::uint8_t>* rhs, bool reduced, std::vector<std::size_t>* pivots = nullptr) {
        if (pivots) pivots->reserve(std::min(work.rows_, work.cols_));
        if (!work.rows_ || !work.cols_) return 0;
        if (work.rows_ >= 512 && work.cols_ >= 64) {
            if (companion) return eliminate_blocks<Elimination::inverse>(work, companion, nullptr, nullptr);
            if (reduced) return eliminate_blocks<Elimination::solve>(work, nullptr, rhs, pivots);
            return eliminate_blocks<Elimination::rank>(work, nullptr, nullptr, nullptr);
        }
        std::size_t rank = 0;
        for (std::size_t col = 0; col < work.cols_ && rank < work.rows_; ++col) {
            const std::size_t word = col / 64;
            const std::uint64_t mask = std::uint64_t{1} << (col % 64);
            auto pivot = rank;
            while (pivot < work.rows_ && !(work.data_[pivot * work.stride_ + word] & mask)) ++pivot;
            if (pivot == work.rows_) continue;
            work.swap_rows(rank, pivot);
            if (companion) companion->swap_rows(rank, pivot);
            if (rhs) std::swap((*rhs)[rank], (*rhs)[pivot]);
            const auto first = reduced ? std::size_t{0} : rank + 1;
            for (auto row = first; row < work.rows_; ++row) if (row != rank && (work.data_[row * work.stride_ + word] & mask)) {
                // pivot行のそれ以前の列は0なのでword途中からでも既存pivotを壊さない。
                work.xor_suffix(row, rank, word);
                if (companion) companion->xor_suffix(row, rank, 0);
                if (rhs) (*rhs)[row] ^= (*rhs)[rank];
            }
            if (pivots) pivots->push_back(col);
            ++rank;
        }
        return rank;
    }
public:
    explicit BinaryMatrix(std::size_t rows = 0, std::size_t cols = 0)
        : rows_(rows), cols_(cols), stride_(stride_for(cols)), data_(storage_size(rows, stride_)) {}
    BinaryMatrix(const BinaryMatrix&) = default;
    BinaryMatrix& operator=(const BinaryMatrix& other) { if (this != &other) { BinaryMatrix copy(other); swap(copy); } return *this; }
    BinaryMatrix(BinaryMatrix&& other) noexcept { swap(other); }
    BinaryMatrix& operator=(BinaryMatrix&& other) noexcept { if (this != &other) { clear(); swap(other); } return *this; }
    void swap(BinaryMatrix& other) noexcept { std::swap(rows_, other.rows_); std::swap(cols_, other.cols_); std::swap(stride_, other.stride_); data_.swap(other.data_); }
    friend void swap(BinaryMatrix& a, BinaryMatrix& b) noexcept { a.swap(b); }
    std::size_t rows() const noexcept { return rows_; }
    std::size_t cols() const noexcept { return cols_; }
    bool empty() const noexcept { return !rows_ || !cols_; }
    std::span<const std::uint64_t> row_words(std::size_t row) const {
        check_row(row); if (!stride_) return {};
        return std::span<const std::uint64_t>(data_).subspan(row * stride_, stride_);
    }
    bool test(std::size_t row, std::size_t col) const { check_position(row, col); return ((data_[row * stride_ + col / 64] >> (col % 64)) & 1) != 0; }
    bool operator()(std::size_t row, std::size_t col) const { return test(row, col); }
    BinaryMatrix& set(std::size_t row, std::size_t col, bool value = true) {
        check_position(row, col); auto& word = data_[row * stride_ + col / 64]; const auto mask = std::uint64_t{1} << (col % 64);
        if (value) word |= mask; else word &= ~mask; return *this;
    }
    std::string row_string(std::size_t row) const
    {
        const auto words = row_words(row);
        static constexpr auto bytes = [] {
            struct Table { char digits[256][8]; };
            Table table{};
            for (unsigned i = 0; i < 256; ++i)
                for (unsigned j = 0; j < 8; ++j)
                    table.digits[i][j] = static_cast<char>('0' + ((i >> j) & 1U));
            return table;
        }();
        std::string result(cols_, '0');
        std::size_t col = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        if (cols_ >= 64 && __builtin_cpu_supports("avx2")) {
            col = cols_ / 64 * 64;
            unpack_row_avx2(result.data(), words.data(), col / 64);
        }
#endif
        for (; cols_ - col >= 8; col += 8)
        {
            const auto byte = (words[col / 64] >> (col % 64)) & 255;
            std::memcpy(result.data() + col, bytes.digits[byte], 8);
        }
        for (; col < cols_; ++col)
            result[col] = ((words[col / 64] >> (col % 64)) & 1) ? '1' : '0';
        return result;
    }
    BinaryMatrix &set_row(std::size_t row, std::string_view bits)
    {
        check_row(row);
        check_bits(bits);
        std::size_t word = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        if (cols_ >= 64 && __builtin_cpu_supports("avx2")) {
            word = cols_ / 64;
            pack_row_avx2(data_.data() + row * stride_, bits.data(), word);
        }
#endif
        for (; word < stride_; ++word)
        {
            const auto start = word * 64;
            const auto length = std::min<std::size_t>(64, cols_ - start);
            std::uint64_t packed = 0;
            std::size_t i = 0;
            if constexpr (sizeof(std::uint64_t) == 8 && std::endian::native == std::endian::little && '0' % 2 == 0)
            {
                // 8文字の最下位ビットを、左から順に積の上位バイトのbit 0..7へ集める。
                for (; i + 8 <= length; i += 8)
                {
                    std::uint64_t chunk;
                    std::memcpy(&chunk, bits.data() + start + i, sizeof(chunk));
                    const auto byte = ((chunk & UINT64_C(0x0101010101010101)) * UINT64_C(0x0102040810204080)) >> 56;
                    packed |= byte << i;
                }
            }
            for (; i < length; ++i)
                packed |= std::uint64_t{bits[start + i] == '1'} << i;
            data_[row * stride_ + word] = packed;
        }
        return *this;
    }
    BinaryMatrix& flip(std::size_t row, std::size_t col) { check_position(row, col); data_[row * stride_ + col / 64] ^= std::uint64_t{1} << (col % 64); return *this; }
    void swap_rows(std::size_t a, std::size_t b) {
        check_row(a); check_row(b); if (a == b) return;
        for (std::size_t word = 0; word < stride_; ++word) std::swap(data_[a * stride_ + word], data_[b * stride_ + word]);
    }
    void xor_rows(std::size_t target, std::size_t source, std::size_t first_col = 0) {
        check_row(target); check_row(source);
#ifndef SKIP_RUNTIME_CHECKS
        if (first_col > cols_) throw std::out_of_range("BinaryMatrix first column");
#endif
        if (first_col == cols_) return;
        const auto first_word = first_col / 64;
        data_[target * stride_ + first_word] ^= data_[source * stride_ + first_word] & (~std::uint64_t{0} << (first_col % 64));
        xor_suffix(target, source, first_word + 1);
    }
    static BinaryMatrix identity(std::size_t n) { BinaryMatrix result(n, n); for (std::size_t i = 0; i < n; ++i) result.data_[i * result.stride_ + i / 64] |= std::uint64_t{1} << (i % 64); return result; }
    BinaryMatrix transpose() const {
        BinaryMatrix result(cols_, rows_); if (empty()) return result;
        if (cols_ == 1)
        {
            for (std::size_t word = 0; word < result.stride_; ++word)
            {
                const auto start = word * 64;
                const auto length = std::min<std::size_t>(64, rows_ - start);
                std::uint64_t packed = 0;
                for (std::size_t i = 0; i < length; ++i)
                    packed |= data_[start + i] << i;
                result.data_[word] = packed;
            }
            return result;
        }
        for (std::size_t row = 0; row < rows_; ++row) for (std::size_t col = 0; col < cols_; ++col)
            if ((data_[row * stride_ + col / 64] >> (col % 64)) & 1) result.data_[col * result.stride_ + row / 64] |= std::uint64_t{1} << (row % 64);
        return result;
    }
    BinaryMatrix multiply(const BinaryMatrix& other) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (cols_ != other.rows_) throw std::invalid_argument("BinaryMatrix product shape");
#endif
        BinaryMatrix result(rows_, other.cols_); if (!rows_ || !cols_ || !other.cols_) return result;
        if (other.cols_ >= 16)
        {
            std::size_t begin = 0;
            const std::size_t inner = rows_ >= 64 ? cols_ / 16 * 16 : 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
            if (rows_ >= 1024 && cols_ >= 512 && other.stride_ >= 16 && __builtin_cpu_supports("avx2"))
            {
                begin = cols_ / 64 * 64;
                multiply_panels(other, result, begin);
            }
            else if (rows_ >= 1536 && other.stride_ >= 8 && cols_ >= 64 && __builtin_cpu_supports("avx2"))
            {
                begin = cols_ / 64 * 64;
                multiply_wide(other, result, begin);
            }
#endif
            if (begin < inner) {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
                if (other.stride_ >= 4 && __builtin_cpu_supports("avx2"))
                    multiply_narrow(other, result, begin, inner);
                else
#endif
                    multiply_blocks<4>(other, result, begin, inner);
            }
            if (inner == cols_) return result;
            // 表に含めなかった列は、1の位置に対応する右行列の行だけを足す。
            for (std::size_t row = 0; row < rows_; ++row)
            {
                auto *out = result.data_.data() + row * other.stride_;
                for (std::size_t w = inner / 64; w < stride_; ++w)
                {
                    auto bits = data_[row * stride_ + w];
                    if (w == inner / 64) bits &= ~std::uint64_t{0} << (inner % 64);
                    while (bits)
                    {
                        const auto index = w * 64 + static_cast<std::size_t>(std::countr_zero(bits));
                        const auto *source = other.data_.data() + index * other.stride_;
                        for (std::size_t j = 0; j < other.stride_; ++j)
                            out[j] ^= source[j];
                        bits &= bits - 1;
                    }
                }
            }
            return result;
        }
        const auto transposed = other.transpose();
        for (std::size_t row = 0; row < rows_; ++row) for (std::size_t col = 0; col < other.cols_; ++col)
            if (reinsirk::detail::bitset_intersection_parity_words(data_.data() + row * stride_, transposed.data_.data() + col * transposed.stride_, stride_))
                result.data_[row * result.stride_ + col / 64] |= std::uint64_t{1} << (col % 64);
        return result;
    }
    BinaryMatrix operator*(const BinaryMatrix& other) const { return multiply(other); }
    BinaryMatrix& operator*=(const BinaryMatrix& other) { auto result = multiply(other); swap(result); return *this; }
    BinaryMatrix& operator+=(const BinaryMatrix& other) { check_same_shape(other); for (std::size_t i = 0; i < data_.size(); ++i) data_[i] ^= other.data_[i]; return *this; }
    BinaryMatrix& operator^=(const BinaryMatrix& other) { return *this += other; }
    friend BinaryMatrix operator+(BinaryMatrix a, const BinaryMatrix& b) { a += b; return a; }
    friend BinaryMatrix operator^(BinaryMatrix a, const BinaryMatrix& b) { a ^= b; return a; }
    bool operator==(const BinaryMatrix& other) const noexcept { return rows_ == other.rows_ && cols_ == other.cols_ && data_ == other.data_; }
    BinaryMatrix pow(std::uint64_t exponent) const {
        check_square(); auto result = identity(rows_); if (!exponent || !rows_) return result;
        auto base = *this;
        while (exponent) { if (exponent & 1) result *= base; exponent >>= 1; if (exponent) base *= base; }
        return result;
    }
private:
    struct WordBasis {
        std::uint64_t pivot[64]{};
        std::size_t count = 0;
        void insert(std::uint64_t bits) {
            while (bits) {
                auto& row = pivot[std::countr_zero(bits)];
                if (!row) {
                    row = bits;
                    ++count;
                    return;
                }
                bits ^= row;
            }
        }
    };
public:
    template<class NextRow>
    static std::size_t rank_from_rows(std::size_t rows, std::size_t cols, NextRow&& next_row) {
        if (!rows || !cols) return 0;
        if (cols <= 64) {
            WordBasis basis;
            BinaryMatrix row(1, cols);
            // 階数が確定しても全行を取得・検査し、不要になったビット変換だけを省く。
            for (std::size_t i = 0; i < rows; ++i) {
                if (basis.count == cols) {
                    row.check_bits(next_row());
                } else {
                    row.set_row(0, next_row());
                    basis.insert(row.data_[0]);
                }
            }
            return basis.count;
        }
        BinaryMatrix work(rows, cols);
        for (std::size_t i = 0; i < rows; ++i) work.set_row(i, next_row());
        return eliminate(work, nullptr, nullptr, false);
    }
    std::size_t rank() const {
        if (stride_ == 1) {
            WordBasis basis;
            for (auto bits : data_) {
                basis.insert(bits);
                if (basis.count == cols_) break;
            }
            return basis.count;
        }
        auto work = *this;
        return eliminate(work, nullptr, nullptr, false);
    }
    bool determinant() const {
        check_square();
        if (rows_ < 512) return rank() == rows_;
        auto work = *this;
        return eliminate_blocks<Elimination::determinant>(work, nullptr, nullptr, nullptr) == rows_;
    }
    std::optional<BinaryMatrix> inverse() const {
        check_square(); auto work = *this, result = identity(rows_);
        if (eliminate(work, &result, nullptr, true) != rows_) return std::nullopt;
        return result;
    }
    std::optional<LinearSolution> solve(std::span<const std::uint8_t> rhs) const;
    void reset(std::size_t rows = 0, std::size_t cols = 0) { BinaryMatrix next(rows, cols); swap(next); }
    void clear() noexcept { data_.clear(); rows_ = cols_ = stride_ = 0; }
};

struct BinaryMatrix::LinearSolution {
    std::vector<std::uint8_t> particular;
    BinaryMatrix kernel;
    std::vector<std::size_t> pivot_columns;
    LinearSolution() = default;
    LinearSolution(std::vector<std::uint8_t> value, BinaryMatrix basis, std::vector<std::size_t> pivots)
        : particular(std::move(value)), kernel(std::move(basis)), pivot_columns(std::move(pivots)) {}
    LinearSolution(const LinearSolution&) = default;
    LinearSolution& operator=(const LinearSolution& other) { if (this != &other) { LinearSolution copy(other); swap(copy); } return *this; }
    LinearSolution(LinearSolution&& other) noexcept { swap(other); }
    LinearSolution& operator=(LinearSolution&& other) noexcept {
        if (this != &other) { particular.clear(); kernel.clear(); pivot_columns.clear(); swap(other); } return *this;
    }
    void swap(LinearSolution& other) noexcept { particular.swap(other.particular); kernel.swap(other.kernel); pivot_columns.swap(other.pivot_columns); }
    friend void swap(LinearSolution& a, LinearSolution& b) noexcept { a.swap(b); }
};

inline std::optional<BinaryMatrix::LinearSolution> BinaryMatrix::solve(std::span<const std::uint8_t> rhs) const {
#ifndef SKIP_RUNTIME_CHECKS
    if (rhs.size() != rows_) throw std::invalid_argument("BinaryMatrix rhs length");
#endif
    if (!cols_) {
        for (std::size_t row = 0; row < rows_; ++row) {
#ifndef SKIP_RUNTIME_CHECKS
            if (rhs[row] > 1) throw std::invalid_argument("BinaryMatrix rhs bit");
#endif
            if (rhs[row]) return std::nullopt;
        }
        return LinearSolution{};
    }
    std::vector<std::uint8_t> values(rows_);
    for (std::size_t i = 0; i < rows_; ++i) {
#ifndef SKIP_RUNTIME_CHECKS
        if (rhs[i] > 1) throw std::invalid_argument("BinaryMatrix rhs bit");
#endif
        values[i] = rhs[i];
    }
    auto work = *this; std::vector<std::size_t> pivots; const auto rank = eliminate(work, nullptr, &values, true, &pivots);
    for (auto row = rank; row < rows_; ++row) if (values[row]) return std::nullopt;
    LinearSolution result{std::vector<std::uint8_t>(cols_), BinaryMatrix(cols_ - rank, cols_), std::move(pivots)};
    for (std::size_t row = 0; row < rank; ++row) result.particular[result.pivot_columns[row]] = values[row];
    std::size_t pivot = 0, basis = 0;
    for (std::size_t col = 0; col < cols_; ++col) {
        if (pivot < rank && result.pivot_columns[pivot] == col) { ++pivot; continue; }
        result.kernel.set(basis, col);
        for (std::size_t row = 0; row < rank; ++row) if (work.test(row, col)) result.kernel.set(basis, result.pivot_columns[row]);
        ++basis;
    }
    return result;
}
#endif
