// Verify: ローカル独立検査

// Library: String/RollingHash.cpp
// SPDX-License-Identifier: CC0-1.0 AND LicenseRef-SplitMix64-Public-Domain
// SplitMix64の最終混合: https://prng.di.unimi.it/splitmix64.c（LICENSES/LicenseRef-SplitMix64-Public-Domain.txt）
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rolling_hash.md
//
// API一覧
// [RollingHash]
// RollingHash(s, base): 符号なしバイト列をO(|s|+1)時間・空間で構築。base<2は10、base>modulus-2はmodulus-10に補正。
// RollingHash(values,base[,encode]): vectorの各要素を整数に写して構築。既定では要素自身を使う。
// 64ビット以下の整数の全域に対応。charは符号なしバイト。[-symbol_limit,symbol_limit)の外は混合してから法に写す。symbol_limit=2^59。
// modulus: ハッシュの法2^61-1。ハッシュ値は常に[0,modulus)。
// get(l,r): 半開区間[l,r)のハッシュ、whole(): 全体のハッシュをO(1)で返す。空区間は0。
// size(), empty(), base(): 長さ・空判定・補正後の底をO(1)で返す。
// concat(left,right,right_length): 同じ底の正規化済みハッシュを連結してO(1)で返す。right_length<=size()。
// equal(l,r,other,ol,orr): 同じ底の2区間の長さとハッシュをO(1)で比較する。
// lcp(l,other,ol,limit): 同じ底の接尾辞の最長共通接頭辞長をlimit以下でO(log(min(残長,limit)+1))で返す。
// compare(l,r,other,ol,orr): 同じ底の2区間を整数（文字列は符号なしバイト）の辞書順で比較。-1/0/1。O(log(短い方の長さ+1))。
// 比較にはハッシュ衝突による誤判定の可能性がある。検査有効時は不正な範囲にout_of_range、底・ハッシュにinvalid_argument。
// assign(s): 現在の底で再構築し容量・利用可能な累乗表を再利用、O(旧長+|s|+1)上界、強い例外保証。clear(): 空へ戻して底・容量を保持、O(旧長+1)上界、noexcept。
// assign(values[,encode]): 底を保ってvectorから再構築。encodeや確保の失敗時は元の状態を保つ。
// AVX2対応x86_64では長さ4096以上の構築を並列化。SIRKIT_DISABLE_SIMDで専用処理とCPU判定を除外。
// 元文字列は保持しない。コピーはO(n+1)で独立、代入は容量を再利用し強い例外保証。ムーブ元は空（自己ムーブ代入は保持）。swapはO(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    defined(__x86_64__) && defined(__SIZEOF_INT128__) && \
    !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
#include <array>
#include <immintrin.h>
#endif
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ROLLING_HASH_DEFINED
#define SIRKIT_ROLLING_HASH_DEFINED

namespace detail {
inline void CheckRollingHashCapacity(std::size_t size, std::size_t maximum) {
    if (size >= maximum / 2) throw std::length_error("RollingHash: capacity overflow");
}
}

class RollingHash {
public:
    static constexpr std::uint64_t modulus = (std::uint64_t{1} << 61) - 1;
    static constexpr std::int64_t symbol_limit = std::int64_t{1} << 59;

