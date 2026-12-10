#include <bit>
#include <charconv>
#include <compare>
#include <cstring>
#include <string>
#include <string_view>

#ifndef SIRKIT_BIG_INTEGER_DEFINED
#define SIRKIT_BIG_INTEGER_DEFINED

namespace detail
{
// 逆数の桁数と積の変換長が既存のNTTの上限に収まるものだけを選ぶ。
inline bool BigIntegerUseReciprocal(std::size_t dividend, std::size_t divisor) noexcept
{
    constexpr std::size_t max_transform = std::size_t{1} << 23;
    return divisor >= 64 && dividend - divisor >= divisor / 3 && divisor <= (max_transform - 16) / 4;
}
}
template <unsigned Radix = 10>
class BigInteger
{
    static_assert(Radix == 10 || Radix == 16);
    using u32 = std::uint32_t;
    using u64 = std::uint64_t;
    using i64 = std::int64_t;

    static constexpr u32 kBlockSize = Radix == 10 ? 6 : 4;
    static constexpr u32 kBase = Radix == 10 ? 1000000 : 65536;
    static constexpr u32 kFirstPrime = 998244353;
    static constexpr u32 kSecondPrime = 469762049;
    static constexpr u32 kFirstInverseModuloSecond = 208783132;
    static constexpr std::string_view kDigits = "0123456789ABCDEF";
    static constexpr std::size_t kDivisionLeafSize = 64;

    std::vector<u32> limbs_;
    bool negative_ = false;

    void trim() noexcept
    {
        while (!limbs_.empty() && limbs_.back() == 0)
        {
            limbs_.pop_back();
        }
        if (limbs_.empty())
        {
            negative_ = false;
        }
    }

    [[nodiscard]] u64 small_magnitude() const noexcept
    {
        auto i = limbs_.size();
        u64 value = limbs_[--i];
        while (i != 0)
        {
            value = value * kBase + limbs_[--i];
        }
        return value;
    }

    static u32 parse_six_digits(const char *digits)
    {
        u32 head;
        std::uint16_t tail;
        std::memcpy(&head, digits, sizeof(head));
        std::memcpy(&tail, digits + sizeof(head), sizeof(tail));
        if constexpr (std::endian::native == std::endian::big)
        {
            head = std::byteswap(head);
            tail = std::byteswap(tail);
        }
        // 6桁を1語に並べ、左から2桁ずつを100進の値にする。
        const u64 word = head | (u64{tail} << 32) | 0x3030000000000000ULL;
#ifndef SKIP_RUNTIME_CHECKS
        if ((((word - 0x3030303030303030ULL) | (word + 0x4646464646464646ULL)) &
             0x8080808080808080ULL) != 0)
        {
            throw std::invalid_argument("BigInteger: invalid digit");
        }
#endif
        const auto fields = word & 0x0f0f0f0f0f0f0f0fULL;
        const auto pairs = (fields * 10 + (fields >> 8)) & 0x00ff00ff00ff00ffULL;
        const auto front = static_cast<u32>(pairs & 0xff) * 100 + static_cast<u32>((pairs >> 16) & 0xff);
        return front * 100 + static_cast<u32>((pairs >> 32) & 0xff);
    }

    static unsigned parse_digit(char character) noexcept
    {
        if ('0' <= character && character <= '9')
        {
            return static_cast<unsigned>(character - '0');
        }
        if constexpr (Radix == 16)
        {
            if ('A' <= character && character <= 'F')
            {
                return 10u + static_cast<unsigned>(character - 'A');
            }
            if ('a' <= character && character <= 'f')
            {
                return 10u + static_cast<unsigned>(character - 'a');
            }
        }
        return Radix;
    }

    static int magnitude_order(const BigInteger &left, const BigInteger &right) noexcept
    {
        if (left.limbs_.size() != right.limbs_.size())
        {
            return left.limbs_.size() < right.limbs_.size() ? -1 : 1;
        }
        for (std::size_t i = left.limbs_.size(); i != 0; --i)
        {
            const auto a = left.limbs_[i - 1];
            const auto b = right.limbs_[i - 1];
            if (a != b)
            {
                return a < b ? -1 : 1;
            }
        }
        return 0;
    }