    RollingHash(std::string_view s, std::uint64_t base)
        : base_(normalize_base(base)) {
        detail::CheckRollingHashCapacity(s.size(), data_.max_size());
        data_.resize(s.size() + 1);
        power_data_.resize(s.size() + 1);
        const std::size_t offset = s.size() + 1;
        offset_ = offset;
        Entry* const prefixes = data_.data();
        Entry* const powers = power_data_.data();
        powers_ = powers;
        const std::uint64_t factor = base_;
        std::uint64_t hash = 0;
        std::uint64_t power = 1;
        prefixes[0].value = hash;
        powers[0].value = power;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    defined(__x86_64__) && defined(__SIZEOF_INT128__) && \
    !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        if (s.size() >= 4096 && can_build_avx2()) {
            build_blocks_avx2<true>(s, factor, prefixes, powers);
            return;
        }
#endif
#if defined(__GNUC__) && !defined(__clang__) && defined(__x86_64__) && \
    (!defined(__SIZEOF_INT128__) || defined(SIRKIT_FORCE_STANDARD_ARITHMETIC))
        std::size_t i = 0;
        for (; s.size() - i >= 4; i += 4) {
            const auto byte0 = static_cast<unsigned char>(s[i + 0]);
            hash = multiply_add_byte(hash, factor, byte0);
            power = multiply(power, factor);
            prefixes[i + 1].value = hash;
            powers[i + 1].value = power;

            const auto byte1 = static_cast<unsigned char>(s[i + 1]);
            hash = multiply_add_byte(hash, factor, byte1);
            power = multiply(power, factor);
            prefixes[i + 2].value = hash;
            powers[i + 2].value = power;

            const auto byte2 = static_cast<unsigned char>(s[i + 2]);
            hash = multiply_add_byte(hash, factor, byte2);
            power = multiply(power, factor);
            prefixes[i + 3].value = hash;
            powers[i + 3].value = power;

            const auto byte3 = static_cast<unsigned char>(s[i + 3]);
            hash = multiply_add_byte(hash, factor, byte3);
            power = multiply(power, factor);
            prefixes[i + 4].value = hash;
            powers[i + 4].value = power;
        }
        for (; i < s.size(); ++i) {
            const auto byte = static_cast<unsigned char>(s[i]);
            hash = multiply_add_byte(hash, factor, byte);
            power = multiply(power, factor);
            prefixes[i + 1].value = hash;
            powers[i + 1].value = power;
        }
#else
        for (std::size_t i = 0; i < s.size(); ++i) {
            const auto byte = static_cast<unsigned char>(s[i]);
            hash = multiply_add_byte(hash, factor, byte);
            power = multiply(power, factor);
            prefixes[i + 1].value = hash;
            powers[i + 1].value = power;
        }
#endif
    }

    template <class T, class Allocator, class Encode = std::identity>
        requires (std::integral<std::remove_cvref_t<std::invoke_result_t<Encode &, const T &>>>
                  && sizeof(std::remove_cvref_t<std::invoke_result_t<Encode &, const T &>>) <= sizeof(std::uint64_t))
    RollingHash(const std::vector<T, Allocator> &values, std::uint64_t base, Encode encode = {})
        : base_(normalize_base(base))
    {
        detail::CheckRollingHashCapacity(values.size(), data_.max_size());
        offset_ = values.size() + 1;
        data_.resize(offset_);
        power_data_.resize(offset_);
        powers_ = power_data_.data();
        data_[0].value = 0;
        power_data_[0].value = 1;
        using Integer = std::remove_cvref_t<std::invoke_result_t<Encode &, const T &>>;
        constexpr bool wide = std::numeric_limits<Integer>::digits >= 59;
        if constexpr (wide)
        {
            symbols_.reserve(values.size());
            signed_symbols_ = std::signed_integral<Integer>;
        }
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const Integer value = std::invoke(encode, static_cast<const T &>(values[i]));
            if constexpr (wide)
            {
                symbols_.push_back(static_cast<std::uint64_t>(value));
            }
            const auto key = encode_symbol(value);
            data_[i + 1].value = add(multiply(data_[i].value, base_), key);
            power_data_[i + 1].value = multiply(power_data_[i].value, base_);
        }
    }

    void assign(std::string_view s) {
        detail::CheckRollingHashCapacity(s.size(), data_.max_size());
        const std::size_t count = s.size() + 1;
        const bool reuse_powers = power_data_.size() >= count;
        // 両方の確保を先に終え、失敗時も内容と非所有ポインタを保つ。
        data_.reserve(count);
        power_data_.reserve(count);
        data_.resize(count);
        power_data_.resize(count);
        symbols_.clear();
        offset_ = count;
        powers_ = power_data_.data();
        Entry* const prefixes = data_.data();
        Entry* const powers = power_data_.data();
        const std::uint64_t factor = base_;
        std::uint64_t hash = 0;
        prefixes[0].value = hash;
        powers[0].value = 1;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    defined(__x86_64__) && defined(__SIZEOF_INT128__) && \
    !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        if (reuse_powers && s.size() >= 4096 && can_build_avx2()) {
            build_blocks_avx2<false>(s, factor, prefixes, powers);
            return;
        }
        if (!reuse_powers && s.size() >= 4096 && can_build_avx2()) {
            build_blocks_avx2<true>(s, factor, prefixes, powers);
            return;
        }
#endif
        if (reuse_powers) {
#if defined(__GNUC__) && !defined(__clang__) && defined(__x86_64__) && \
    (!defined(__SIZEOF_INT128__) || defined(SIRKIT_FORCE_STANDARD_ARITHMETIC))
            std::size_t i = 0;
            for (; s.size() - i >= 4; i += 4) {
                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 0]));
                prefixes[i + 1].value = hash;

                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 1]));
                prefixes[i + 2].value = hash;

                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 2]));
                prefixes[i + 3].value = hash;

                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 3]));
                prefixes[i + 4].value = hash;
            }
            for (; i < s.size(); ++i) {
                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i]));
                prefixes[i + 1].value = hash;
            }
#else
            for (std::size_t i = 0; i < s.size(); ++i) {
                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i]));
                prefixes[i + 1].value = hash;
            }
#endif
        } else {
            std::uint64_t power = 1;
#if defined(__GNUC__) && !defined(__clang__) && defined(__x86_64__) && \
    (!defined(__SIZEOF_INT128__) || defined(SIRKIT_FORCE_STANDARD_ARITHMETIC))
            std::size_t i = 0;
            for (; s.size() - i >= 4; i += 4) {
                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 0]));
                power = multiply(power, factor);
                prefixes[i + 1].value = hash;
                powers[i + 1].value = power;

                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 1]));
                power = multiply(power, factor);
                prefixes[i + 2].value = hash;
                powers[i + 2].value = power;

                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 2]));
                power = multiply(power, factor);
                prefixes[i + 3].value = hash;
                powers[i + 3].value = power;

                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i + 3]));
                power = multiply(power, factor);
                prefixes[i + 4].value = hash;
                powers[i + 4].value = power;
            }
            for (; i < s.size(); ++i) {
                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i]));
                power = multiply(power, factor);
                prefixes[i + 1].value = hash;
                powers[i + 1].value = power;
            }
#else
            for (std::size_t i = 0; i < s.size(); ++i) {
                hash = multiply_add_byte(hash, factor, static_cast<unsigned char>(s[i]));
                power = multiply(power, factor);
                prefixes[i + 1].value = hash;
                powers[i + 1].value = power;
            }
#endif
        }
    }

    void clear() noexcept {
        data_.clear(); power_data_.clear(); symbols_.clear();
        offset_ = 0; powers_ = nullptr;
    }

    template <class T, class Allocator, class Encode = std::identity>
        requires (std::integral<std::remove_cvref_t<std::invoke_result_t<Encode &, const T &>>>
                  && sizeof(std::remove_cvref_t<std::invoke_result_t<Encode &, const T &>>) <= sizeof(std::uint64_t))
    void assign(const std::vector<T, Allocator> &values, Encode encode = {})
    {
        RollingHash replacement(values, base_, std::move(encode));
        swap(replacement);
    }

    RollingHash(const RollingHash& other)
        : data_(other.data_), power_data_(other.power_data_),
          symbols_(other.symbols_), signed_symbols_(other.signed_symbols_),
          base_(other.base_), offset_(other.offset_),
          powers_(data_.empty() ? nullptr : power_data_.data()) {}

    RollingHash& operator=(const RollingHash& other) {
        if (this != &other) {
            symbols_.reserve(other.symbols_.size());
            data_.reserve(other.data_.size());
            power_data_.reserve(other.power_data_.size());
            data_.resize(other.data_.size());
            power_data_.resize(other.power_data_.size());
            symbols_.resize(other.symbols_.size());
            // Entryはtrivially copyable。独立した配列間で、構築済み要素の表現を写す。
            if (!other.data_.empty()) {
                std::memcpy(data_.data(), other.data_.data(), other.data_.size() * sizeof(Entry));
                std::memcpy(power_data_.data(), other.power_data_.data(), other.power_data_.size() * sizeof(Entry));
            }
            std::copy(other.symbols_.begin(), other.symbols_.end(), symbols_.begin());
            signed_symbols_ = other.signed_symbols_;
            base_ = other.base_;
            offset_ = other.offset_;
            powers_ = data_.empty() ? nullptr : power_data_.data();
        }
        return *this;
    }

    RollingHash(RollingHash&& other) noexcept
        : data_(std::move(other.data_)), power_data_(std::move(other.power_data_)),
          symbols_(std::move(other.symbols_)), signed_symbols_(other.signed_symbols_),
          base_(other.base_), offset_(other.offset_),
          powers_(other.powers_) {
        other.data_.clear();
        other.power_data_.clear();
        other.symbols_.clear();
        other.offset_ = 0;
        other.powers_ = nullptr;
    }

    RollingHash& operator=(RollingHash&& other) noexcept {
        if (this != &other) {
            data_ = std::move(other.data_);
            power_data_ = std::move(other.power_data_);
            symbols_ = std::move(other.symbols_);
            signed_symbols_ = other.signed_symbols_;
            base_ = other.base_;
            offset_ = other.offset_;
            powers_ = other.powers_;
            other.data_.clear();
            other.power_data_.clear();
            other.symbols_.clear();
            other.offset_ = 0;
            other.powers_ = nullptr;
        }
        return *this;
    }

    void swap(RollingHash& other) noexcept {
        data_.swap(other.data_);
        power_data_.swap(other.power_data_);
        symbols_.swap(other.symbols_);
        std::swap(signed_symbols_, other.signed_symbols_);
        std::swap(base_, other.base_);
        std::swap(offset_, other.offset_);
        std::swap(powers_, other.powers_);
    }

    friend void swap(RollingHash& left, RollingHash& right) noexcept {
        left.swap(right);
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return offset_ == 0 ? 0 : offset_ - 1;
    }

    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }

    [[nodiscard]] std::uint64_t base() const noexcept {
        return base_;
    }

    [[nodiscard]] std::uint64_t whole() const noexcept {
        return offset_ == 0 ? 0 : data_[offset_ - 1].value;
    }

    [[nodiscard]] std::uint64_t get(std::size_t l, std::size_t r) const {
#ifndef SKIP_RUNTIME_CHECKS
        check_range(l, r);
#endif
        return get_unchecked(l, r);
    }

    [[nodiscard]] std::uint64_t concat(std::uint64_t left,
                                     std::uint64_t right,
                                     std::size_t right_length) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (right_length > size()) {
            throw std::out_of_range("RollingHash: concatenation length");
        }
        if (left >= modulus || right >= modulus) {
            throw std::invalid_argument("RollingHash: noncanonical hash");
        }