    static BigInteger add_or_subtract(const BigInteger &left, const BigInteger &right, bool subtract)
    {
        const bool right_negative = right.negative_ != subtract;
        if (left.limbs_.empty())
        {
            auto out = right;
            out.negative_ = !out.limbs_.empty() && right_negative;
            return out;
        }
        if (right.limbs_.empty())
        {
            return left;
        }
        BigInteger out;
        if (left.negative_ == right_negative)
        {
            const auto count = std::max(left.limbs_.size(), right.limbs_.size());
            out.limbs_.resize(count);
            out.negative_ = left.negative_;
            u32 carry = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                const u32 a = i < left.limbs_.size() ? left.limbs_[i] : 0;
                const u32 b = i < right.limbs_.size() ? right.limbs_[i] : 0;
                const u32 sum = a + b + carry;
                carry = sum >= kBase;
                out.limbs_[i] = sum - carry * kBase;
            }
            if (carry != 0)
            {
                out.limbs_.push_back(carry);
            }
            return out;
        }

        const auto order = magnitude_order(left, right);
        if (order == 0)
        {
            return {};
        }
        const auto &bigger = order > 0 ? left.limbs_ : right.limbs_;
        const auto &smaller = order > 0 ? right.limbs_ : left.limbs_;
        out.limbs_.resize(bigger.size());
        out.negative_ = order > 0 ? left.negative_ : right_negative;
        std::int32_t carry = 0;
        for (std::size_t i = 0; i < bigger.size(); ++i)
        {
            const auto sub = i < smaller.size() ? smaller[i] : 0;
            const auto value = static_cast<std::int32_t>(bigger[i]) - static_cast<std::int32_t>(sub) - carry;
            carry = value < 0;
            out.limbs_[i] = static_cast<u32>(value + carry * static_cast<std::int32_t>(kBase));
        }
        out.trim();
        return out;
    }

    static u64 restore_coefficient(u32 first, u32 second) noexcept
    {
        const u32 reduced = first % kSecondPrime;
        const u32 delta = second >= reduced ? second - reduced : second + kSecondPrime - reduced;
        const u64 lifted = static_cast<u64>(delta) * kFirstInverseModuloSecond % kSecondPrime;
        return first + static_cast<u64>(kFirstPrime) * lifted;
    }

    template <class Coefficient>
    static std::vector<u32> carry_digits(std::size_t count, const Coefficient &coefficient)
    {
        std::vector<u32> result(count);
        u64 carry = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto value = coefficient(i) + carry;
            result[i] = static_cast<u32>(value % kBase);
            carry = value / kBase;
        }
        while (carry != 0)
        {
            result.push_back(static_cast<u32>(carry % kBase));
            carry /= kBase;
        }
        return result;
    }

    static std::vector<u32> multiply_magnitudes(const std::vector<u32> &left, const std::vector<u32> &right)
    {
        const auto size = left.size() + right.size() - 1;
        if (std::min(left.size(), right.size()) <= 32)
        {
            std::vector<u64> coefficients(size);
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                for (std::size_t j = 0; j < right.size(); ++j)
                {
                    coefficients[i + j] += static_cast<u64>(left[i]) * right[j];
                }
            }
            return carry_digits(size, [&](std::size_t i)
                                {
                                    return coefficients[i];
                                });
        }

        // 各係数はmin(A,B)*(kBase-1)^2以下。十進6桁では2法で足りる長さを調べる。
        const auto first = NTT<kFirstPrime, 3>{}.convolution_normalized(left, right);
        const auto second = NTT<kSecondPrime, 3>{}.convolution_normalized(left, right);
        if constexpr (Radix == 10)
        {
            constexpr u64 product = u64{kFirstPrime} * kSecondPrime;
            constexpr u32 third_mod = 167772161;
            constexpr u32 inverse_product = 29562547;
            const auto min_size = std::min(left.size(), right.size());
            if (min_size > (product - 1) / (u64{kBase - 1} * (kBase - 1)))
            {
                const auto third = NTT<third_mod, 3>{}.convolution_normalized(left, right);
                // 変換長が2^23以下なので、復元される整数係数は2^63未満。
                return carry_digits(size, [&](std::size_t i)
                                    {
                                        const auto partial = restore_coefficient(first[i], second[i]);
                                        const auto reduced = static_cast<u32>(partial % third_mod);
                                        const auto residue = third[i] >= reduced ? third[i] - reduced
                                                                                : third[i] + third_mod - reduced;
                                        return partial + product * (u64{residue} * inverse_product % third_mod);
                                    });
            }
        }
        return carry_digits(size, [&](std::size_t i)
                            {
                                return restore_coefficient(first[i], second[i]);
                            });
    }

    static BigInteger slice_limbs(const BigInteger &value, std::size_t first, std::size_t count)
    {
        BigInteger result;
        if (first < value.limbs_.size())
        {
            const auto length = std::min(count, value.limbs_.size() - first);
            const auto begin = value.limbs_.begin() + static_cast<std::ptrdiff_t>(first);
            result.limbs_.assign(begin, begin + static_cast<std::ptrdiff_t>(length));
            result.trim();
        }
        return result;
    }

    static BigInteger join_limbs(const BigInteger &high, const BigInteger &low, std::size_t offset)
    {
        if (high.limbs_.empty())
        {
            return low;
        }
        BigInteger result;
        result.limbs_.resize(offset + high.limbs_.size());
        std::copy(low.limbs_.begin(), low.limbs_.end(), result.limbs_.begin());
        std::copy(high.limbs_.begin(), high.limbs_.end(), result.limbs_.begin() + static_cast<std::ptrdiff_t>(offset));
        return result;
    }

    static void scale_limbs(BigInteger &value, u32 factor)
    {
        u64 carry = 0;
        for (auto &limb : value.limbs_)
        {
            const auto scaled = static_cast<u64>(limb) * factor + carry;
            limb = static_cast<u32>(scaled % kBase);
            carry = scaled / kBase;
        }
        if (carry != 0)
        {
            value.limbs_.push_back(static_cast<u32>(carry));
        }
    }

    // 除数の最上位桁はkBase/2以上。上位2桁で商を見積もり、引き過ぎを補正する。
    static std::pair<BigInteger, BigInteger> divide_normalized(const BigInteger &dividend, const BigInteger &divisor)
    {
        BigInteger quotient;
        BigInteger remainder = dividend;
        const auto m = divisor.limbs_.size();
        const auto &b = divisor.limbs_;
        auto &a = remainder.limbs_;
        const auto size = a.size() - m + 1;
        a.push_back(0);
        quotient.limbs_.resize(size);
        for (auto next = size; next != 0; --next)
        {
            const auto offset = next - 1;
            const auto upper = static_cast<u64>(a[offset + m]) * kBase + a[offset + m - 1];
            auto digit = std::min(upper / b[m - 1], u64{kBase - 1});
            auto estimate_remainder = upper - digit * b[m - 1];
            while (digit * b[m - 2] > estimate_remainder * kBase + a[offset + m - 2])
            {
                --digit;
                estimate_remainder += b[m - 1];
            }

            u64 carry = 0;
            for (std::size_t j = 0; j < m; ++j)
            {
                const auto product = digit * b[j] + carry;
                const auto unit = static_cast<u32>(product % kBase);
                const auto borrowed = a[offset + j] < unit;
                a[offset + j] = a[offset + j] + static_cast<u32>(borrowed) * kBase - unit;
                carry = product / kBase + static_cast<u32>(borrowed);
            }
            if (a[offset + m] < carry)
            {
                --digit;
                u32 restored_carry = 0;
                for (std::size_t j = 0; j < m; ++j)
                {
                    const auto sum = a[offset + j] + b[j] + restored_carry;
                    restored_carry = sum >= kBase;
                    a[offset + j] = sum - restored_carry * kBase;
                }
            }
            a[offset + m] = 0;
            quotient.limbs_[offset] = static_cast<u32>(digit);
        }
        quotient.trim();
        remainder.trim();
        return {std::move(quotient), std::move(remainder)};
    }

    // Burnikel–Ziegler: 正規化済みの除数2ブロックで、被除数3ブロックを割る。
    static std::pair<BigInteger, BigInteger> divide_three_by_two(
        const BigInteger &dividend, const BigInteger &divisor,
        const BigInteger &high, const BigInteger &low, std::size_t block)
    {
        BigInteger quotient;
        BigInteger remainder;
        const auto high_dividend = slice_limbs(dividend, 2 * block, block);
        if (magnitude_order(high_dividend, high) < 0)
        {
            auto [q, r] = divide_two_by_one(slice_limbs(dividend, block, 2 * block), high);
            quotient = std::move(q);
            remainder = std::move(r);
        }
        else
        {
            quotient.limbs_.assign(block, kBase - 1);
            remainder = slice_limbs(dividend, block, block) + high;
        }
        remainder = join_limbs(remainder, slice_limbs(dividend, 0, block), block) - quotient * low;
        while (remainder.negative_)
        {
            quotient -= BigInteger(1);
            remainder += divisor;
        }
        return {std::move(quotient), std::move(remainder)};
    }

    static std::pair<BigInteger, BigInteger> divide_two_by_one(const BigInteger &dividend, const BigInteger &divisor)
    {
        if (dividend.limbs_.size() < divisor.limbs_.size())
        {
            return {BigInteger{}, dividend};
        }
        if (divisor.limbs_.size() <= kDivisionLeafSize)
        {
            return divide_normalized(dividend, divisor);
        }

        const auto block = divisor.limbs_.size() / 2;
        const auto high = slice_limbs(divisor, block, block);
        const auto low = slice_limbs(divisor, 0, block);
        const auto [leading, kept] = divide_three_by_two(
            slice_limbs(dividend, block, 3 * block), divisor, high, low, block);
        auto [trailing, remainder] = divide_three_by_two(
            join_limbs(kept, slice_limbs(dividend, 0, block), block), divisor, high, low, block);
        return {join_limbs(leading, trailing, block), std::move(remainder)};
    }

    static std::pair<BigInteger, BigInteger> divide_blocks(const BigInteger &dividend, const BigInteger &divisor)
    {
        const auto block = divisor.limbs_.size();
        const auto chunks = (dividend.limbs_.size() - 1) / block + 1;
        BigInteger quotient;
        quotient.limbs_.resize(dividend.limbs_.size());
        BigInteger remainder;
        for (auto index = chunks; index != 0; --index)
        {
            const auto first = (index - 1) * block;
            const auto active = join_limbs(remainder, slice_limbs(dividend, first, block), block);
            auto [digits, kept] = divide_two_by_one(active, divisor);
            std::copy(digits.limbs_.begin(), digits.limbs_.end(),
                      quotient.limbs_.begin() + static_cast<std::ptrdiff_t>(first));
            remainder = std::move(kept);
        }
        quotient.trim();
        return {std::move(quotient), std::move(remainder)};
    }

    // 除数はn桁で正規化済み。小数の逆数をm桁の固定小数点で求める。
    static BigInteger reciprocal(const BigInteger &divisor, std::size_t target_precision)
    {
        const auto n = divisor.limbs_.size();
        std::size_t precision = 2;
        const auto seed_width = std::min<std::size_t>(n, 3);
        const auto seed_top = slice_limbs(divisor, n - seed_width, seed_width);
        auto inverse = divide_normalized(
            join_limbs(BigInteger(1), BigInteger{}, seed_width + precision), seed_top).first;
        inverse -= BigInteger(1);

        while (precision < target_precision)
        {
            const auto next = std::min(target_precision, 2 * precision - 1);
            // x(2-dx)のdは、今回求める桁数より1桁多く使う。
            const auto width = std::min(n, next + 1);
            const auto top = slice_limbs(divisor, n - width, width);
            const auto residual = join_limbs(BigInteger(1), BigInteger{}, width + precision)
                - top * inverse;
            const auto correction = inverse * residual;
            const auto shift = width + 2 * precision - next;
            inverse = join_limbs(inverse, BigInteger{}, next - precision) +
                      slice_limbs(correction, shift, correction.limbs_.size());
            // 上位桁への切り捨てで除数が小さくなる分を補い、逆数を下から近似する。
            inverse -= BigInteger(1);
            precision = next;
        }

        return inverse;
    }

    static std::pair<BigInteger, BigInteger> reciprocal_quotient(
        const BigInteger &dividend, const BigInteger &divisor,
        const BigInteger &inverse, std::size_t precision)
    {
        if (magnitude_order(dividend, divisor) < 0)
        {
            return {BigInteger{}, dividend};
        }
        const auto n = divisor.limbs_.size();
        auto tentative = dividend * inverse;
        auto quotient = slice_limbs(tentative, n + precision, tentative.limbs_.size());
        auto remainder = dividend - quotient * divisor;
        // 商は高々1だけ小さい。残った除数一つ分を足して正確な商と余りにする。
        if (magnitude_order(remainder, divisor) >= 0)
        {
            quotient += BigInteger(1);
            remainder -= divisor;
        }
        return {std::move(quotient), std::move(remainder)};
    }

    static std::pair<BigInteger, BigInteger> divide_by_reciprocal_linear(
        const BigInteger &dividend, const BigInteger &divisor)
    {
        const auto n = divisor.limbs_.size();
        const auto m = dividend.limbs_.size() - n + 1;
        if (m <= n)
        {
            return reciprocal_quotient(dividend, divisor, reciprocal(divisor, m), m);
        }
        const auto block = n;
        const auto chunks = (dividend.limbs_.size() - 1) / block + 1;
        // 各ブロックの前に直前の余りを置く。除数が同じなので逆数を使い回す。
        const auto inverse = reciprocal(divisor, block + 1);
        BigInteger quotient;
        quotient.limbs_.resize(dividend.limbs_.size());
        BigInteger remainder;
        for (auto i = chunks; i != 0; --i)
        {
            const auto first = (i - 1) * block;
            const auto active = join_limbs(remainder, slice_limbs(dividend, first, block), block);
            auto [digits, kept] = reciprocal_quotient(active, divisor, inverse, block + 1);
            std::copy(digits.limbs_.begin(), digits.limbs_.end(),
                      quotient.limbs_.begin() + static_cast<std::ptrdiff_t>(first));
            remainder = std::move(kept);
        }
        quotient.trim();
        return {std::move(quotient), std::move(remainder)};
    }

    template <u32 Mod>
    class PreparedTerm
    {
        NTT<Mod, 3> ntt_;
        std::vector<u32> spectrum_;

        void transform(std::vector<u32> &input)
        {
            const auto length = input.size();
            input.resize(spectrum_.size());
            ntt_.template forward_padded<false>(input, length);
        }

    public:
        PreparedTerm(const BigInteger &fixed, std::size_t width) : spectrum_(fixed.limbs_)
        {
            ntt_.prepare(width);
            spectrum_.resize(width);
            ntt_.template forward_padded<false>(spectrum_, fixed.limbs_.size());
        }

        std::vector<u32> product(const BigInteger &varying)
        {
            auto result = varying.limbs_;
            transform(result);
            ntt_.multiply_spectra(result, spectrum_);
            ntt_.template backward<false>(result);
            return result;
        }
    };

    struct PreparedProduct
    {
        PreparedTerm<kFirstPrime> first;
        PreparedTerm<kSecondPrime> second;

        PreparedProduct(const BigInteger &fixed, std::size_t length) : first(fixed, length), second(fixed, length)
        {
        }

        BigInteger high_quotient(const BigInteger &high, std::size_t precision, std::size_t inverse_size)
        {
            const auto a = first.product(high);
            const auto b = second.product(high);
            // 商の開始位置より3桁下から復元する。省いた項が商に与える誤差は1未満。
            constexpr std::size_t guards = 3;
            const auto count = high.limbs_.size() + inverse_size - 1;
            const auto start = precision + 2 - guards;
            BigInteger result;
            result.limbs_ = carry_digits(count - start, [&](std::size_t i)
                                        {
                                            return restore_coefficient(a[start + i], b[start + i]);
                                        });
            return slice_limbs(result, guards, result.limbs_.size());
        }

        BigInteger remainder(const BigInteger &dividend, const BigInteger &quotient)
        {
            const auto a = first.product(quotient);
            const auto b = second.product(quotient);
            const auto length = a.size();
            // x^length=1の積を基数で評価すると、基数^length-1を法とする整数積になる。
            BigInteger result;
            result.limbs_.resize(length);
            i64 carry = 0;
            const auto split = [&](i64 value)
            {
                carry = value / i64{kBase};
                auto digit = value - carry * kBase;
                if (digit < 0)
                {
                    --carry;
                    digit += kBase;
                }
                return static_cast<u32>(digit);
            };
            for (std::size_t i = 0; i < length; ++i)
            {
                const i64 low = i < dividend.limbs_.size() ? dividend.limbs_[i] : 0;
                const i64 high = i + length < dividend.limbs_.size() ? dividend.limbs_[i + length] : 0;
                const auto product = static_cast<i64>(restore_coefficient(a[i], b[i]));
                result.limbs_[i] = split(low + high + carry - product);
            }
            // 上から出た桁上がり・桁借りは、最下位桁へ戻す。
            for (std::size_t i = 0; carry != 0; i = (i + 1) & (length - 1))
            {
                result.limbs_[i] = split(result.limbs_[i] + carry);
            }
            // 逆数を真値より小さく取るので、割り切れるときにも補正前の余りは正。
            // 余りは法より小さく、全桁が基数-1になる0の表現は生じない。
            result.trim();
            return result;
        }
    };

    static std::size_t reciprocal_block(std::size_t quotient, std::size_t divisor, std::size_t length)
    {
        const auto work = [](std::size_t size) { return static_cast<double>(size) * std::bit_width(size); };
        const auto divisor_work = work(length);
        const auto cost = [&](std::size_t block)
        {
            const auto calls = (quotient - 1) / block + 1;
            const auto inverse_work = work(std::bit_ceil(2 * block + 3));
            return static_cast<double>(calls) * (inverse_work + divisor_work) + 4 * inverse_work;
        };
        auto block = std::min(quotient, divisor);
        // 逆数との積を次の変換長へ繰り上げる負担と、ブロック数を比べる。
        for (const auto width : {length / 4 - 2, length / 2 - 2, length - 2})
        {
            const auto candidate = std::min(quotient, width);
            if (cost(candidate) < cost(block))
            {
                block = candidate;
            }
        }
        return block;
    }

    static std::pair<BigInteger, BigInteger> divide_by_reciprocal(
        const BigInteger &dividend, const BigInteger &divisor)
    {
        const auto n = divisor.limbs_.size();
        const auto m = dividend.limbs_.size() - n + 1;
        const auto cyclic_length = std::bit_ceil(n + 1);
        const auto block = reciprocal_block(m, n, cyclic_length);
        if constexpr (Radix == 10)
        {
            constexpr u64 max_terms = (u64{kFirstPrime} * kSecondPrime - 1) / (u64{kBase - 1} * (kBase - 1));
            if (std::max(n, block + 2) > max_terms)
            {
                return divide_by_reciprocal_linear(dividend, divisor);
            }
        }
        const auto precision = block + 1;
        const auto inverse = reciprocal(divisor, precision);
        const auto inverse_length = std::bit_ceil(block + 1 + inverse.limbs_.size());
        PreparedProduct quotient_product(inverse, inverse_length);
        PreparedProduct remainder_product(divisor, cyclic_length);
        const auto chunks = (dividend.limbs_.size() - 1) / block + 1;
        BigInteger quotient;
        quotient.limbs_.resize(dividend.limbs_.size());
        BigInteger remainder;
        for (auto i = chunks; i != 0; --i)
        {
            const auto first = (i - 1) * block;
            auto active = join_limbs(remainder, slice_limbs(dividend, first, block), block);
            if (magnitude_order(active, divisor) < 0)
            {
                remainder = std::move(active);
                continue;
            }
            // 除数がn桁なので、下位n-2桁を省いても仮の商は真の商より高々1小さい。
            const auto high = slice_limbs(active, n - 2, active.limbs_.size());
            auto digits = quotient_product.high_quotient(high, precision, inverse.limbs_.size());
            remainder = remainder_product.remainder(active, digits);
            if (magnitude_order(remainder, divisor) >= 0)
            {
                digits += BigInteger(1);
                remainder -= divisor;
            }
            std::copy(digits.limbs_.begin(), digits.limbs_.end(),
                      quotient.limbs_.begin() + static_cast<std::ptrdiff_t>(first));
        }
        quotient.trim();
        return {std::move(quotient), std::move(remainder)};
    }

public:
    BigInteger(i64 value = 0) : negative_(value < 0)
    {
        const auto bits = static_cast<u64>(value);
        for (auto magnitude = negative_ ? u64{0} - bits : bits; magnitude > 0; magnitude /= kBase)
        {
            limbs_.push_back(static_cast<u32>(magnitude % kBase));
        }
    }

    explicit BigInteger(std::string_view text)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (text.empty())
        {
            throw std::invalid_argument("BigInteger: empty string");
        }
#endif
        negative_ = text.front() == '-';
        const std::size_t first = negative_ || text.front() == '+' ? 1 : 0;
#ifndef SKIP_RUNTIME_CHECKS
        if (first == text.size())
        {
            throw std::invalid_argument("BigInteger: digits required");
        }
#endif
        limbs_.reserve((text.size() - first) / kBlockSize + 1);
        auto end = text.size();
        if constexpr (Radix == 10)
        {
            while (end - first >= kBlockSize)
            {
                end -= kBlockSize;
                limbs_.push_back(parse_six_digits(text.data() + end));
            }
        }
        for (; end > first;)
        {
            const auto start = end - first < kBlockSize ? first : end - kBlockSize;
            u32 value = 0;
            for (auto i = start; i < end; ++i)
            {
                const auto digit = parse_digit(text[i]);
#ifndef SKIP_RUNTIME_CHECKS
                if (digit >= Radix)
                {
                    throw std::invalid_argument("BigInteger: invalid digit");
                }
#endif
                value = value * Radix + digit;
            }
            limbs_.push_back(value);
            end = start;
        }
        trim();
    }

    [[nodiscard]] int sign() const noexcept
    {
        return limbs_.empty() ? 0 : (negative_ ? -1 : 1);
    }

    [[nodiscard]] std::string to_string() const
    {
        if (limbs_.empty())
        {
            return "0";
        }
        if constexpr (Radix == 10)
        {
            if (limbs_.size() <= 3)
            {
                const auto value = static_cast<i64>(small_magnitude());
                std::array<char, std::numeric_limits<i64>::digits10 + 2> digits;
                const auto end = std::to_chars(digits.data(), digits.data() + digits.size(),
                                               negative_ ? -value : value).ptr;
                return std::string(digits.data(), end);
            }
        }
        if constexpr (Radix == 10)
        {
            constexpr auto pairs = []
            {
                std::array<std::array<char, 2>, 100> table{};
                for (int i = 0; i < 100; ++i)
                {
                    table[i] = {static_cast<char>('0' + i / 10), static_cast<char>('0' + i % 10)};
                }
                return table;
            }();
            std::string text;
            text.resize_and_overwrite(kBlockSize * limbs_.size() + static_cast<std::size_t>(negative_),
                [&](char *out, std::size_t)
                {
                    auto *it = out;
                    if (negative_)
                    {
                        *it++ = '-';
                    }
                    it = std::to_chars(it, it + kBlockSize, limbs_.back()).ptr;
                    for (auto i = limbs_.size() - 1; i != 0; --i)
                    {
                        const auto value = limbs_[i - 1];
                        std::memcpy(it, pairs[value / 10000].data(), 2);
                        std::memcpy(it + 2, pairs[(value / 100) % 100].data(), 2);
                        std::memcpy(it + 4, pairs[value % 100].data(), 2);
                        it += 6;
                    }
                    return static_cast<std::size_t>(it - out);
                });
            return text;
        }
        std::string text;
        text.reserve(kBlockSize * limbs_.size() + static_cast<std::size_t>(negative_));
        if (negative_)
        {
            text.push_back('-');
        }
        for (std::size_t i = limbs_.size(); i != 0; --i)
        {
            std::array<char, kBlockSize> block{};
            auto value = limbs_[i - 1];
            for (auto it = block.rbegin(); it != block.rend(); ++it)
            {
                *it = kDigits[value % Radix];
                value /= Radix;
            }
            auto first = block.begin();
            if (i == limbs_.size())
            {
                while (*first == '0')
                {
                    ++first;
                }
            }
            text.append(first, block.end());
        }
        return text;
    }

    [[nodiscard]] BigInteger operator-() const
    {
        auto result = *this;
        result.negative_ = !result.limbs_.empty() && !result.negative_;
        return result;
    }

    friend std::strong_ordering operator<=>(const BigInteger &left, const BigInteger &right) noexcept
    {
        const auto left_sign = left.sign();
        const auto right_sign = right.sign();
        if (left_sign != right_sign)
        {
            return left_sign <=> right_sign;
        }
        return (left_sign * magnitude_order(left, right)) <=> 0;
    }

    friend bool operator==(const BigInteger &left, const BigInteger &right) noexcept
    {
        return (left <=> right) == std::strong_ordering::equal;
    }

    friend BigInteger operator+(const BigInteger &left, const BigInteger &right)
    {
        return add_or_subtract(left, right, false);
    }

    friend BigInteger operator-(const BigInteger &left, const BigInteger &right)
    {
        return add_or_subtract(left, right, true);
    }

    friend BigInteger operator*(const BigInteger &left, const BigInteger &right)
    {
        BigInteger result;
        if (left.limbs_.empty() || right.limbs_.empty())
        {
            return result;
        }
        result.limbs_ = multiply_magnitudes(left.limbs_, right.limbs_);
        result.negative_ = left.negative_ != right.negative_;
        result.trim();
        return result;
    }

    BigInteger &operator+=(const BigInteger &other)
    {
        return *this = *this + other;
    }

    BigInteger &operator-=(const BigInteger &other)
    {
        return *this = *this - other;
    }

    BigInteger &operator*=(const BigInteger &other)
    {
        return *this = *this * other;
    }

    [[nodiscard]] std::pair<BigInteger, i64> divmod(u32 divisor) const
    {
        if (divisor == 0)
        {
            throw std::domain_error("BigInteger: division by zero");
        }
        auto result = *this;
        u64 remainder = 0;
        for (std::size_t i = limbs_.size(); i != 0; --i)
        {
            const auto value = remainder * kBase + limbs_[i - 1];
            result.limbs_[i - 1] = static_cast<u32>(value / divisor);
            remainder = value % divisor;
        }
        result.trim();
        return {std::move(result), static_cast<i64>(remainder) * sign()};
    }

    [[nodiscard]] std::pair<BigInteger, BigInteger> divmod(const BigInteger &divisor) const
    {
        if (divisor.limbs_.empty())
        {
            throw std::domain_error("BigInteger: division by zero");
        }
        if (magnitude_order(*this, divisor) < 0)
        {
            return {BigInteger{}, *this};
        }
        if (limbs_.size() <= 3)
        {
            const auto numerator = small_magnitude();
            const auto denominator = divisor.small_magnitude();
            const auto quotient = static_cast<i64>(numerator / denominator);
            const auto remainder = static_cast<i64>(numerator % denominator);
            return {BigInteger(negative_ != divisor.negative_ ? -quotient : quotient),
                    BigInteger(negative_ ? -remainder : remainder)};
        }
        const auto size = divisor.limbs_.size();
        if (size == 1)
        {
            auto [quotient, remainder] = divmod(divisor.limbs_.front());
            quotient.negative_ = negative_ != divisor.negative_;
            return {std::move(quotient), BigInteger(remainder)};
        }

        const bool recursive = size > kDivisionLeafSize && limbs_.size() - size >= 16;
        const bool use_reciprocal = detail::BigIntegerUseReciprocal(limbs_.size(), size);
        const auto padding = recursive && !use_reciprocal ? std::bit_ceil(size) - size : 0;
        auto dividend = join_limbs(*this, BigInteger{}, padding);
        auto normalized = join_limbs(divisor, BigInteger{}, padding);
        const auto factor = kBase / (normalized.limbs_.back() + 1);
        if (factor != 1)
        {
            scale_limbs(dividend, factor);
            scale_limbs(normalized, factor);
        }
        auto [quotient, remainder] = use_reciprocal ? divide_by_reciprocal(dividend, normalized)
            : recursive ? divide_blocks(dividend, normalized) : divide_normalized(dividend, normalized);
        remainder = slice_limbs(remainder, padding, remainder.limbs_.size());
        if (factor != 1)
        {
            remainder = remainder.divmod(factor).first;
        }
        quotient.negative_ = negative_ != divisor.negative_;
        remainder.negative_ = !remainder.limbs_.empty() && negative_;
        return {std::move(quotient), std::move(remainder)};
    }

    friend BigInteger operator/(const BigInteger &left, const BigInteger &right)
    {
        return left.divmod(right).first;
    }

    friend BigInteger operator%(const BigInteger &left, const BigInteger &right)
    {
        return left.divmod(right).second;
    }

    BigInteger &operator/=(const BigInteger &other)
    {
        return *this = *this / other;
    }

    BigInteger &operator%=(const BigInteger &other)
    {
        return *this = *this % other;
    }
};
#endif