#endif
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        if (right_length == 0) return add(left, right);
        const __uint128_t product =
            static_cast<__uint128_t>(left) * powers_[right_length].value + right;
        const std::uint64_t folded =
            (static_cast<std::uint64_t>(product) & modulus) +
            static_cast<std::uint64_t>(product >> 61);
        return folded >= modulus ? folded - modulus : folded;
#else
        return add(right_length == 0 ? left
                                    : multiply(left, powers_[right_length].value),
                   right);
#endif
    }

    [[nodiscard]] bool equal(std::size_t l, std::size_t r,
                             const RollingHash& other,
                             std::size_t ol, std::size_t orr) const {
#ifndef SKIP_RUNTIME_CHECKS
        check_range(l, r);
        other.check_range(ol, orr);
        check_base(other);
#endif
        const std::size_t length = r - l;
        if (length != orr - ol) return false;
        if (length == 0) return true;
        const std::uint64_t start = data_[l].value + modulus - other.data_[ol].value;
        const std::uint64_t delta = start >= modulus ? start - modulus : start;
        if (delta == 0) return data_[r].value == other.data_[orr].value;
        // 開始prefix差の1積だけで2区間のハッシュ差を比較する。
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const __uint128_t product = static_cast<__uint128_t>(delta) * powers_[length].value +
            (other.data_[orr].value + modulus - data_[r].value);
        return ((static_cast<std::uint64_t>(product) & modulus) +
                static_cast<std::uint64_t>(product >> 61)) == modulus;
#else
        const std::uint64_t difference = data_[r].value + 5 * modulus -
            multiply_raw(delta, powers_[length].value) - other.data_[orr].value;
        return ((difference & modulus) + (difference >> 61)) == modulus;
#endif
    }

    [[nodiscard]] std::size_t lcp(
        std::size_t l, const RollingHash& other, std::size_t ol,
        std::size_t limit = std::numeric_limits<std::size_t>::max()) const {
#ifndef SKIP_RUNTIME_CHECKS
        check_range(l, l);
        other.check_range(ol, ol);
        check_base(other);
#endif
        return lcp_unchecked(l, other, ol,
                             std::min({size() - l, other.size() - ol, limit}));
    }

    [[nodiscard]] int compare(std::size_t l, std::size_t r,
                              const RollingHash& other,
                              std::size_t ol, std::size_t orr) const {
#ifndef SKIP_RUNTIME_CHECKS
        check_range(l, r);
        other.check_range(ol, orr);
        check_base(other);
#endif
        const std::size_t length = r - l;
        const std::size_t other_length = orr - ol;
        const std::size_t common = lcp_unchecked(
            l, other, ol, std::min(length, other_length));
        if (common == std::min(length, other_length)) {
            return (length > other_length) - (length < other_length);
        }
        if (!symbols_.empty() || !other.symbols_.empty())
        {
            return ordered_symbol(l + common) < other.ordered_symbol(ol + common) ? -1 : 1;
        }
        const Entry* const left = data_.data() + l;
        const Entry* const right = other.data_.data() + ol;
        const std::uint64_t start = left[0].value + modulus - right[0].value;
        const std::uint64_t delta = start >= modulus ? start - modulus : start;
        // lcp_uncheckedが上限未満なら、その次の長さのハッシュは不一致。
        // 一致したprefixの次の要素の差は、法の半分以下に収まる。
        const std::size_t length_next = common + 1;
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const __uint128_t product =
            static_cast<__uint128_t>(delta) * powers_[length_next].value +
            (right[length_next].value + modulus - left[length_next].value);
        const std::uint64_t folded = (static_cast<std::uint64_t>(product) & modulus) +
            static_cast<std::uint64_t>(product >> 61);
        return static_cast<int>((folded >> 60) & 1U) * 2 - 1;
#else
        const std::uint64_t difference = left[length_next].value + 5 * modulus -
            multiply_raw(delta, powers_[length_next].value) - right[length_next].value;
        const std::uint64_t folded = (difference & modulus) + (difference >> 61);
        return 1 - static_cast<int>((folded >> 60) & 1U) * 2;
#endif
    }

private:
    template <std::integral Integer>
    std::uint64_t encode_symbol(Integer value) const noexcept
    {
        if constexpr (std::same_as<Integer, char>)
        {
            return static_cast<unsigned char>(value);
        }
        else
        {
            constexpr auto limit = static_cast<std::uint64_t>(symbol_limit);
            const auto bits = static_cast<std::uint64_t>(value);
            if constexpr (std::signed_integral<Integer>)
            {
                if (value < -symbol_limit)
                {
                    return limit + (mix_wide_symbol(bits) & (limit - 1));
                }
                if (value < 0)
                {
                    return modulus + bits;
                }
            }
            if (bits >= limit)
            {
                // 符号が異なる値と従来の狭い整数範囲に、別の剰余を割り当てる。
                return 2 * limit + mix_wide_symbol(bits) % (limit - 1);
            }
            return bits;
        }
    }

    std::uint64_t mix_wide_symbol(std::uint64_t bits) const noexcept
    {
        bits += base_;
        bits = (bits ^ (bits >> 30)) * 0xbf58476d1ce4e5b9ULL;
        bits = (bits ^ (bits >> 27)) * 0x94d049bb133111ebULL;
        return bits ^ (bits >> 31);
    }

    std::pair<bool, std::uint64_t> ordered_symbol(std::size_t index) const noexcept
    {
        if (!symbols_.empty())
        {
            const auto bits = symbols_[index];
            const bool nonnegative = !signed_symbols_ || (bits >> 63) == 0;
            return {nonnegative, bits};
        }
        const auto residue = get_unchecked(index, index + 1);
        if (residue > modulus / 2)
        {
            return {false, residue - modulus};
        }
        return {true, residue};
    }

    struct Entry {
        std::uint64_t value;
        // 構築ループで全要素を設定し、不要なゼロ初期化を避ける。
        Entry() noexcept {}
    };

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    defined(__x86_64__) && defined(__SIZEOF_INT128__) && \
    !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    template<bool ComputePower>
    [[gnu::target("avx2"), gnu::noinline]]
    static void build_blocks_avx2(std::string_view s, std::uint64_t base, Entry* prefixes, Entry* powers) noexcept {
        static_assert(sizeof(Entry) == sizeof(std::uint64_t));
        const auto b2 = multiply(base, base);
        const auto b3 = multiply(b2, base);
        const auto b4 = multiply(b2, b2);
        std::array<std::uint64_t, 256> t1,t2,t3;
        t1[0] = t2[0] = t3[0] = 0;
        for (std::size_t c = 1; c < 256; ++c) {
            t1[c] = add(t1[c - 1], base);
            t2[c] = add(t2[c - 1], b2);
            t3[c] = add(t3[c - 1], b3);
        }
        // laneは各4文字ブロック内の1〜4文字目に対応する。
        const auto factors = _mm256_set_epi64x(b4, b3, b2, base);
        const auto factors_hi = _mm256_srli_epi64(factors, 32);
        const auto mask61 = _mm256_set1_epi64x(modulus);
        const auto mask29 = _mm256_set1_epi64x((std::uint64_t{1} << 29) - 1);
        const auto threshold = _mm256_set1_epi64x(modulus - 1);
        auto hs = _mm256_setzero_si256();
        [[maybe_unused]] auto ps = _mm256_set1_epi64x(1);
        auto hr = hs;
        [[maybe_unused]] auto pr = ps;
        std::size_t i = 0;
        for (; s.size() - i >= 4; i += 4) {
            const auto c0 = static_cast<unsigned char>(s[i]);
            const auto c1 = static_cast<unsigned char>(s[i+1]);
            const auto c2 = static_cast<unsigned char>(s[i+2]);
            const auto c3 = static_cast<unsigned char>(s[i+3]);
            const auto u2 = t1[c0] + c1;
            const auto u3 = (t2[c0] + t1[c1]) + c2;
            const auto u4 = (t3[c0] + t2[c1]) + (t1[c2] + c3);
            const auto ht = _mm256_set_epi64x(u4,u3,u2,c0);
            const auto hhi = _mm256_srli_epi64(hs,32);
            const auto hlow = _mm256_mul_epu32(hs,factors);
            const auto hcross = _mm256_add_epi64(_mm256_mul_epu32(hs,factors_hi),_mm256_mul_epu32(hhi,factors));
            const auto hhigh = _mm256_mul_epu32(hhi,factors_hi);
            auto hsum = _mm256_add_epi64(_mm256_and_si256(hlow,mask61),_mm256_srli_epi64(hlow,61));
            hsum = _mm256_add_epi64(hsum,_mm256_slli_epi64(_mm256_and_si256(hcross,mask29),32));
            hsum = _mm256_add_epi64(hsum,_mm256_srli_epi64(hcross,29));
            hsum = _mm256_add_epi64(hsum,_mm256_slli_epi64(hhigh,3));
            hsum = _mm256_add_epi64(hsum,ht);
            // 文字項を含む和は7p未満。次状態は[0,p+6]で閉じる。
            const auto hfold = _mm256_add_epi64(_mm256_and_si256(hsum,mask61),_mm256_srli_epi64(hsum,61));
            hs = _mm256_permute4x64_epi64(hfold,_MM_SHUFFLE(3,3,3,3));
            hr = _mm256_sub_epi64(hfold,_mm256_and_si256(_mm256_cmpgt_epi64(hfold,threshold),mask61));
            if constexpr (ComputePower) {
                const auto phi = _mm256_srli_epi64(ps,32);
                const auto plow = _mm256_mul_epu32(ps,factors);
                const auto pcross = _mm256_add_epi64(_mm256_mul_epu32(ps,factors_hi),_mm256_mul_epu32(phi,factors));
                const auto phigh = _mm256_mul_epu32(phi,factors_hi);
                auto psum = _mm256_add_epi64(_mm256_and_si256(plow,mask61),_mm256_srli_epi64(plow,61));
                psum = _mm256_add_epi64(psum,_mm256_slli_epi64(_mm256_and_si256(pcross,mask29),32));
                psum = _mm256_add_epi64(psum,_mm256_srli_epi64(pcross,29));
                psum = _mm256_add_epi64(psum,_mm256_slli_epi64(phigh,3));
                const auto pfold = _mm256_add_epi64(_mm256_and_si256(psum,mask61),_mm256_srli_epi64(psum,61));
                ps = _mm256_permute4x64_epi64(pfold,_MM_SHUFFLE(3,3,3,3));
                pr = _mm256_sub_epi64(pfold,_mm256_and_si256(_mm256_cmpgt_epi64(pfold,threshold),mask61));
            }
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(prefixes+i+1),hr);
            if constexpr (ComputePower)
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(powers+i+1),pr);
        }
        auto hash = static_cast<std::uint64_t>(_mm256_extract_epi64(hr,3));
        [[maybe_unused]] std::uint64_t power = 1;
        if constexpr (ComputePower) power = static_cast<std::uint64_t>(_mm256_extract_epi64(pr,3));
        for (; i<s.size();++i) {
            hash=multiply_add_byte(hash,base,static_cast<unsigned char>(s[i]));
            if constexpr (ComputePower) power=multiply(power,base);
            prefixes[i+1].value=hash;
            if constexpr (ComputePower) powers[i+1].value=power;
        }
    }

    static bool can_build_avx2() noexcept {
        static const bool supported = __builtin_cpu_supports("avx2");
        return supported;
    }
#endif

    std::vector<Entry> data_, power_data_;
    std::vector<std::uint64_t> symbols_;
    bool signed_symbols_ = false;
    std::uint64_t base_;
    std::size_t offset_ = 0;
    const Entry* powers_ = nullptr; // power_data_の累乗領域への非所有ポインタ。

    static constexpr std::uint64_t normalize_base(std::uint64_t base) noexcept {
        return base < 2 ? 10 : (base > modulus - 2 ? modulus - 10 : base);
    }

    static constexpr std::uint64_t add(std::uint64_t a,
                                       std::uint64_t b) noexcept {
        const std::uint64_t sum = a + b;
        return sum >= modulus ? sum - modulus : sum;
    }

    static constexpr std::uint64_t multiply_raw(std::uint64_t a,
                                            std::uint64_t b) noexcept {
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && \
    !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const __uint128_t product = static_cast<__uint128_t>(a) * b;
        const std::uint64_t folded =
            (static_cast<std::uint64_t>(product) & modulus) +
            static_cast<std::uint64_t>(product >> 61);
#else
        // 32bitの4積を2^61=1、2^64=8として直接折り返す。
        const std::uint64_t a0 = static_cast<std::uint32_t>(a);
        const std::uint64_t b0 = static_cast<std::uint32_t>(b);
        const std::uint64_t a1 = a >> 32;
        const std::uint64_t b1 = b >> 32;
        const std::uint64_t low = a0 * b0;
        const std::uint64_t cross = a0 * b1 + a1 * b0;
        constexpr std::uint64_t mask29 = (std::uint64_t{1} << 29) - 1;
        const std::uint64_t sum = (low & modulus) + (low >> 61) +
                                  ((cross & mask29) << 32) + (cross >> 29) +
                                  ((a1 * b1) << 3);
        const std::uint64_t folded = sum;
#endif
        return folded;
    }

    static constexpr std::uint64_t multiply(std::uint64_t a, std::uint64_t b) noexcept {
        std::uint64_t folded = multiply_raw(a, b);
#if !((defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__)) || defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        folded = (folded & modulus) + (folded >> 61);
#endif
        return folded >= modulus ? folded - modulus : folded;
    }

    // byteは0..255。乗算結果への加算を正規化前にまとめる。
    static constexpr std::uint64_t multiply_add_byte(
        std::uint64_t a, std::uint64_t b, unsigned char byte) noexcept {
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const __uint128_t product = static_cast<__uint128_t>(a) * b + byte;
        const std::uint64_t folded =
            (static_cast<std::uint64_t>(product) & modulus) +
            static_cast<std::uint64_t>(product >> 61);
#else
        const std::uint64_t sum = multiply_raw(a, b) + byte;
        const std::uint64_t folded = (sum & modulus) + (sum >> 61);
#endif
        return folded >= modulus ? folded - modulus : folded;
    }

    [[nodiscard]] std::uint64_t get_unchecked(std::size_t l,
                                             std::size_t r) const noexcept {
        if (l == r) {
            return 0;
        }
        const std::uint64_t right = data_[r].value;
        const std::uint64_t left = multiply_raw(data_[l].value, powers_[r - l].value);
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const std::uint64_t difference = right + 2 * modulus - left;
#else
        // raw積は4p未満、右辺全体は5p未満で64bitに収まる。
        const std::uint64_t difference = right + 4 * modulus - left;
#endif
        const std::uint64_t folded = (difference & modulus) + (difference >> 61);
        return folded >= modulus ? folded - modulus : folded;
    }

    [[nodiscard]] std::size_t lcp_unchecked(std::size_t l,
                                           const RollingHash& other,
                                           std::size_t ol,
                                           std::size_t limit) const noexcept {
        if (limit == 0) return 0;
        const Entry* const left = data_.data() + l;
        const Entry* const right = other.data_.data() + ol;
        const Entry* const powers = powers_;
        const std::uint64_t start = left[0].value + modulus - right[0].value;
        const std::uint64_t delta = start >= modulus ? start - modulus : start;
        // 開始接頭辞が同じなら、端点の比較だけで区間ハッシュを比較できる。
        if (delta == 0) {
            if (left[limit].value == right[limit].value) return limit;
            std::size_t low = 0, high = limit - 1;
            while (low < high) {
                const std::size_t middle = high - (high - low) / 2;
                if (left[middle].value == right[middle].value) low = middle;
                else high = middle - 1;
            }
            return low;
        }
        const auto equal_prefix = [&](std::size_t length) noexcept {
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
            // 0<product<=p²。折り返し結果がpなら、区間ハッシュの差は0。
            const __uint128_t product =
                static_cast<__uint128_t>(delta) * powers[length].value +
                (right[length].value + modulus - left[length].value);
            return ((static_cast<std::uint64_t>(product) & modulus) +
                    static_cast<std::uint64_t>(product >> 61)) == modulus;
#else
            // raw積は4p未満。0<difference<6pで、全中間値は64bitに収まる。
            const std::uint64_t difference = left[length].value + 5 * modulus -
                multiply_raw(delta, powers[length].value) - right[length].value;
            return ((difference & modulus) + (difference >> 61)) == modulus;
#endif
        };
        if (!equal_prefix(1)) return 0;
        if (equal_prefix(limit)) return limit;
        // 長さ1だけ一致する照会は、広い範囲を二分探索しない。
        if (!equal_prefix(2)) return 1;
        std::size_t low = 2, high = limit - 1;
        while (low < high) {
            const std::size_t middle = high - (high - low) / 2;
            if (equal_prefix(middle)) low = middle;
            else high = middle - 1;
        }
        return low;
    }

#ifndef SKIP_RUNTIME_CHECKS
    void check_range(std::size_t l, std::size_t r) const {
        if (l > r || r > size()) {
            throw std::out_of_range("RollingHash: substring range");
        }
    }

    void check_base(const RollingHash& other) const {
        if (base_ != other.base_) {
            throw std::invalid_argument("RollingHash: different bases");
        }
    }
#endif
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
int main(){
    auto check=[](bool ok){if(!ok)throw std::runtime_error("rolling hash reference mismatch");};std::mt19937_64 rng(198273);
    constexpr std::uint64_t mod=(std::uint64_t{1}<<61)-1;
    auto multiply=[](std::uint64_t a,std::uint64_t b){std::uint64_t result=0;while(b){if(b&1)result=(result+a)%mod;a=(a+a)%mod;b>>=1;}return result;};
    for(int test=0;test<160;++test){std::string s,t;for(unsigned i=0,n=rng()%45;i<n;++i)s+=static_cast<char>(rng()%256);for(unsigned i=0,n=rng()%45;i<n;++i)t+=static_cast<char>(rng()%256);
        std::uint64_t base=test%4==0?0:test%4==1?mod-1:test%4==2?1000000007:mod-2;RollingHash a(s,base),b(t,base);RollingHash compare_s(s,1000000007),compare_t(t,1000000007);
        check(a.size()==s.size());check(a.empty()==s.empty());std::uint64_t normalized=base<2?10:base>mod-2?mod-10:base;check(a.base()==normalized);
        for(std::size_t l=0;l<=s.size();++l){std::uint64_t hash=0;for(std::size_t r=l;r<=s.size();++r){check(a.get(l,r)==hash);std::size_t mid=l+(r-l)/2;check(a.concat(a.get(l,mid),a.get(mid,r),r-mid)==hash);
                if(r<s.size())hash=(multiply(hash,normalized)+static_cast<unsigned char>(s[r]))%mod;}}
        check(a.whole()==a.get(0,s.size()));
        for(int trial=0;trial<60;++trial){std::size_t l=rng()%(s.size()+1),r=l+rng()%(s.size()-l+1),ol=rng()%(t.size()+1),orr=ol+rng()%(t.size()-ol+1),limit=rng()%50;
            std::size_t common=0;while(l+common<s.size()&&ol+common<t.size()&&s[l+common]==t[ol+common]&&common<limit)++common;check(compare_s.lcp(l,compare_t,ol,limit)==common);
            check(compare_s.equal(l,r,compare_t,ol,orr)==(s.substr(l,r-l)==t.substr(ol,orr-ol)));
            auto less=[](char x,char y){return static_cast<unsigned char>(x)<static_cast<unsigned char>(y);};
            int compare=std::lexicographical_compare(s.begin()+l,s.begin()+r,t.begin()+ol,t.begin()+orr,less)?-1:std::lexicographical_compare(t.begin()+ol,t.begin()+orr,s.begin()+l,s.begin()+r,less)?1:0;
            check(compare_s.compare(l,r,compare_t,ol,orr)==compare);
        }
        auto copy=a;check(copy.whole()==a.whole());auto moved=std::move(copy);check(copy.empty());check(moved.whole()==a.whole());swap(a,b);check(a.size()==t.size());
    }std::cout<<"OK\n";
}
