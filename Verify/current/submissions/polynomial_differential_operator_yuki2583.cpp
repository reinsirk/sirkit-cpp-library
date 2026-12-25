#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: b524f45124e97ef76d3a962294cf8f496dc5955915cb67450dcae5b7f00aeff7
// Verify: https://yukicoder.me/problems/no/2583
// Submission: https://yukicoder.me/submissions/1208441
// Library: Math/Polynomial_Differential_Operator.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/polynomial_differential_operator.md
// 参考（微分を含む遷移）: https://info.atcoder.jp/entry/algorithm_lectures/eigenfunction
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif
namespace sirkit{
#ifndef SIRKIT_NTT_DETAIL_DEFINED
#define SIRKIT_NTT_DETAIL_DEFINED
namespace  detail{
consteval bool ntt_prime(std::uint32_t n)noexcept{
if(n < 2 || n % 2 == 0)return n == 2;
for(std::uint32_t d=3;d <= n / d;d += 2)if(n % d == 0)return false;
return true;
}
consteval std::uint32_t ntt_power(std::uint32_t a,std::uint32_t exponent,std::uint32_t mod)noexcept{
std::uint32_t result=1;
for(;exponent != 0;exponent >>= 1){
if(exponent & 1)result=static_cast<std::uint32_t>(std::uint64_t{result}* a % mod);
a=static_cast<std::uint32_t>(std::uint64_t{a}* a % mod);
}
return result;
}
inline std::size_t convolution_result_size(std::size_t a,std::size_t b,const char* overflow_message){
if(a == 0 || b == 0)return 0;
if(a - 1 > std::numeric_limits<std::size_t>::max()- b)
throw std::length_error(overflow_message);
return a - 1 + b;
}
}
#endif
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#ifndef SIRKIT_NTT_SIMD_DETAIL_DEFINED
#define SIRKIT_NTT_SIMD_DETAIL_DEFINED
namespace  detail{
inline bool ntt_avx2_available()noexcept{
static const bool available=__builtin_cpu_supports("avx2");
return available;
}
}
#endif
#endif
#ifndef SIRKIT_NTT_DEFINED
#define SIRKIT_NTT_DEFINED
template <std::uint32_t Mod=998244353,std::uint32_t Root=3>
class NTT{
template <unsigned Radix>
friend class BigInteger;
static_assert(Mod >= 3 && Mod <(std::uint32_t{1}<< 31)&&  ::sirkit::detail ::ntt_prime(Mod),
"NTT modulus must be an odd prime below 2^31");
static_assert(Root > 0 && Root < Mod,"NTT root outside modulus");
static constexpr int rank_=std::countr_zero(Mod - 1);
static constexpr std::uint32_t highest_root_=::sirkit::detail ::ntt_power(Root,(Mod - 1)>> rank_,Mod);
static_assert(::sirkit::detail ::ntt_power(highest_root_,std::uint32_t{1}<<(rank_ - 1),Mod)== Mod - 1,
"NTT root has insufficient power-of-two order");
std::vector<std::uint32_t> roots_;
static constexpr std::uint32_t multiply(std::uint32_t a,std::uint32_t b)noexcept{
return static_cast<std::uint32_t>(std::uint64_t{a}* b % Mod);
}
static constexpr std::uint32_t add(std::uint32_t a,std::uint32_t b)noexcept{
const auto sum=a + b;
return sum >= Mod ? sum - Mod : sum;
}
static constexpr std::uint32_t subtract(std::uint32_t a,std::uint32_t b)noexcept{
return a >= b ? a - b : a + Mod - b;
}
static constexpr bool montgomery_=Mod <(std::uint32_t{1}<< 30);
static constexpr std::uint32_t negative_inverse_=[]{
std::uint32_t x=Mod;for(int i=0;i<5;++i)x*=2u-Mod*x;return 0u-x;
}();
static constexpr std::uint32_t montgomery_one_=static_cast<std::uint32_t>((std::uint64_t{1}<< 32)%Mod);
static constexpr std::uint32_t r_squared_=static_cast<std::uint32_t>(std::uint64_t{montgomery_one_}*montgomery_one_%Mod);
static constexpr std::array<std::uint32_t,rank_ + 1> stage_roots_=[]{
std::array<std::uint32_t,rank_ + 1> table{};
table[rank_]=highest_root_;
for(int k=rank_;k >= 2;--k)
table[k - 1]=static_cast<std::uint32_t>(std::uint64_t{table[k]}* table[k] % Mod);
if constexpr(montgomery_){
for(auto& value : table){
const auto product=std::uint64_t{value}* r_squared_;
const auto q=static_cast<std::uint32_t>(std::uint64_t{static_cast<std::uint32_t>(product)}* negative_inverse_);
value=static_cast<std::uint32_t>((product + std::uint64_t{q}* Mod)>> 32);
}
}
return table;
}();
static constexpr std::uint32_t working_multiply(std::uint32_t a,std::uint32_t b)noexcept{
if constexpr(montgomery_){
const auto product=std::uint64_t{a}*b;
const auto q=static_cast<std::uint32_t>(product)*negative_inverse_;
const auto value=static_cast<std::uint32_t>((product+std::uint64_t{q}*Mod)>>32);
return value;
}else return multiply(a,b);
}
static constexpr std::uint32_t working_normalize(std::uint32_t value)noexcept{
if constexpr(montgomery_)return value>=Mod?value-Mod:value;
else return value;
}
static constexpr std::uint32_t working_add(std::uint32_t a,std::uint32_t b)noexcept{
if constexpr(montgomery_){const auto value=a+b;return value>=2*Mod?value-2*Mod:value;}
else return add(a,b);
}
static constexpr std::uint32_t working_subtract(std::uint32_t a,std::uint32_t b)noexcept{
if constexpr(montgomery_)return a>=b?a-b:a+2*Mod-b;
else return subtract(a,b);
}
static constexpr std::uint32_t encode(std::uint32_t value)noexcept{
if constexpr(montgomery_)return working_multiply(value,r_squared_);
else return value;
}
template<bool Encode,bool Check>
static void bit_reverse_convert(std::vector<std::uint32_t>& a){
const auto convert=[](std::uint32_t value){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(value>=Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
if constexpr(Encode)return encode(value);
else return working_normalize(working_multiply(value,1));
};
a[0]=convert(a[0]);
for(std::size_t i=1,reverse=0;i<a.size();++i){
std::size_t bit=a.size()>>1;
for(;reverse&bit;bit>>=1)reverse^=bit;
reverse^=bit;
if(i<reverse){const auto lo=convert(a[i]),hi=convert(a[reverse]);a[i]=hi;a[reverse]=lo;}
else if(i==reverse)a[i]=convert(a[i]);
}
}
template <std::integral T>
static std::uint32_t normalize(T value)noexcept{
static_assert(sizeof(T)<= sizeof(std::uint64_t));
if constexpr(std::is_signed_v<T>){
const auto remainder=static_cast<std::int64_t>(value)% static_cast<std::int64_t>(Mod);
return static_cast<std::uint32_t>(remainder < 0 ? remainder + Mod : remainder);
}else return static_cast<std::uint32_t>(static_cast<std::uint64_t>(value)% Mod);
}
static std::size_t result_size(std::size_t a,std::size_t b){
return  ::sirkit::detail ::convolution_result_size(a,b,"NTT: convolution size overflow");
}
static std::size_t transform_size(std::size_t output){
if(output > max_length())throw std::length_error("NTT: transform too long");
return std::bit_ceil(output);
}
static void bit_reverse(std::vector<std::uint32_t>& a)noexcept{
const std::size_t n=a.size();
for(std::size_t i=1,reverse=0;i < n;++i){
std::size_t bit=n >> 1;
for(;reverse & bit;bit >>= 1)reverse ^= bit;
reverse ^= bit;
if(i < reverse)std::swap(a[i],a[reverse]);
}
}
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
static bool use_avx2(std::size_t n)noexcept{
if constexpr(montgomery_)return n>=16 &&  ::sirkit::detail ::ntt_avx2_available();
else return false;
}
[[gnu::always_inline,gnu::target("avx2")]]
static inline __m256i vector_reduce(__m256i value)noexcept{
const auto mod=_mm256_set1_epi32(static_cast<int>(Mod));
return _mm256_min_epu32(value,_mm256_sub_epi32(value,mod));
}
[[gnu::always_inline,gnu::target("avx2")]]
static inline __m256i vector_add(__m256i a,__m256i b)noexcept{
const auto sum=_mm256_add_epi32(a,b);return _mm256_min_epu32(sum,_mm256_sub_epi32(sum,_mm256_set1_epi32(static_cast<int>(2*Mod))));
}
[[gnu::always_inline,gnu::target("avx2")]]
static inline __m256i vector_subtract(__m256i a,__m256i b)noexcept{
const auto difference=_mm256_sub_epi32(a,b);return _mm256_min_epu32(difference,_mm256_add_epi32(difference,_mm256_set1_epi32(static_cast<int>(2*Mod))));
}
[[gnu::always_inline,gnu::target("avx2")]]
static inline __m256i vector_multiply(__m256i a,__m256i b)noexcept{
const auto mod=_mm256_set1_epi32(static_cast<int>(Mod));
const auto inverse=_mm256_set1_epi32(static_cast<int>(negative_inverse_));
const auto even=_mm256_mul_epu32(a,b);
const auto odd=_mm256_mul_epu32(_mm256_srli_epi64(a,32),_mm256_srli_epi64(b,32));
const auto q_even=_mm256_mul_epu32(even,inverse),q_odd=_mm256_mul_epu32(odd,inverse);
const auto reduced_even=_mm256_srli_epi64(_mm256_add_epi64(even,_mm256_mul_epu32(q_even,mod)),32);
const auto reduced_odd=_mm256_add_epi64(odd,_mm256_mul_epu32(q_odd,mod));
return _mm256_blend_epi32(reduced_even,reduced_odd,0xaa);
}
[[gnu::always_inline,gnu::target("avx2")]]
static inline __m256i vector_multiply_quarter_root(__m256i value,__m256i imaginary)noexcept{
const auto odd=_mm256_mul_epu32(_mm256_srli_epi64(value,32),imaginary);
const auto q=_mm256_mul_epu32(odd,_mm256_set1_epi32(static_cast<int>(negative_inverse_)));
const auto reduced=_mm256_add_epi64(odd,_mm256_mul_epu32(q,_mm256_set1_epi32(static_cast<int>(Mod))));
return _mm256_blend_epi32(value,reduced,0xaa);
}
[[gnu::always_inline,gnu::target("avx2")]]
static inline __m256i vector_multiply_prepared(__m256i a,__m256i b,
__m256i b_times_negative_inverse)noexcept{
const auto mod=_mm256_set1_epi32(static_cast<int>(Mod));
const auto even=_mm256_mul_epu32(a,b);
const auto odd=_mm256_mul_epu32(_mm256_srli_epi64(a,32),_mm256_srli_epi64(b,32));
const auto q_even=_mm256_mul_epu32(a,b_times_negative_inverse);
const auto q_odd=_mm256_mul_epu32(_mm256_srli_epi64(a,32),_mm256_srli_epi64(b_times_negative_inverse,32));
const auto reduced_even=_mm256_srli_epi64(_mm256_add_epi64(even,_mm256_mul_epu32(q_even,mod)),32);
const auto reduced_odd=_mm256_add_epi64(odd,_mm256_mul_epu32(q_odd,mod));
return _mm256_blend_epi32(reduced_even,reduced_odd,0xaa);
}
#ifndef SKIP_RUNTIME_CHECKS
[[gnu::always_inline,gnu::target("avx2")]]
static inline void vector_check(__m256i value){
const auto maximum=_mm256_set1_epi32(static_cast<int>(Mod-1));
if(_mm256_movemask_epi8(_mm256_cmpeq_epi32(value,_mm256_min_epu32(value,maximum)))!=-1)
throw std::invalid_argument("NTT: coefficient not normalized");
}
#endif
[[gnu::target("avx2")]]
static void pointwise_avx2(std::vector<std::uint32_t>& a,const std::vector<std::uint32_t>& b)noexcept{
for(std::size_t i=0;i<a.size();i+=8){
const auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+i));
const auto y=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(b.data()+i));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+i),vector_multiply(x,y));
}
}
[[gnu::target("avx2")]]
void prepare_avx2(std::size_t previous,std::size_t length){
for(std::size_t half=previous;half < length;half <<= 1){
const auto step=stage_roots_[std::countr_zero(half)+ 1];
const auto scale=_mm256_set1_epi32(static_cast<int>(step));
std::size_t j=0;
for(;j + 8 <= half / 2;j += 8){
const auto value=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+ half / 2 + j));
const auto product=vector_multiply(value,scale);
const auto low=_mm256_unpacklo_epi32(value,product);
const auto high=_mm256_unpackhi_epi32(value,product);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(roots_.data()+ half + 2 * j),_mm256_permute2x128_si256(low,high,0x20));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(roots_.data()+ half + 2 * j + 8),_mm256_permute2x128_si256(low,high,0x31));
}
for(;j < half / 2;++j){
const auto value=roots_[half / 2 + j];
roots_[half + 2 * j]=value;
roots_[half + 2 * j + 1]=working_multiply(value,step);
}
}
}
template<bool Check>
[[gnu::target("avx2")]]
static std::vector<std::uint32_t> naive_avx2(std::vector<std::uint32_t>& a,std::vector<std::uint32_t>& b,std::size_t output){
if(a.size()>b.size())a.swap(b);
std::vector<std::uint32_t> result(output);
for(std::size_t i=0;i<a.size();++i){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(a[i]>=Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
const auto encoded_coefficient=encode(a[i]);
const auto coefficient=_mm256_set1_epi32(static_cast<int>(encoded_coefficient));
const auto coefficient_times_inverse=static_cast<std::uint32_t>(std::uint64_t{encoded_coefficient}* negative_inverse_);
const auto qcoefficient=_mm256_set1_epi32(static_cast<int>(coefficient_times_inverse));
std::size_t j=0;
for(;j+8<=b.size();j+=8){
const auto input=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(b.data()+j));
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(i==0)vector_check(input);
#endif
const auto old=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(result.data()+i+j));
const auto product=vector_reduce(vector_multiply_prepared(input,coefficient,qcoefficient));
const auto sum=vector_reduce(_mm256_add_epi32(old,product));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(result.data()+i+j),sum);
}
for(;j<b.size();++j){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(i==0&&b[j]>=Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
result[i+j]=add(result[i+j],multiply(a[i],b[j]));
}
}
return result;
}
template<bool Check,bool SkipFirst=false>
[[gnu::target("avx2")]]
void forward_avx2(std::vector<std::uint32_t>& a,[[maybe_unused]] std::size_t remaining_length=0)const{
const auto n=a.size();
std::size_t length=SkipFirst ? remaining_length : n;
for(;length>=32;length>>=2){
const auto quarter=length/4;
for(std::size_t block=0;block<n;block+=length)for(std::size_t j=0;j<quarter;j+=8){
auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
auto x1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+quarter));
auto x2=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+2*quarter));
auto x3=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+3*quarter));
if constexpr(!SkipFirst)if(length==n){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check){vector_check(x0);vector_check(x1);vector_check(x2);vector_check(x3);}
#endif
const auto r2=_mm256_set1_epi32(static_cast<int>(r_squared_));
x0=vector_multiply(x0,r2);x1=vector_multiply(x1,r2);x2=vector_multiply(x2,r2);x3=vector_multiply(x3,r2);
}
const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
const auto second=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+3*quarter+j));
const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
const auto v0=vector_add(x0,x2),v1=vector_add(x1,x3);
const auto v2=vector_multiply(vector_subtract(x0,x2),first),v3=vector_multiply(vector_subtract(x1,x3),second);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(v0,v1));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+quarter),vector_multiply(vector_subtract(v0,v1),third));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+2*quarter),vector_add(v2,v3));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+3*quarter),vector_multiply(vector_subtract(v2,v3),third));
}
}
if(length==16){
const auto half=length>>1;
for(std::size_t block=0;block<n;block+=length){
std::size_t j=0;
for(;j+8<=half;j+=8){
auto u=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
auto v=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+half));
if constexpr(!SkipFirst)if(length==n){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check){vector_check(u);vector_check(v);}
#endif
const auto r2=_mm256_set1_epi32(static_cast<int>(r_squared_));
u=vector_multiply(u,r2);v=vector_multiply(v,r2);
}
const auto roots=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+half+j));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(u,v));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+half),vector_multiply(vector_subtract(u,v),roots));
}
for(;j<half;++j){
auto u=a[block+j],v=a[block+j+half];
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(length==n&&(u>=Mod||v>=Mod))throw std::invalid_argument("NTT: coefficient not normalized");
#endif
if constexpr(!SkipFirst)if(length==n){u=encode(u);v=encode(v);}
a[block+j]=working_add(u,v);a[block+j+half]=working_multiply(working_subtract(u,v),roots_[half+j]);
}
}
}
const auto u4=_mm256_setr_epi32(0,1,0,1,4,5,4,5),v4=_mm256_setr_epi32(2,3,2,3,6,7,6,7);
const auto r4=_mm256_set1_epi32(static_cast<int>(roots_[3]));
const auto r8=_mm256_setr_epi32(static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]),static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]));
for(std::size_t block=0;block<n;block+=8){
auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block));
auto u=_mm256_permute2x128_si256(x,x,0),v=_mm256_permute2x128_si256(x,x,0x11);
x=_mm256_blend_epi32(vector_add(u,v),vector_multiply(vector_subtract(u,v),r8),0xf0);
u=_mm256_permutevar8x32_epi32(x,u4);v=_mm256_permutevar8x32_epi32(x,v4);
x=_mm256_blend_epi32(vector_add(u,v),vector_multiply_quarter_root(vector_subtract(u,v),r4),0xcc);
u=_mm256_shuffle_epi32(x,_MM_SHUFFLE(2,2,0,0));v=_mm256_shuffle_epi32(x,_MM_SHUFFLE(3,3,1,1));
x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xaa);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block),x);
}
}
template<bool Check>
[[gnu::target("avx2")]]
void forward_zero_padded_avx2(std::vector<std::uint32_t>& a)const{
const auto n=a.size(),quarter=n/4;
const auto r2=_mm256_set1_epi32(static_cast<int>(r_squared_));
for(std::size_t j=0;j<quarter;j+=8){
auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+j));
auto x1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+quarter+j));
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check){vector_check(x0);vector_check(x1);}
#endif
x0=vector_multiply(x0,r2);x1=vector_multiply(x1,r2);
const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
const auto second=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+3*quarter+j));
const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
const auto v2=vector_multiply(x0,first),v3=vector_multiply(x1,second);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+j),vector_add(x0,x1));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+quarter+j),vector_multiply(vector_subtract(x0,x1),third));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+2*quarter+j),vector_add(v2,v3));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+3*quarter+j),vector_multiply(vector_subtract(v2,v3),third));
}
forward_avx2<false,true>(a,n/4);
}
template<bool Check,bool Encode>
[[gnu::target("avx2")]]
void forward_zero_quarters_avx2(std::vector<std::uint32_t>& a,
std::size_t length,std::size_t active)const{
const auto quarter=length/4;
for(std::size_t block=0;block<a.size();block+=length)for(std::size_t j=0;j<active;j+=8){
auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
if constexpr(Encode){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)vector_check(x0);
#endif
x0=vector_multiply(x0,_mm256_set1_epi32(static_cast<int>(r_squared_)));
}
const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
const auto v2=vector_multiply(x0,first);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),x0);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+quarter+j),vector_multiply(x0,third));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+2*quarter+j),v2);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+3*quarter+j),vector_multiply(v2,third));
}
}
template<bool Check>
[[gnu::target("avx2")]]
void backward_avx2(std::vector<std::uint32_t>& a)const{
const auto n=a.size();
const auto u4=_mm256_setr_epi32(0,1,0,1,4,5,4,5),v4=_mm256_setr_epi32(2,3,2,3,6,7,6,7);
const auto r4=_mm256_set1_epi32(static_cast<int>(roots_[3]));
const auto r8=_mm256_setr_epi32(static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]),static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]));
for(std::size_t block=0;block<n;block+=8){
auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block));
auto u=_mm256_shuffle_epi32(x,_MM_SHUFFLE(2,2,0,0)),v=_mm256_shuffle_epi32(x,_MM_SHUFFLE(3,3,1,1));
x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xaa);
u=_mm256_permutevar8x32_epi32(x,u4);v=vector_multiply_quarter_root(_mm256_permutevar8x32_epi32(x,v4),r4);
x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xcc);
u=_mm256_permute2x128_si256(x,x,0);v=vector_multiply(_mm256_permute2x128_si256(x,x,0x11),r8);
x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xf0);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block),x);
}
std::size_t completed=8;
for(std::size_t length=32;length<=n;){
const auto quarter=length/4;
for(std::size_t block=0;block<n;block+=length)for(std::size_t j=0;j<quarter;j+=8){
const auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
const auto raw1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+quarter));
const auto x2=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+2*quarter));
const auto raw3=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+3*quarter));
const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
const auto second=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+3*quarter+j));
const auto x1=vector_multiply(raw1,first),x3=vector_multiply(raw3,first);
const auto v0=vector_add(x0,x1),v1=vector_subtract(x0,x1);
const auto v2=vector_multiply(vector_add(x2,x3),second),v3=vector_multiply(vector_subtract(x2,x3),third);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(v0,v2));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+quarter),vector_add(v1,v3));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+2*quarter),vector_subtract(v0,v2));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+3*quarter),vector_subtract(v1,v3));
}
completed=length;
if(length>n/4)break;
length*=4;
}
if(completed<n){
const auto length=n;
const auto half=length>>1;
for(std::size_t block=0;block<n;block+=length){
std::size_t j=0;
for(;j+8<=half;j+=8){
const auto u=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
const auto raw=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+half));
const auto roots=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+half+j));
const auto v=vector_multiply(raw,roots);
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(u,v));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+half),vector_subtract(u,v));
}
for(;j<half;++j){
const auto u=a[block+j],raw=a[block+j+half];
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(length==2&&(u>=Mod||raw>=Mod))throw std::invalid_argument("NTT: coefficient not normalized");
#endif
const auto v=working_multiply(raw,roots_[half+j]);
a[block+j]=working_add(u,v);a[block+j+half]=working_subtract(u,v);
}
}
}
const auto inverse_n=static_cast<std::uint32_t>(Mod -(Mod - 1)/ static_cast<std::uint32_t>(n));
const auto scale=_mm256_set1_epi32(static_cast<int>(inverse_n));
const auto reverse=_mm256_setr_epi32(7,6,5,4,3,2,1,0);
a[0]=working_normalize(working_multiply(a[0],inverse_n));
std::size_t i=1;
for(;i+8<=n/2;i+=8){
const auto lo=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+i));
const auto hi=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+n-i-7));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+i),_mm256_permutevar8x32_epi32(vector_reduce(vector_multiply(hi,scale)),reverse));
_mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+n-i-7),_mm256_permutevar8x32_epi32(vector_reduce(vector_multiply(lo,scale)),reverse));
}
for(;i<n-i;++i){
const auto lo=working_normalize(working_multiply(a[i],inverse_n)),hi=working_normalize(working_multiply(a[n-i],inverse_n));
a[i]=hi;a[n-i]=lo;
}
a[n/2]=working_normalize(working_multiply(a[n/2],inverse_n));
}
#endif
template <bool Check>
void forward(std::vector<std::uint32_t>& a)const{
const std::size_t n=a.size();
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
if constexpr(montgomery_)if(use_avx2(n)){forward_avx2<Check>(a);return;}
#endif
for(std::size_t length=n;length >= 2;length >>= 1){
const std::size_t half=length >> 1;
for(std::size_t block=0;block < n;block += length)
for(std::size_t j=0;j < half;++j){
auto u=a[block + j],v=a[block + j + half];
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(length == n &&(u >= Mod || v >= Mod))
throw std::invalid_argument("NTT: coefficient not normalized");
#endif
if constexpr(montgomery_)if(length==n){u=encode(u);v=encode(v);}
a[block + j]=working_add(u,v);
a[block + j + half]=working_multiply(working_subtract(u,v),roots_[half + j]);
}
}
}
template<bool Check>
void forward_padded(std::vector<std::uint32_t>& a,[[maybe_unused]] std::size_t input_size)const{
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
if constexpr(montgomery_)if(a.size()>=32 && input_size<=a.size()/2 && use_avx2(a.size())){
if(input_size<=a.size()/4){
const auto active=(input_size+7)&~std::size_t{7};
auto length=a.size();
forward_zero_quarters_avx2<Check,true>(a,length,active);
length/=4;
while(length>=32 && active<=length/4){
forward_zero_quarters_avx2<false,false>(a,length,active);
length/=4;
}
forward_avx2<false,true>(a,length);return;
}
forward_zero_padded_avx2<Check>(a);return;
}
#endif
forward<Check>(a);
}
template <bool Check>
void backward(std::vector<std::uint32_t>& a)const{
const std::size_t n=a.size();
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
if constexpr(montgomery_)if(use_avx2(n)){backward_avx2<Check>(a);return;}
#endif
for(std::size_t length=2;length <= n;length <<= 1){
const std::size_t half=length >> 1;
for(std::size_t block=0;block < n;block += length)
for(std::size_t j=0;j < half;++j){
const auto u=a[block + j],raw=a[block + j + half];
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(length == 2 &&(u >= Mod || raw >= Mod))
throw std::invalid_argument("NTT: coefficient not normalized");
#endif
const auto v=working_multiply(raw,roots_[half + j]);
a[block + j]=working_add(u,v);
a[block + j + half]=working_subtract(u,v);
}
}
const auto inverse_n=static_cast<std::uint32_t>(Mod -(Mod - 1)/ static_cast<std::uint32_t>(n));
a[0]=working_normalize(working_multiply(a[0],inverse_n));
for(std::size_t i=1;i < n - i;++i){
const auto lo=working_normalize(working_multiply(a[i],inverse_n)),hi=working_normalize(working_multiply(a[n - i],inverse_n));
a[i]=hi;a[n - i]=lo;
}
if(n > 1)a[n / 2]=working_normalize(working_multiply(a[n / 2],inverse_n));
}
void multiply_spectra(std::vector<std::uint32_t>& a,const std::vector<std::uint32_t>& b)const{
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
if(use_avx2(a.size())){
pointwise_avx2(a,b);
return;
}
#endif
for(std::size_t i=0;i < a.size();++i)a[i]=working_multiply(a[i],b[i]);
}
template <bool Check>
std::vector<std::uint32_t> compute(std::vector<std::uint32_t> a,std::vector<std::uint32_t> b){
const std::size_t output=result_size(a.size(),b.size());
if(output == 0)return{};
if(std::min(a.size(),b.size())<= 32){
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
if(use_avx2(output))return naive_avx2<Check>(a,b,output);
#endif
std::vector<std::uint32_t> result(output);
for(std::size_t i=0;i < a.size();++i){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(a[i] >= Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
for(std::size_t j=0;j < b.size();++j){
#ifndef SKIP_RUNTIME_CHECKS
if constexpr(Check)if(i == 0 && b[j] >= Mod)
throw std::invalid_argument("NTT: coefficient not normalized");
#endif
result[i + j]=add(result[i + j],multiply(a[i],b[j]));
}
}
return result;
}
const auto length=transform_size(output);
prepare(length);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
const auto input_a=a.size(),input_b=b.size();
#endif
a.resize(length);b.resize(length);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
forward_padded<Check>(a,input_a);forward_padded<Check>(b,input_b);
#else
forward<Check>(a);forward<Check>(b);
#endif
multiply_spectra(a,b);
backward<false>(a);a.resize(output);
return a;
}
public:
static constexpr std::uint32_t modulus()noexcept{return Mod;}
static constexpr std::size_t max_length()noexcept{return std::size_t{1}<< rank_;}
[[nodiscard]] std::size_t roots_capacity()const noexcept{return roots_.size();}
void clear_cache()noexcept{std::vector<std::uint32_t>{}.swap(roots_);}
void prepare(std::size_t length){
if(length == 0)return;
if(!std::has_single_bit(length)|| length > max_length())
throw std::length_error("NTT: length must be a supported power of two");
if(length <= 1 || length <= roots_.size())return;
const std::size_t previous=std::max<std::size_t>(2,roots_.size());
roots_.resize(length);roots_[1]=encode(1);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
if constexpr(montgomery_)if(length >= 256 && use_avx2(length)){
prepare_avx2(previous,length);
return;
}
#endif
for(std::size_t half=previous;half < length;half <<= 1){
const auto step=stage_roots_[std::countr_zero(half)+ 1];
for(std::size_t j=0;j < half/2;++j){
const auto value=roots_[half/2+j];
roots_[half+2*j]=value;
roots_[half+2*j+1]=working_multiply(value,step);
}
}
}
void transform(std::vector<std::uint32_t>& a,bool inverse=false){
if(a.empty())return;
prepare(a.size());
if(a.size()== 1){
#ifndef SKIP_RUNTIME_CHECKS
if(a[0] >= Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
return;
}
if constexpr(montgomery_){
if(inverse){bit_reverse_convert<true,true>(a);backward<false>(a);}
else{forward<true>(a);bit_reverse_convert<false,false>(a);}
}else{
if(inverse){bit_reverse(a);backward<true>(a);}
else{forward<true>(a);bit_reverse(a);}
}
}
template <std::integral T,std::integral U>
std::vector<std::uint32_t> convolution(const std::vector<T>& a,const std::vector<U>& b){
if(a.empty()|| b.empty())return{};
const auto output=result_size(a.size(),b.size());
if(std::min(a.size(),b.size())> 32)(void)transform_size(output);
std::vector<std::uint32_t> x(a.size()),y(b.size());
for(std::size_t i=0;i < a.size();++i)x[i]=normalize<T>(a[i]);
for(std::size_t i=0;i < b.size();++i)y[i]=normalize<U>(b[i]);
return compute<false>(std::move(x),std::move(y));
}
std::vector<std::uint32_t> convolution_normalized(std::vector<std::uint32_t> a,
std::vector<std::uint32_t> b){
return compute<true>(std::move(a),std::move(b));
}
template <std::integral T>
std::vector<std::uint32_t> square(const std::vector<T>& a){
if(a.size()<= 32)return convolution(a,a);
const auto output=result_size(a.size(),a.size()),length=transform_size(output);
prepare(length);
std::vector<std::uint32_t> x(length);
for(std::size_t i=0;i < a.size();++i)x[i]=normalize<T>(a[i]);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
forward_padded<false>(x,a.size());
#else
forward<false>(x);
#endif
multiply_spectra(x,x);
backward<false>(x);x.resize(output);
return x;
}
};
#endif
#ifndef SIRKIT_CONVOLUTION_MOD_DEFINED
#define SIRKIT_CONVOLUTION_MOD_DEFINED
template <std::uint32_t Mod=998244353,std::uint32_t Root=3,std::integral T,std::integral U>
std::vector<std::uint32_t> ConvolutionMod(const std::vector<T>& a,const std::vector<U>& b){
return NTT<Mod,Root>{}.convolution(a,b);
}
#endif
}
#include <initializer_list>
namespace sirkit{
}
#include <optional>
namespace sirkit{
#ifndef SIRKIT_FORMAL_POWER_SERIES_DETAIL_DEFINED
#define SIRKIT_FORMAL_POWER_SERIES_DETAIL_DEFINED
namespace  detail{
inline constexpr std::uint32_t fps_modulus=998244353;
inline std::uint32_t fps_add(std::uint32_t a,std::uint32_t b)noexcept{
const auto value=a + b;return value >= fps_modulus ? value - fps_modulus : value;
}
inline std::uint32_t fps_subtract(std::uint32_t a,std::uint32_t b)noexcept{
return a >= b ? a - b : a + fps_modulus - b;
}
inline std::uint32_t fps_multiply(std::uint32_t a,std::uint32_t b)noexcept{
return static_cast<std::uint32_t>(std::uint64_t{a}* b % fps_modulus);
}
inline std::uint32_t fps_power(std::uint32_t value,std::uint64_t exponent)noexcept{
std::uint32_t result=1;
for(;exponent != 0;exponent >>= 1){
if(exponent & 1)result=fps_multiply(result,value);
value=fps_multiply(value,value);
}
return result;
}
inline NTT<>& fps_engine(){
static thread_local NTT<> engine;
return engine;
}
inline std::vector<std::uint32_t>& fps_integer_inverses(){
static thread_local std::vector<std::uint32_t> values;
return values;
}
inline void fps_prepare_inverses(std::size_t n){
if(n >= fps_modulus)throw std::length_error("FormalPowerSeries: noninvertible integration index");
auto& table=fps_integer_inverses();
if(table.size()< 2){table.resize(2);table[1]=1;}
if(n < table.size())return;
const auto first=table.size();table.resize(n + 1);
for(std::size_t i=first;i <= n;++i)
table[i]=fps_modulus - static_cast<std::uint32_t>(
std::uint64_t{fps_modulus / static_cast<std::uint32_t>(i)}* table[fps_modulus % i] % fps_modulus);
}
inline void fps_require_precision(std::size_t n){
if(n > NTT<>::max_length()/ 2)throw std::length_error("FormalPowerSeries: precision exceeds NTT budget");
}
inline std::optional<std::uint32_t> fps_scalar_sqrt(std::uint32_t value)noexcept{
if(value == 0)return 0;
if(fps_power(value,(fps_modulus - 1)/ 2)!= 1)return std::nullopt;
constexpr std::uint32_t odd=119;
auto root=fps_power(value,(odd + 1)/ 2),remainder=fps_power(value,odd);
auto correction=fps_power(3,odd);
unsigned remaining=23;
while(remainder != 1){
unsigned first=0;auto probe=remainder;
while(probe != 1){probe=fps_multiply(probe,probe);++first;}
const auto change=fps_power(correction,std::uint32_t{1}<<(remaining - first - 1));
root=fps_multiply(root,change);correction=fps_multiply(change,change);
remainder=fps_multiply(remainder,correction);remaining=first;
}
return std::min(root,fps_modulus - root);
}
}
#endif
#ifndef SIRKIT_FORMAL_POWER_SERIES_DEFINED
#define SIRKIT_FORMAL_POWER_SERIES_DEFINED
class FormalPowerSeries{
std::vector<std::uint32_t> coefficients_;
struct Normalized{};
FormalPowerSeries(std::vector<std::uint32_t> values,Normalized)noexcept : coefficients_(std::move(values)){}
template <std::integral T>
static std::uint32_t normalize(T value)noexcept{
static_assert(sizeof(T)<= sizeof(std::uint64_t));
if constexpr(std::is_signed_v<T>){
const auto remainder=static_cast<std::int64_t>(value)% static_cast<std::int64_t>(modulus());
return static_cast<std::uint32_t>(remainder < 0 ? remainder + modulus(): remainder);
}else return static_cast<std::uint32_t>(static_cast<std::uint64_t>(value)% modulus());
}
std::vector<std::uint32_t> short_prefix(std::size_t n)const{
return{coefficients_.begin(),coefficients_.begin()+ std::min(n,size())};
}
static FormalPowerSeries normalized(std::vector<std::uint32_t> values)noexcept{
return FormalPowerSeries(std::move(values),Normalized{});
}
public:
static constexpr std::uint32_t modulus()noexcept{return  ::sirkit::detail ::fps_modulus;}
static constexpr std::size_t max_precision()noexcept{return NTT<>::max_length()/ 2;}
FormalPowerSeries()= default;
explicit FormalPowerSeries(std::size_t n): coefficients_(n){}
explicit FormalPowerSeries(std::vector<std::uint32_t> values): coefficients_(std::move(values)){
for(auto& value : coefficients_)value %= modulus();
}
template <std::integral T>
explicit FormalPowerSeries(const std::vector<T>& values): coefficients_(values.size()){
for(std::size_t i=0;i < values.size();++i)coefficients_[i]=normalize<T>(values[i]);
}
FormalPowerSeries(std::initializer_list<std::int64_t> values): coefficients_(values.size()){
std::size_t at=0;for(auto value : values)coefficients_[at++]=normalize(value);
}
[[nodiscard]] std::size_t size()const noexcept{return coefficients_.size();}
[[nodiscard]] bool empty()const noexcept{return coefficients_.empty();}
[[nodiscard]] const std::vector<std::uint32_t>& coefficients()const noexcept{return coefficients_;}
[[nodiscard]] std::uint32_t operator[](std::size_t i)const{
#ifndef SKIP_RUNTIME_CHECKS
if(i >= size())throw std::out_of_range("FormalPowerSeries: coefficient");
#endif
return coefficients_[i];
}
[[nodiscard]] std::uint32_t get(std::size_t i)const noexcept{return i < size()? coefficients_[i] : 0;}
template <std::integral T>
void set(std::size_t i,T value){
#ifndef SKIP_RUNTIME_CHECKS
if(i >= size())throw std::out_of_range("FormalPowerSeries: coefficient");
#endif
coefficients_[i]=normalize(value);
}
void resize(std::size_t n){coefficients_.resize(n);}
void trim()noexcept{while(!empty()&& coefficients_.back()== 0)coefficients_.pop_back();}
[[nodiscard]] FormalPowerSeries prefix(std::size_t n)const{
std::vector<std::uint32_t> result(n);
std::copy_n(coefficients_.begin(),std::min(n,size()),result.begin());
return normalized(std::move(result));
}
FormalPowerSeries& operator+=(const FormalPowerSeries& other){
if(other.size()> size())coefficients_.resize(other.size());
for(std::size_t i=0;i < other.size();++i)coefficients_[i]=::sirkit::detail ::fps_add(coefficients_[i],other.coefficients_[i]);
return *this;
}
FormalPowerSeries& operator-=(const FormalPowerSeries& other){
if(other.size()> size())coefficients_.resize(other.size());
for(std::size_t i=0;i < other.size();++i)coefficients_[i]=::sirkit::detail ::fps_subtract(coefficients_[i],other.coefficients_[i]);
return *this;
}
FormalPowerSeries& operator*=(const FormalPowerSeries& other){
auto result=::sirkit::detail ::fps_engine().convolution_normalized(coefficients_,other.coefficients_);
coefficients_.swap(result);return *this;
}
FormalPowerSeries& operator/=(const FormalPowerSeries& other){*this=divmod(other).first;return *this;}
FormalPowerSeries& operator%=(const FormalPowerSeries& other){*this=divmod(other).second;return *this;}
friend FormalPowerSeries operator+(FormalPowerSeries a,const FormalPowerSeries& b){a += b;return a;}
friend FormalPowerSeries operator-(FormalPowerSeries a,const FormalPowerSeries& b){a -= b;return a;}
friend FormalPowerSeries operator*(const FormalPowerSeries& a,const FormalPowerSeries& b){
return normalized(::sirkit::detail ::fps_engine().convolution_normalized(a.coefficients_,b.coefficients_));
}
friend FormalPowerSeries operator/(const FormalPowerSeries& a,const FormalPowerSeries& b){return a.divmod(b).first;}
friend FormalPowerSeries operator%(const FormalPowerSeries& a,const FormalPowerSeries& b){return a.divmod(b).second;}
friend bool operator==(const FormalPowerSeries&,const FormalPowerSeries&)= default;
template <std::integral T>
[[nodiscard]] FormalPowerSeries scale(T scalar)const{
auto result=coefficients_;const auto value=normalize(scalar);
for(auto& coefficient : result)coefficient=::sirkit::detail ::fps_multiply(coefficient,value);
return normalized(std::move(result));
}
[[nodiscard]] FormalPowerSeries derivative()const{
if(empty())return{};
std::vector<std::uint32_t> result(size()- 1);
for(std::size_t i=1;i < size();++i)
result[i - 1]=::sirkit::detail ::fps_multiply(coefficients_[i],static_cast<std::uint32_t>(i % modulus()));
return normalized(std::move(result));
}
[[nodiscard]] FormalPowerSeries integral()const{
if(empty())return FormalPowerSeries{0};
::sirkit::detail ::fps_prepare_inverses(size());
const auto& inverses=::sirkit::detail ::fps_integer_inverses();
std::vector<std::uint32_t> result(size()+ 1);
for(std::size_t i=0;i < size();++i)result[i + 1]=::sirkit::detail ::fps_multiply(coefficients_[i],inverses[i + 1]);
return normalized(std::move(result));
}
[[nodiscard]] FormalPowerSeries inverse(std::size_t n)const{
::sirkit::detail ::fps_require_precision(n);
if(n == 0)return{};
if(get(0)== 0)throw std::domain_error("FormalPowerSeries: inverse of zero constant");
std::vector<std::uint32_t> result{::sirkit::detail ::fps_power(get(0),modulus()- 2)};
auto& engine=::sirkit::detail ::fps_engine();
for(std::size_t known=1;known < n;){
const auto target=std::min(n,known * 2);
auto error=engine.convolution_normalized(short_prefix(target),result);
error.resize(target);
for(auto& coefficient : error)coefficient=coefficient == 0 ? 0 : modulus()- coefficient;
error[0]=::sirkit::detail ::fps_add(error[0],2);
result=engine.convolution_normalized(std::move(result),std::move(error));
result.resize(target);
known=target;
}
return normalized(std::move(result));
}
[[nodiscard]] FormalPowerSeries inverse()const{return inverse(size());}
[[nodiscard]] FormalPowerSeries log(std::size_t n)const{
::sirkit::detail ::fps_require_precision(n);
if(n == 0)return{};
#ifndef SKIP_RUNTIME_CHECKS
if(get(0)!= 1)throw std::domain_error("FormalPowerSeries: logarithm constant must be one");
#endif
auto differentiated=normalized(short_prefix(n)).derivative();
auto result=::sirkit::detail ::fps_engine().convolution_normalized(
std::move(differentiated.coefficients_),inverse(n).coefficients_);
result.resize(n - 1);
return normalized(std::move(result)).integral();
}
[[nodiscard]] FormalPowerSeries log()const{return log(size());}
[[nodiscard]] FormalPowerSeries exp(std::size_t n)const{
::sirkit::detail ::fps_require_precision(n);
if(n == 0)return{};
#ifndef SKIP_RUNTIME_CHECKS
if(get(0)!= 0)throw std::domain_error("FormalPowerSeries: exponential constant must be zero");
#endif
FormalPowerSeries result{1};
for(std::size_t known=1;known < n;){
const auto target=std::min(n,known * 2);
auto correction=result.log(target).coefficients_;
for(std::size_t i=0;i < target;++i)correction[i]=::sirkit::detail ::fps_subtract(get(i),correction[i]);
correction[0]=::sirkit::detail ::fps_add(correction[0],1);
auto next=::sirkit::detail ::fps_engine().convolution_normalized(std::move(result.coefficients_),std::move(correction));
next.resize(target);result.coefficients_.swap(next);known=target;
}
return result;
}
[[nodiscard]] FormalPowerSeries exp()const{return exp(size());}
[[nodiscard]] FormalPowerSeries pow(std::uint64_t exponent,std::size_t n)const{
::sirkit::detail ::fps_require_precision(n);
if(n == 0)return{};
if(exponent == 0){auto result=FormalPowerSeries(n);result.coefficients_[0]=1;return result;}
std::size_t leading=0;
while(leading < std::min(n,size())&& coefficients_[leading] == 0)++leading;
if(leading == std::min(n,size())||(leading != 0 && exponent >(n - 1)/ leading))return FormalPowerSeries(n);
const auto shift=leading == 0 ? 0 : leading * static_cast<std::size_t>(exponent);
const auto remaining=n - shift;
const auto first=coefficients_[leading],inverse_first=::sirkit::detail ::fps_power(first,modulus()- 2);
std::vector<std::uint32_t> unit(std::min(remaining,size()- leading));
for(std::size_t i=0;i < unit.size();++i)unit[i]=::sirkit::detail ::fps_multiply(coefficients_[leading + i],inverse_first);
auto logarithm=normalized(std::move(unit)).log(remaining);
const auto reduced_exponent=static_cast<std::uint32_t>(exponent % modulus());
for(auto& coefficient : logarithm.coefficients_)coefficient=::sirkit::detail ::fps_multiply(coefficient,reduced_exponent);
auto powered=logarithm.exp(remaining);
const auto multiplier=::sirkit::detail ::fps_power(first,exponent);
std::vector<std::uint32_t> result(n);
for(std::size_t i=0;i < remaining;++i)result[shift + i]=::sirkit::detail ::fps_multiply(powered.coefficients_[i],multiplier);
return normalized(std::move(result));
}
[[nodiscard]] FormalPowerSeries pow(std::uint64_t exponent)const{return pow(exponent,size());}
[[nodiscard]] std::optional<FormalPowerSeries> sqrt(std::size_t n)const{
::sirkit::detail ::fps_require_precision(n);
if(n == 0)return FormalPowerSeries{};
std::size_t leading=0;
while(leading < std::min(n,size())&& coefficients_[leading] == 0)++leading;
if(leading == std::min(n,size()))return FormalPowerSeries(n);
if(leading & 1)return std::nullopt;
const auto root=::sirkit::detail ::fps_scalar_sqrt(coefficients_[leading]);
if(!root)return std::nullopt;
const auto needed=n - leading;
FormalPowerSeries result{static_cast<std::int64_t>(*root)};
for(std::size_t known=1;known < needed;){
const auto target=std::min(needed,known * 2);
std::vector<std::uint32_t> part(std::min(target,size()- leading));
std::copy_n(coefficients_.begin()+ leading,part.size(),part.begin());
auto ratio=::sirkit::detail ::fps_engine().convolution_normalized(std::move(part),result.inverse(target).coefficients_);
ratio.resize(target);
for(std::size_t i=0;i < target;++i)
ratio[i]=::sirkit::detail ::fps_multiply(::sirkit::detail ::fps_add(ratio[i],result.get(i)),(modulus()+ 1)/ 2);
result.coefficients_.swap(ratio);known=target;
}
std::vector<std::uint32_t> shifted(n);
std::copy(result.coefficients_.begin(),result.coefficients_.end(),shifted.begin()+ leading / 2);
return normalized(std::move(shifted));
}
[[nodiscard]] std::optional<FormalPowerSeries> sqrt()const{return sqrt(size());}
[[nodiscard]] std::pair<FormalPowerSeries,FormalPowerSeries> divmod(const FormalPowerSeries& divisor)const{
auto a=*this,b=divisor;a.trim();b.trim();
if(b.empty())throw std::domain_error("FormalPowerSeries: zero polynomial divisor");
if(a.size()< b.size())return{FormalPowerSeries{},std::move(a)};
const auto quotient_size=a.size()- b.size()+ 1;
FormalPowerSeries quotient;
if(std::min(quotient_size,b.size())<= 32){
quotient.resize(quotient_size);
const auto inverse_leading=::sirkit::detail ::fps_power(b.coefficients_.back(),modulus()- 2);
for(std::size_t at=quotient_size;at != 0;--at){
const auto index=at - 1;
const auto coefficient=::sirkit::detail ::fps_multiply(a.coefficients_[index + b.size()- 1],inverse_leading);
quotient.coefficients_[index]=coefficient;
for(std::size_t j=0;j < b.size();++j)
a.coefficients_[index + j]=::sirkit::detail ::fps_subtract(a.coefficients_[index + j],
::sirkit::detail ::fps_multiply(coefficient,b.coefficients_[j]));
}
a.resize(b.size()- 1);a.trim();quotient.trim();
return{std::move(quotient),std::move(a)};
}
::sirkit::detail ::fps_require_precision(quotient_size);
std::vector<std::uint32_t> reversed_a(quotient_size),reversed_b(std::min(quotient_size,b.size()));
std::copy_n(a.coefficients_.rbegin(),quotient_size,reversed_a.begin());
std::copy_n(b.coefficients_.rbegin(),reversed_b.size(),reversed_b.begin());
auto reversed_quotient=::sirkit::detail ::fps_engine().convolution_normalized(
std::move(reversed_a),normalized(std::move(reversed_b)).inverse(quotient_size).coefficients_);
reversed_quotient.resize(quotient_size);std::reverse(reversed_quotient.begin(),reversed_quotient.end());
quotient=normalized(std::move(reversed_quotient));
auto remainder=std::move(a)- b * quotient;
remainder.resize(b.size()- 1);remainder.trim();quotient.trim();
return{std::move(quotient),std::move(remainder)};
}
static void clear_cache()noexcept{
::sirkit::detail ::fps_engine().clear_cache();
std::vector<std::uint32_t>{}.swap(::sirkit::detail ::fps_integer_inverses());
}
};
#endif
// SPDX-License-Identifier: CC0-1.0
}
#include <algorithm>
namespace sirkit{
}
#include <bit>
namespace sirkit{
}
#include <cstddef>
namespace sirkit{
}
#include <cstdint>
namespace sirkit{
}
#include <memory>
namespace sirkit{
}
#include <new>
namespace sirkit{
#if defined(__linux__)
}
#include <sys/mman.h>
namespace sirkit{
#endif
}
#include <span>
namespace sirkit{
}
#include <stdexcept>
namespace sirkit{
}
#include <utility>
namespace sirkit{
}
#include <vector>
namespace sirkit{
#ifndef SIRKIT_FPS_COMPOSITION_GRID_DEFINED
#define SIRKIT_FPS_COMPOSITION_GRID_DEFINED
namespace detail
{
class CompositionGrid
{
friend class MultivariateComposer;
using Word=std::uint32_t;
using Row=std::vector<Word>;
using Buffer=std::span<Word>;
using Coefs=std::span<const Word>;
static constexpr Word p=998244353;
const std::size_t n;
struct Twiddle
{
Word w,hi;
Twiddle()= default;
explicit Twiddle(Word x): w(x),hi(static_cast<Word>((std::uint64_t{x}<< 32)/ p))
{
}
};
std::span<Twiddle> roots,inv;
struct Layer
{
Word *values;
std::size_t length;
bool direct=false;
};
std::vector<Layer> saved;
struct Free
{
std::align_val_t alignment{64};
void operator()(Word *address)const noexcept
{
::operator delete(address,alignment);
}
};
std::unique_ptr<Word[],Free> storage{nullptr,Free{}};
std::size_t used=0,workspace=0;
void allocate(std::size_t columns,bool trim)
{
std::size_t count=0,capacity=0;
for(std::size_t d=n;d >= 2;d /= 2)
{
const auto q=std::min(n / d,columns);
const auto len=q * d *((q < columns || trim)? 2 : 1);
if(d == 2 && columns == n)
{
count += n;
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
else if(d < n && direct_width(d,len))
{
count += len;
}
#endif
else
{
count += d == n ? 2 * n : d <= 8 ? len : 2 * len;
}
if(d >= 16)
{
capacity=std::max(capacity,count +((d < n && q < columns && wide(d,q))? 4 * n : 2 * d));
}
}
allocate_words(2 * n + std::max(count,capacity));
used=2 * n;
}
static std::unique_ptr<Word[],Free> make_storage(std::size_t count,[[maybe_unused]] bool round_tail)
{
auto bytes=count * sizeof(Word);
auto align=std::align_val_t{64};
#if defined(__linux__) && defined(MADV_HUGEPAGE)
constexpr auto kPage=std::size_t{1}<< 21;
if(bytes >=(round_tail ? kPage / 2 : kPage))
{
align=std::align_val_t{kPage};
if(round_tail)
{
bytes=(bytes + kPage - 1)& ~(kPage - 1);
}
}
#endif
auto ptr=static_cast<Word *>(::operator new(bytes,align));
#if defined(__linux__) && defined(MADV_HUGEPAGE)
if(align == std::align_val_t{kPage})
{
static_cast<void>(::madvise(ptr,bytes,MADV_HUGEPAGE));
}
#endif
return std::unique_ptr<Word[],Free>(ptr,Free{align});
}
void allocate_words(std::size_t count=0)
{
const auto half=std::max(n / 2,std::size_t{1});
static_assert(sizeof(Twiddle)== 2 * sizeof(Word)&& alignof(Twiddle)== alignof(Word));
storage=make_storage(count + 4 * half,true);
workspace=count;
used=0;
const std::span<Twiddle> twiddles{::new(storage.get()+ count)Twiddle[2 * half],2 * half};
roots=twiddles.first(half);
inv=twiddles.last(half);
roots[0]=inv[0]=Twiddle(1);
for(std::size_t i=1;i < roots.size();i *= 2)
{
const auto w=power(3,(p - 1)/(4 * i));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(i >= 8 && vectorized())
{
build_roots(i,w);
continue;
}
#endif
for(std::size_t j=0;j < i;j++)
{
roots[i + j]=Twiddle(mul(roots[j].w,w));
}
for(std::size_t j=0;j < i;j++)
{
auto &t=inv[2 * i - 1 - j];
t.w=p - roots[i + j].w;
t.hi=~roots[i + j].hi;
}
}
}
void save(std::size_t count)
{
saved.push_back({storage.get()+ used,count});
used += count;
}
static Word red(Word x)
{
return std::min(x,x - p * 2);
}
static Word add(Word a,Word b)
{
return red(a + b);
}
static Word sub(Word a,Word b)
{
return red(a + 2 * p - b);
}
static Word normalize(Word a)
{
return std::min(a,a - p);
}
static Word mul(Word a,Word b)
{
return static_cast<Word>(std::uint64_t{a}* b % p);
}
static Word power(Word a,Word b)
{
Word r=1;
for(;b;b >>= 1)
{
if(b & 1)
{
r=mul(a,r);
}
a=mul(a,a);
}
return r;
}
static Word times(Word a,Twiddle w)
{
return a * w.w - Word((std::uint64_t{a}* w.hi)>> 32)* p;
}
static Word invlength(std::size_t m)
{
return p -((p - 1)>> std::countr_zero(m));
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
static bool vectorized()
{
return ntt_avx2_available();
}
static bool direct_width(std::size_t d,std::size_t len)
{
return d >= 8 && d <= 64 && len >= 8 * d && vectorized();
}
using V=__m256i;
struct Ratio
{
V w,hi;
};
[[gnu::target("avx2")]]
static V load(const void *a)
{
return _mm256_loadu_si256(static_cast<const V *>(a));
}
[[gnu::target("avx2")]]
static void put(void *a,V x)
{
_mm256_storeu_si256(static_cast<V *>(a),x);
}
[[gnu::target("avx2")]]
static V fill(Word a)
{
return _mm256_set1_epi32(static_cast<int>(a));
}
[[gnu::target("avx2")]]
static V plus(V x,V y)
{
return _mm256_add_epi32(x,y);
}
[[gnu::target("avx2")]]
static V minus(V x,V y)
{
return _mm256_sub_epi32(x,y);
}
[[gnu::target("avx2")]]
static V red(V x)
{
return _mm256_min_epu32(x,minus(x,fill(p * 2)));
}
[[gnu::target("avx2")]]
static V add(V x,V y)
{
return red(plus(x,y));
}
[[gnu::target("avx2")]]
static V sub(V x,V y)
{
const V r=minus(x,y);
return _mm256_min_epu32(r,plus(r,fill(2 * p)));
}
[[gnu::target("avx2")]]
static Ratio pack(Twiddle w)
{
return{fill(w.w),fill(w.hi)};
}
template <bool Replicate=true>
[[gnu::target("avx2")]]
static V times(V x,const Ratio &m)
{
const auto a0=_mm256_mul_epu32(x,m.hi);
const auto a1 =
_mm256_mul_epu32(_mm256_srli_epi64(x,32),Replicate ? m.hi : _mm256_srli_epi64(m.hi,32));
const V q=_mm256_blend_epi32(_mm256_srli_epi64(a0,32),a1,0xaa);
return minus(_mm256_mullo_epi32(x,m.w),_mm256_mullo_epi32(q,fill(p)));
}
[[gnu::target("avx2")]]
void build_roots(std::size_t i,Word w)
{
const auto t=Twiddle(w),u=Twiddle(mul(w,kRadix));
const Ratio v{_mm256_blend_epi32(fill(w),fill(u.w),0xaa),
_mm256_blend_epi32(fill(t.hi),fill(u.hi),0xaa)};
const auto factor=_mm256_blend_epi32(fill(1),fill(0 - kInverse),0xaa);
const auto negative=_mm256_blend_epi32(fill(p),fill(~Word{0}),0xaa);
for(std::size_t j=0;j < i;j += 4)
{
const auto a=times<false>(_mm256_shuffle_epi32(load(roots.data()+ j),0xa0),v);
const auto r=_mm256_mullo_epi32(tighten(a),factor);
put(roots.data()+ i + j,r);
put(inv.data()+ 2 * i - j - 4,minus(negative,_mm256_permute4x64_epi64(r,0x1b)));
}
}
template <bool Inverse,bool Lazy=false,bool Replicate=true>
[[gnu::target("avx2")]]
static void butterfly(V &x,V &y,const Ratio &w)
{
if constexpr(Inverse)
{
const V t=add(x,y);
y=times<Replicate>(plus(minus(x,y),fill(p * 2)),w);
x=t;
}
else
{
const V b=times<Replicate>(y,w);
x=red(x);
if constexpr(Lazy)
{
y=plus(minus(x,b),fill(2 * p));
x=plus(x,b);
}
else
{
y=sub(x,b);
x=add(x,b);
}
}
}
template <int J>
[[gnu::target("avx2")]]
static V cross(V a,V b)
{
return _mm256_castps_si256(_mm256_shuffle_ps(_mm256_castsi256_ps(a),_mm256_castsi256_ps(b),J));
}
template <bool Inverse,int H>
[[gnu::target("avx2")]]
static void narrow(Word *a,std::size_t k,const Twiddle *tw)
{
for(std::size_t i=0;i < k;i += 8 / H,a += 16)
{
const V v=load(a),z=load(a + 8);
V x,y;
Ratio w;
if constexpr(H == 4)
{
x=_mm256_permute2x128_si256(v,z,0x20);
y=_mm256_permute2x128_si256(v,z,0x31);
const V t =
_mm256_broadcastsi128_si256(_mm_loadu_si128(reinterpret_cast<const __m128i *>(tw + i)));
w={_mm256_permutevar8x32_epi32(t,_mm256_setr_epi32(0,0,0,0,2,2,2,2)),
_mm256_permutevar8x32_epi32(t,_mm256_setr_epi32(1,1,1,1,3,3,3,3))};
}
if constexpr(H == 2)
{
x=_mm256_unpacklo_epi64(v,z);
y=_mm256_unpackhi_epi64(v,z);
V t=load(tw + i);
w={_mm256_permutevar8x32_epi32(t,_mm256_setr_epi32(0,0,4,4,2,2,6,6)),
_mm256_permutevar8x32_epi32(t,_mm256_setr_epi32(1,1,5,5,3,3,7,7))};
}
if constexpr(H == 1)
{
x=cross<0x88>(v,z);
y=cross<0xdd>(v,z);
V a1=load(tw + i),b=load(tw + i + 4);
w={cross<0x88>(a1,b),cross<0xdd>(a1,b)};
}
butterfly<Inverse,false,(H != 1)>(x,y,w);
if constexpr(H == 4)
{
put(a,_mm256_permute2x128_si256(x,y,0x20));
put(a + 8,_mm256_permute2x128_si256(x,y,0x31));
}
if constexpr(H == 2)
{
put(a,_mm256_unpacklo_epi64(x,y));
put(a + 8,_mm256_unpackhi_epi64(x,y));
}
if constexpr(H == 1)
{
put(a,_mm256_unpacklo_epi32(x,y));
put(a + 8,_mm256_unpackhi_epi32(x,y));
}
}
}
template <bool Inverse,bool Lazy>
[[gnu::target("avx2")]]
static void full(Word *a,std::size_t k,std::size_t h,const Twiddle *tw)
{
if(tw->w == 1 && h >= 64)
{
for(std::size_t j=0;j < h;j += 8)
{
V x=load(a + j),y=load(a + j + h);
if constexpr(!Inverse)
{
x=red(x);
y=red(y);
}
put(a + j,Lazy ? plus(x,y): add(x,y));
put(a + j + h,Lazy ? plus(minus(x,y),fill(2 * p)): sub(x,y));
}
--k;
a += 2 * h;
++tw;
}
for(std::size_t i=0;i < k;++i,a += 2 * h)
{
const Ratio w=pack(tw[i]);
for(std::size_t j=0;j < h;j += 8)
{
V x=load(a + j),y=load(a + h + j);
butterfly<Inverse,Lazy>(x,y,w);
put(a + j,x);
put(a + h + j,y);
}
}
}
#endif
static void scale(Word *data,std::size_t len,Word by)
{
const Twiddle s(by);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(len >= 8 && vectorized())
{
return scale8(data,len,s);
}
#endif
for(std::size_t i=0;i < len;++i)
{
data[i]=times(data[i],s);
}
}
template <bool Inverse>
static void step(Word *values,std::size_t k,std::size_t h,const Twiddle *factors,
[[maybe_unused]] bool last=true)
{
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(k * h >= 8 && vectorized())
{
return step8<Inverse>(values,k,h,factors,last);
}
#endif
for(std::size_t i=0;i < k;++i)
{
auto a=values + 2 * i * h;
const auto w=factors[i];
for(std::size_t j=0;j < h;++j)
{
const Word x=a[j],y=a[h + j];
if constexpr(Inverse)
{
a[j]=add(x,y);
a[h + j]=times(x + 2 * p - y,w);
}
else
{
const Word t=times(y,w);
a[j]=add(x,t);
a[h + j]=sub(x,t);
}
}
}
}
void forward(Word *a,std::size_t m,std::size_t d,bool odd=false)const
{
for(std::size_t k=1,h=m * d / 2;k < m;k *= 2,h /= 2)
{
step<false>(a,k,h,roots.data()+(odd ? k : 0),2 * k == m);
}
}
void backward(Word *a,std::size_t m,std::size_t d)const
{
for(std::size_t k=m / 2,h=d;k;k /= 2,h *= 2)
{
step<true>(a,k,h,inv.data());
}
scale(a,m * d,invlength(m));
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
[[gnu::target("avx2")]]
static void shift8(Word *a,std::size_t h,Twiddle s,Twiddle t)
{
const Ratio r=pack(s),u=pack(t);
for(std::size_t i=0;i < h;i += 8)
{
const V x=load(a + i),y=load(a + h + i);
const V p0=times(plus(x,y),r),p1=times(plus(minus(x,y),fill(2 * p)),u);
put(a + i,add(p0,p1));
put(a + h + i,sub(p0,p1));
}
}
#endif
void shift_axis(Word *a,std::size_t q,std::size_t d,bool backwards=false)const
{
if(q == 1)
{
return;
}
for(std::size_t k=q / 2,h=d;k > 1;k /= 2,h *= 2)
{
step<true>(a,k,h,inv.data()+(backwards ? k : 0));
}
const auto h=q * d / 2;
const Twiddle s(invlength(q)),t(mul(s.w,backwards ? inv[1].w : roots[1].w));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(h >= 8 && vectorized())
{
shift8(a,h,s,t);
}
else
#endif
for(std::size_t i=0;i < h;++i)
{
const Word x=a[i],y=a[h + i];
const auto p0=times(x + y,s),p1=times(x + 2 * p - y,t);
a[i]=add(p0,p1);
a[h + i]=sub(p0,p1);
}
for(std::size_t k=2,w=q * d / 4;k < q;k *= 2,w /= 2)
{
step<false>(a,k,w,roots.data()+(backwards ? 0 : k),2 * k == q);
}
}
void extend(Buffer a,std::size_t q,std::size_t d,bool monic)
{
const auto len=q * d;
Word *t=a.data()+ len;
std::copy_n(a.data(),len,t);
shift_axis(t,q,d);
if(monic)
{
for(std::size_t i=0;i < len;i += d)
{
t[i]=p - 1;
}
}
}
void upper(std::span<Word> c,std::size_t q,std::size_t d,bool monic)
{
const auto len=q * d;
shift_axis(c.data()+ len,q,d,true);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
upper8(c.data(),len);
}
else
#endif
for(std::size_t i=0;i < len;++i)
{
c[i]=mul(sub(c[i],c[len + i]),(p + 1)/ 2);
}
if(monic)
{
for(std::size_t i=0;i < len;i += d)
{
c[i]=1;
}
}
}
void x_forward(const Word *src,Word *a,std::size_t d,std::size_t stride)const
{
const auto h=(d / 4)* stride;
const Twiddle w=roots[1];
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(h >= 8 && vectorized())
{
forward_head8(src,a,h,w);
}
else
#endif
for(std::size_t i=0;i < h;++i)
{
Word x=src[i],y=src[i + h],t=times(y,w);
a[i]=add(x,y);
a[i + h]=sub(x,y);
a[i + h * 2]=add(x,t);
a[i + h * 3]=sub(x,t);
}
for(std::size_t k=4;k < d;k *= 2)
{
step<false>(a,k,h * 2 / k,roots.data(),2 * k == d);
}
}
void x_backward(Word *a,Word *dst,std::size_t d,std::size_t stride)const
{
const std::size_t h=d * stride;
for(std::size_t k=d / 2;k > 1;k /= 2)
{
step<true>(a,k,h /(2 * k),inv.data());
}
Twiddle w(mul(kRadix,invlength(d)));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
return backward_tail8(a,dst,h,w);
}
#endif
for(std::size_t j=0;j < h / 2;++j)
{
dst[j]=times(a[j] + a[j + h / 2],w);
}
}
static constexpr Word kRadix=(std::uint64_t{1}<< 32)% p;
static constexpr Word kInverse=2 - p;
static_assert(kInverse * p == 1);
static Word product(Word a,Word b)
{
const auto t=std::uint64_t(a)* b;
return Word((t >> 32)+ p -((std::uint64_t(Word(t)* kInverse)* p)>> 32));
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
[[gnu::target("avx2")]]
static V product(V x,V y)
{
const auto x0=_mm256_mul_epu32(x,y);
const auto x1=_mm256_mul_epu32(_mm256_srli_epi64(x,32),_mm256_srli_epi64(y,32));
const auto q0=_mm256_mul_epu32(x0,fill(kInverse));
const auto q1=_mm256_mul_epu32(x1,fill(kInverse));
const auto a=minus(x0,_mm256_mul_epu32(q0,fill(p)));
const auto b=minus(x1,_mm256_mul_epu32(q1,fill(p)));
return plus(fill(p),_mm256_blend_epi32(_mm256_srli_epi64(a,32),b,0xaa));
}
[[gnu::target("avx2")]]
static V reorder(V a)
{
return _mm256_permute4x64_epi64(a,0xd8);
}
template <bool Project>
[[gnu::target("avx2")]]
void square8(Word *v,Word *w,const Word *t,std::size_t d)const
{
for(std::size_t j=0;j < d;j += 8)
{
const auto a=load(t + 2 * j),b=load(t + 2 * j + 8);
const auto x=cross<0x88>(a,b),y=cross<0xdd>(a,b);
if constexpr(Project)
{
const V u=load(w + 2 * j),z=load(w + 2 * j + 8);
put(w + j,reorder(sub(product(cross<0xdd>(u,z),x),product(cross<0x88>(u,z),y))));
}
const auto s=load(roots.data()+ j / 2);
const Ratio m={_mm256_permutevar8x32_epi32(s,_mm256_setr_epi32(0,0,4,4,2,2,6,6)),
_mm256_permutevar8x32_epi32(s,_mm256_setr_epi32(1,1,5,5,3,3,7,7))};
const auto e=product(x,x),o=times(product(y,y),m);
const auto pos=_mm256_blend_epi32(minus(fill(2 * p),o),o,0xaa);
put(v + j,reorder(add(e,pos)));
}
}
[[gnu::target("avx2")]]
static void add_scaled(Word *dst,const Word *src,std::size_t count,Twiddle w)
{
const auto a=pack(w);
std::size_t j=0;
for(;j + 8 <= count;j += 8)
{
put(dst + j,add(load(dst + j),times(load(src + j),a)));
}
for(;j < count;++j)
{
dst[j]=add(dst[j],times(src[j],w));
}
}
[[gnu::target("avx2")]]
static void scale8(Word *data,std::size_t len,Twiddle s)
{
const Ratio v=pack(s);
for(std::size_t i=0;i < len;i += 8)
{
put(data + i,times(load(data + i),v));
}
}
template <bool Inverse>
[[gnu::target("avx2")]]
static void step8(Word *values,std::size_t k,std::size_t h,const Twiddle *factors,bool last)
{
if(h >= 8)
{
if(!Inverse && !last)
{
return full<false,true>(values,k,h,factors);
}
return full<Inverse,false>(values,k,h,factors);
}
if(h == 4)
{
return narrow<Inverse,4>(values,k,factors);
}
if(h == 2)
{
return narrow<Inverse,2>(values,k,factors);
}
return narrow<Inverse,1>(values,k,factors);
}
[[gnu::target("avx2")]]
static void upper8(Word *c,std::size_t len)
{
for(std::size_t i=0;i < len;i += 8)
{
auto a=sub(load(c + i),load(c + i + len));
auto t=_mm256_srli_epi32(
plus(a,_mm256_and_si256(_mm256_srai_epi32(_mm256_slli_epi32(a,31),31),fill(p))),1);
put(c + i,_mm256_min_epu32(t,minus(t,fill(p))));
}
}
[[gnu::target("avx2")]]
static void forward_head8(const Word *src,Word *a,std::size_t h,Twiddle w)
{
const auto tw=pack(w);
for(std::size_t i=0;i < h;i += 8)
{
V x=load(src + i),y=load(src + i + h),t=times(y,tw);
put(a + i,plus(x,y));
put(a + i + h,plus(minus(x,y),fill(2 * p)));
put(a + i + h * 2,plus(x,t));
put(a + i + h * 3,plus(minus(x,t),fill(2 * p)));
}
}
[[gnu::target("avx2")]]
static void backward_tail8(const Word *a,Word *dst,std::size_t h,Twiddle w)
{
auto s=pack(w);
for(std::size_t j=0;j < h / 2;j += 8)
{
put(dst + j,times(plus(load(a + j),load(a + j + h / 2)),s));
}
}
[[gnu::target("avx2")]]
static void multiply8(Word *a,const Word *b,const Word *c,std::size_t m)
{
for(std::size_t i=0;i < m;i += 8)
{
put(a + i,product(load(b + i),load(c + i)));
}
}
[[gnu::target("avx2")]]
void restore8(Word *v,const Word *t,std::size_t d)
{
for(std::size_t j=d;j > 0;)
{
j -= 8;
V y=reorder(load(v + j));
const auto a=_mm256_unpacklo_epi32(y,y),b=_mm256_unpackhi_epi32(y,y);
const auto u=product(a,load(t + 2 * j)),z=product(b,load(t + 2 * j + 8));
put(v + 2 * j,_mm256_blend_epi32(u,minus(fill(2 * p),u),0xaa));
put(v + 2 * j + 8,_mm256_blend_epi32(z,minus(fill(2 * p),z),0xaa));
}
}
#endif
template <bool Project>
void squares(Word *v,Word *w,const Word *t,std::size_t d)
{
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
return square8<Project>(v,w,t,d);
}
#endif
for(std::size_t j=0;j < d;++j)
{
const auto x=t[2 * j],y=t[2 * j + 1];
if constexpr(Project)
{
w[j]=sub(product(w[2 * j + 1],x),product(w[2 * j],y));
}
v[j]=sub(product(x,x),
times(product(y,y),Twiddle((j & 1)? p - roots[j / 2].w : roots[j / 2].w)));
}
}
template <std::size_t D,bool Project>
void bottom(Buffer a,Buffer numer,std::size_t len)
{
if constexpr(!Project)
{
save(len);
std::copy_n(a.data(),len,saved.back().values);
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if constexpr(D == 4 ||(Project && D == 2))
{
if(len >= 64 && vectorized())
{
return bottom8<D,Project>(a.data(),numer.data(),len);
}
}
#endif
if constexpr(Project)
{
const Twiddle unit(kRadix);
for(std::size_t i=0;i < len;i += D)
{
Word row[D / 2];
for(std::size_t k=0;k < D / 2;++k)
{
const std::size_t m=2 * k + 1;
Word v=0;
for(std::size_t j=0;j <= m;j += 2)
{
v=add(v,sub(product(numer[i + m - j],a[i + j]),
product(numer[i + m - j - 1],a[i + j + 1])));
}
row[k]=times(v,unit);
}
std::copy_n(row,D / 2,numer.data()+ i / 2);
}
}
if constexpr(D > 2)
{
const Twiddle unit(kRadix);
for(std::size_t i=0;i < len;i += D)
{
Word row[D / 2];
for(std::size_t k=1;k < D / 2;++k)
{
Word t=0;
for(std::size_t j=0;j < k;++j)
{
Word q=product(a[i + j],a[i + 2 * k - j]);
t=(j & 1)? sub(t,q): add(t,q);
}
Word q=product(a[i + k],a[i + k]);
row[k]=times((k & 1)? sub(add(t,t),q): add(add(t,t),q),unit);
}
row[0]=1;
std::copy_n(row,D / 2,a.data()+ i / 2);
}
}
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
template <int D,int Segment>
[[gnu::target("avx2")]]
static V bottom_block(const Word *a,V inputs)
{
V s=fill(0);
#pragma GCC unroll 4
for(int j=0;j < D / 2;++j)
{
auto lane=[=](int i)
{
return Segment * 4 +(i / D)*(D / 2)+ j;
};
V k=_mm256_setr_epi32(lane(0),lane(1),lane(2),lane(3),lane(4),lane(5),lane(6),lane(7));
V q=load(a);
const auto pick=[=](int i)
{
return i % D >= 2 * j ? i - 2 * j : -1;
};
if(j)
{
const V index =
_mm256_setr_epi32(pick(0),pick(1),pick(2),pick(3),pick(4),pick(5),pick(6),pick(7));
q=_mm256_andnot_si256(_mm256_srai_epi32(index,31),_mm256_permutevar8x32_epi32(q,index));
}
V p0=product(_mm256_permutevar8x32_epi32(inputs,k),q);
s=j ? add(s,p0): p0;
}
return _mm256_blend_epi32(s,sub(fill(0),s),0xaa);
}
template <int D>
[[gnu::target("avx2")]]
static void bottom_up(Word *a,Word *c,std::size_t len)
{
const auto by=pack(Twiddle(kRadix));
for(std::size_t i=len;i > 0;)
{
i -= 16;
const auto z=times(load(c + i / 2),by);
put(c + i,bottom_block<D,0>(a + i,z));
put(c + i + 8,bottom_block<D,1>(a + i + 8,z));
}
}
#endif
template <std::size_t D>
void bottom_reverse(Buffer c)const
{
const auto &a=saved.back().values;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(saved.back().length >= 16 && vectorized())
{
return bottom_up<D>(a,c.data(),saved.back().length);
}
#endif
const Twiddle unit(kRadix);
for(std::size_t i=saved.back().length;i > 0;)
{
i -= D;
for(std::size_t k=D;k > 0;)
{
--k;
Word x=0;
for(std::size_t j=0;j <= k / 2;++j)
{
x=add(x,product(a[i + k - j * 2],c[i / 2 + j]));
}
c[i + k]=times((k & 1)? sub(0,x): x,unit);
}
}
}
void restore(Word *v,const Word *t,std::size_t d)
{
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
return restore8(v,t,d);
}
#endif
for(std::size_t j=d;j > 0;)
{
--j;
const auto x=v[j];
v[2 * j]=product(x,t[2 * j]);
v[2 * j + 1]=sub(0,product(x,t[2 * j + 1]));
}
}
template <bool Project>
void first_level(Buffer a,Buffer numer,Coefs g,Buffer v,Buffer w)
{
if constexpr(!Project)
{
save(2 * n);
}
auto t=Project ? v.data(): saved.back().values;
x_forward(a.data(),t,n,2);
if constexpr(Project)
{
x_forward(numer.data(),w.data(),n,2);
}
squares<Project>(a.data(),w.data(),t,n);
x_backward(a.data(),a.data(),n,1);
a[n / 2]=a[0];
for(std::size_t j=1;j < n / 2;++j)
{
Word x=2 * j < g.size()? g[j * 2] : 0;
x=add(x,x);
a[n / 2 + j]=add(a[j],add(x,x));
}
if constexpr(Project)
{
x_backward(w.data(),w.data(),n,1);
for(std::size_t j=0;j < n / 2;++j)
{
numer[j]=numer[2 * j + 1];
}
for(std::size_t j=0;j < n / 2;++j)
{
numer[n / 2 + j]=sub(w[j],add(numer[j],numer[j]));
numer[j]=w[j];
}
}
}
void final_level(Buffer c,Word *v)
{
const auto t=saved.back().values;
upper(c,1,n / 2,false);
x_forward(c.data(),v,n,1);
restore(v,t,n);
x_backward(v,v,n,2);
for(std::size_t i=0;i < n / 2;++i)
{
c[i * 2]=normalize(add(v[i * 2],c[n / 2 + i]));
c[i * 2 + 1]=normalize(v[i * 2 + 1]);
}
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
template <std::size_t rows=8>
[[gnu::target("avx2")]]
static void tile(const Word *a,std::size_t h,Word *b,std::size_t w)
{
static_assert(rows == 4 || rows == 8);
V z[rows],y[rows];
for(std::size_t i=0;i < rows;i += 2)
{
auto x=load(a + i * h),t=load(a +(i + 1)* h);
y[i]=_mm256_unpacklo_epi32(x,t);
y[i + 1]=_mm256_unpackhi_epi32(x,t);
}
for(std::size_t i=0;i < rows;i += 4)
{
z[i]=_mm256_unpacklo_epi64(y[i],y[i + 2]);
z[i + 1]=_mm256_unpackhi_epi64(y[i],y[i + 2]);
z[i + 2]=_mm256_unpacklo_epi64(y[i + 1],y[i + 3]);
z[i + 3]=_mm256_unpackhi_epi64(y[i + 1],y[i + 3]);
}
if constexpr(rows == 4)
{
for(std::size_t i=0;i < 4;i += 2)
{
put(b + w * i,_mm256_permute2x128_si256(z[i],z[i + 1],0x20));
put(b + w *(i + 4),_mm256_permute2x128_si256(z[i],z[i + 1],0x31));
}
}
else
{
for(std::size_t i=0;i < 4;++i)
{
put(b + w * i,_mm256_permute2x128_si256(z[i],z[i + 4],0x20));
put(b + w *(i + 4),_mm256_permute2x128_si256(z[i],z[i + 4],0x31));
}
}
}
template <std::size_t D,bool Project>
[[gnu::target("avx2")]]
static void bottom8(Word *a,Word *b,std::size_t len)
{
const auto unit=pack(Twiddle(kRadix));
for(std::size_t i=0;i < len;i += 64)
{
alignas(64)Word x[64],y[64],q[32],r[32];
tile(a + i,8,x,8);
if constexpr(Project)
{
tile(b + i,8,y,8);
}
for(std::size_t h=0;h < 8;h += D)
{
const auto *u=x + 8 * h,*v=y + 8 * h;
for(std::size_t k=0;k < D / 2;++k)
{
V t=fill(0);
if constexpr(Project)
{
for(std::size_t j=0;j <= 2 * k;j += 2)
{
t=add(t,sub(product(load(v + 8 *(2 * k + 1 - j)),load(u + 8 * j)),
product(load(v + 8 *(2 * k - j)),load(u + 8 *(j + 1)))));
}
put(r + 4 * h + 8 * k,times(t,unit));
}
}
if constexpr(D == 4)
{
const auto a1=load(u + 8);
const auto t=product(load(u),load(u + 16));
put(q + 4 * h,fill(1));
put(q + 4 * h + 8,times(sub(add(t,t),product(a1,a1)),unit));
}
}
if constexpr(Project)
{
tile<4>(r,8,b + i / 2,4);
}
if constexpr(D == 4)
{
tile<4>(q,8,a + i / 2,4);
}
}
}
static constexpr std::size_t kTileD=512;
[[gnu::target("avx2")]]
static V tighten(V x)
{
return _mm256_min_epu32(x,minus(x,fill(p)));
}
[[gnu::target("avx2")]]
static V center(V x)
{
return minus(tighten(plus(x,fill(p / 2))),fill(p / 2));
}
[[gnu::target("avx2")]]
static V finish_dot(V even,V odd)
{
const V q0=_mm256_mul_epu32(even,fill(kInverse)),q1=_mm256_mul_epu32(odd,fill(kInverse));
const V q=_mm256_blend_epi32(_mm256_srli_epi64(_mm256_mul_epu32(q0,fill(p)),32),
_mm256_mul_epu32(q1,fill(p)),0xaa);
const V top=_mm256_blend_epi32(_mm256_srli_epi64(even,32),odd,0xaa);
return sub(red(plus(top,fill(2 * p))),q);
}
[[gnu::target("avx2")]]
static void from_four(const Word *a,Word *b)
{
const auto s=load(a),t=load(a + 8),u=load(a + 16),v=load(a + 24);
const auto x=_mm256_permute2x128_si256(s,u,0x20),y=_mm256_permute2x128_si256(s,u,0x31);
const auto p1=_mm256_permute2x128_si256(t,v,0x20),q=_mm256_permute2x128_si256(t,v,0x31);
const auto lo=_mm256_unpacklo_epi32(x,y),hi=_mm256_unpackhi_epi32(x,y);
const auto low=_mm256_unpacklo_epi32(p1,q),high=_mm256_unpackhi_epi32(p1,q);
put(b,_mm256_unpacklo_epi64(lo,low));
put(b + 8,_mm256_unpackhi_epi64(lo,low));
put(b + 16,_mm256_unpacklo_epi64(hi,high));
put(b + 24,_mm256_unpackhi_epi64(hi,high));
}
template <std::size_t D,bool Up,bool Diagonal=false>
[[gnu::target("avx2")]]
static void direct_tile(Word *a,std::size_t len,Word *t)
{
static_assert(D == 8 || D == 16 || D == 32 || D == 64);
alignas(64)Word x[8 * D],r[8 * D];
const auto by=pack(Twiddle(kRadix));
for(std::size_t it=0;it < len;it += 8 * D)
{
const auto i=Up ? len - 8 * D - it : it;
constexpr auto stride=D >> static_cast<unsigned>(Up);
auto s=Diagonal ? r + 4 * D : t + i;
if constexpr(stride == 4)
{
from_four(a + i / 2,x);
}
else
{
for(std::size_t j=0;j < stride;j += 8)
{
tile(a +(Up ? i / 2 : i)+ j,stride,x + 8 * j,8);
}
}
for(std::size_t j=0;j < stride;++j)
{
const auto u=tighten(load(x + 8 * j));
if constexpr(Up)
{
put(x + 8 * j,center(u));
}
else
{
if(!Diagonal || j < D / 2)
{
auto z=center(tighten(times(u,by)));
put(s + 8 * j,(j & 1)? minus(fill(0),z): z);
}
put(x + 8 * j,center(tighten(plus(u,u))));
if(j < D / 2)
{
put(r + 8 * j,center(u));
}
}
}
std::size_t start=0;
if constexpr(!Up && !Diagonal)
{
put(r,fill(1));
start=1;
}
for(std::size_t k=start;k <(Up ? D : D / 2);++k)
{
const auto stop=Up ? k / 2 : k;
const auto a0=Up ? load(x + 8 * stop): load(r + 8 * k);
const auto a1=load(s + 8 *(Up ? k % 2 : k));
V even=_mm256_mul_epi32(a0,a1),
odd=_mm256_mul_epi32(_mm256_srli_epi64(a0,32),_mm256_srli_epi64(a1,32));
for(std::size_t j=0;j < stop;++j)
{
const auto u=load(x + 8 *(Up ? j : 2 * k - j));
const auto v=load(s + 8 *(Up ? k - 2 * j : j));
even=_mm256_add_epi64(even,_mm256_mul_epi32(u,v));
odd=_mm256_add_epi64(
odd,_mm256_mul_epi32(_mm256_srli_epi64(u,32),_mm256_srli_epi64(v,32)));
}
auto value=finish_dot(even,odd);
if constexpr(Diagonal)
{
const auto y=red(plus(load(x + 8 *(2 * k + 1)),fill(2 * p)));
value=i < len / 2 ? add(value,y): sub(value,y);
}
put(r + 8 * k,value);
}
constexpr auto dst=D >> static_cast<unsigned>(!Up);
if constexpr(dst == 4)
{
tile<4>(r,8,a + i / 2,4);
}
else
{
for(std::size_t j=0;j < dst;j += 8)
{
tile(r + j * 8,8,a +(Up ? i : i / 2)+ j,dst);
}
}
}
}
template <std::size_t D>
[[gnu::target("avx2")]]
static void direct_project(Word *a,Word *numer,std::size_t len,Word *t)
{
direct_tile<D,false>(a,len,t);
alignas(64)Word x[D * 8],r[D * 4];
for(std::size_t i=0;i < len;i += 8 * D)
{
for(std::size_t j=0;j < D;j += 8)
{
tile(numer + i + j,D,x + 8 * j,8);
}
for(std::size_t j=0;j < D;++j)
{
put(x + 8 * j,center(tighten(load(x + 8 * j))));
}
for(std::size_t k=0;k < D / 2;++k)
{
V sum=fill(0);
for(std::size_t b=0;b <= 2 * k + 1;b += 32)
{
V even=fill(0),odd=fill(0);
for(std::size_t j=b;j < std::min<std::size_t>(b + 32,2 * k + 2);++j)
{
const auto u=load(x + 8 *(2 * k + 1 - j));
const auto v=load(t + i + 8 * j);
even=_mm256_add_epi64(even,_mm256_mul_epi32(u,v));
odd=_mm256_add_epi64(
odd,_mm256_mul_epi32(_mm256_srli_epi64(u,32),_mm256_srli_epi64(v,32)));
}
sum=add(sum,finish_dot(even,odd));
}
put(r + 8 * k,sum);
}
if constexpr(D == 8)
{
tile<4>(r,8,numer + i / 2,4);
}
else
{
for(std::size_t j=0;j < D / 2;j += 8)
{
tile(r + 8 * j,8,numer + i / 2 + j,D / 2);
}
}
}
}
template <bool Up,bool Diagonal=false>
void direct_layer(std::size_t d,Word *a)
{
auto *t=Diagonal ? nullptr : saved.back().values;
const auto len=Diagonal ? 2 * n : saved.back().length;
if(d == 8)
{
return direct_tile<8,Up,Diagonal>(a,len,t);
}
if(d == 16)
{
return direct_tile<16,Up,Diagonal>(a,len,t);
}
if(d == 32)
{
return direct_tile<32,Up,Diagonal>(a,len,t);
}
direct_tile<64,Up,Diagonal>(a,len,t);
}
[[gnu::target("avx2")]]
static V product_sum(V x,V y,V u,V v)
{
const auto x0=_mm256_add_epi64(_mm256_mul_epu32(x,y),_mm256_mul_epu32(u,v));
const auto x1 =
_mm256_add_epi64(_mm256_mul_epu32(_mm256_srli_epi64(x,32),_mm256_srli_epi64(y,32)),
_mm256_mul_epu32(_mm256_srli_epi64(u,32),_mm256_srli_epi64(v,32)));
const auto q0=_mm256_mul_epu32(x0,fill(kInverse));
const auto q1=_mm256_mul_epu32(x1,fill(kInverse));
const auto a=minus(x0,_mm256_mul_epu32(q0,fill(p)));
const auto b=minus(x1,_mm256_mul_epu32(q1,fill(p)));
return red(plus(fill(p),_mm256_blend_epi32(_mm256_srli_epi64(a,32),b,0xaa)));
}
[[gnu::target("avx2")]]
void tile_merge(Word *a,std::size_t m,Word *dst)const
{
for(std::size_t k=m / 2,h=16;k > 1;k /= 2,h *= 2)
{
full<true,false>(a,k,h,inv.data());
}
const auto scale=pack(Twiddle(mul(kRadix,invlength(m))));
for(std::size_t j=0;j < 4 * m;j += 8)
{
const auto x=load(a + 2 * j),y=load(a + 2 * j + 8 * m),
z=add(load(a + 2 * j + 8),load(a + 2 * j + 8 * m + 8));
put(dst + j,times(add(x,y),scale));
put(dst + j + 4 * m,times(add(sub(x,y),z),scale));
}
}
template <bool Up>
[[gnu::target("avx2")]]
void pair_tile(Word *a,std::size_t d)
{
alignas(64)Word work[8 * kTileD]{},temp[16 * kTileD];
const auto src=Up ? d / 2 : d,dst=Up ? d : d / 2,len=saved.back().length / 2;
for(std::size_t it=0;it < len;it += 8 * d)
{
const auto i=Up ? len - 8 * d - it : it;
auto t=saved.back().values + 2 * i;
const auto v=a +(Up ? i / 2 : i);
for(std::size_t j=0;j < src / 2;j += 8)
{
tile(v + j,src,work + j * 16,16);
tile(v + src / 2 + j,src,work + j * 16 + 8,16);
}
x_forward(work,Up ? temp : t,src,16);
if constexpr(!Up)
{
for(std::size_t j=0;j < 8 * d;j += 16)
{
const auto x=load(t + 2 * j),y=load(t + 2 * j + 16);
const auto u=load(t + 2 * j + 8),v1=load(t + 2 * j + 24);
put(temp + j,product(x,y));
put(temp + j + 8,product_sum(x,v1,y,u));
}
}
else
{
for(std::size_t j=8 * d;j > 0;)
{
j -= 16;
const auto x=load(temp + j),y=load(temp + j + 8);
for(std::size_t r=0;r < 32;r += 16)
{
const auto h=2 * j + r;
const auto u=load(t +(h ^ 16)),v1=load(t +(h ^ 16)+ 8);
put(temp + h,product(x,u));
put(temp + h + 8,product_sum(x,v1,y,u));
}
}
}
tile_merge(temp,dst,work);
for(std::size_t j=0;j < dst;j += 8)
{
tile(work + j * 8,8,a +(Up ? i : i / 2)+ j,dst);
}
}
}
[[gnu::target("avx2")]]
void tile_project(Word *a,std::size_t len,std::size_t d,Word *aux)
{
alignas(64)Word work[8 * kTileD]{},temp[16 * kTileD],z[8 * kTileD],u[16 * kTileD];
for(std::size_t i=0;i < len;i += 8 * d)
{
for(std::size_t j=0;j < d;j += 8)
{
tile(a + i + j,d,work + j * 8,8);
}
Word *t=temp;
x_forward(work,t,d,16);
for(std::size_t j=0;j < d;j += 8)
{
tile(aux + i + j,d,work + j * 8,8);
}
x_forward(work,u,d,16);
for(std::size_t j=0;j < d;j += 2)
{
const auto m=pack(roots[j / 2]);
const auto x=load(t + 16 * j),y=load(t + 16 * j + 8);
const auto r=load(t + 16 * j + 16),s=load(t + 16 * j + 24);
put(z + 8 * j,sub(product(x,x),times(product(y,y),m)));
put(z + 8 * j + 8,add(product(r,r),times(product(s,s),m)));
put(u + 8 * j,sub(product(load(u + 16 * j + 8),x),product(load(u + 16 * j),y)));
put(u + 8 * j + 8,sub(product(load(u + 16 * j + 24),r),product(load(u + 16 * j + 16),s)));
}
x_backward(z,z,d,8);
for(std::size_t j=0;j < d / 2;j += 8)
{
tile(z + j * 8,8,a + i / 2 + j,d / 2);
}
x_backward(u,u,d,8);
for(std::size_t j=0;j < d / 2;j += 8)
{
tile(u + j * 8,8,aux + i / 2 + j,d / 2);
}
}
}
#endif
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
[[gnu::target("avx2")]]
static void half_restore8(Word *a,const Word *t,std::size_t d)
{
for(std::size_t j=d / 2;j;)
{
j -= 8;
const auto x=reorder(load(a + j)),y=reorder(load(a + d + j));
for(std::size_t k=0;k < 2;++k)
{
const auto h=2 * j + k * 8;
const auto f=k ? _mm256_unpackhi_epi32(x,x): _mm256_unpacklo_epi32(x,x);
const auto g=k ? _mm256_unpackhi_epi32(y,y): _mm256_unpacklo_epi32(y,y);
const auto u=_mm256_shuffle_epi32(load(t + h),0xb1);
const auto v=_mm256_shuffle_epi32(load(t + d + h),0xb1);
put(a + h,product(f,u));
put(a + d + h,add(product(f,v),product(g,u)));
}
}
}
#endif
void half_restore(Word *a,const Word *src,const Word *t,std::size_t d)const
{
x_forward(src,a,d / 2,1);
x_forward(src + d / 4,a + d,d / 2,1);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
return half_restore8(a,t,d);
}
#endif
for(std::size_t j=d / 2;j;)
{
--j;
auto x=a[j],y=a[d + j];
for(std::size_t k=0;k < 2;++k)
{
const auto h=2 * j + k,r=h ^ std::size_t(1);
a[h]=product(x,t[r]);
a[d + h]=add(product(x,t[d + r]),product(y,t[r]));
}
}
}
void split_forward(const Word *src,Word *t,std::size_t d)const
{
x_forward(src,t,d,1);
x_forward(src + d / 2,t + d,d,1);
}
void wide_forward(const Word *a,Word *v,Word *odd,std::size_t d,std::size_t q)const
{
for(std::size_t i=0;i < n;i += d)
{
split_forward(a + i,v + 2 * i,d);
}
std::copy_n(v,2 * n,odd);
shift_axis(odd,q,2 * d);
}
template <bool Project>
void wide_layer(Buffer &a,Buffer &numer,Buffer &v,Buffer &w,std::size_t d,std::size_t q)
{
if constexpr(!Project)
{
save(4 * n);
}
auto *t=Project ? v.data(): saved.back().values;
auto *odd=Project ? a.data(): t + 2 * n;
wide_forward(a.data(),t,odd,d,q);
if constexpr(Project)
{
wide_forward(numer.data(),w.data(),numer.data(),d,q);
}
for(std::size_t i=0;i < 2 * n;i += 2 * d)
{
for(std::size_t j=0;j < d;++j)
{
odd[i + j]=sub(odd[i + j],2);
}
}
for(std::size_t i=0;i < 2 * n;i += d)
{
auto *den=i < n ? t + 2 * i : odd + 2 *(i - n);
if constexpr(Project)
{
auto *num=i < n ? w.data()+ 2 * i : numer.data()+ 2 *(i - n);
split_square<false,true>(den,den + d,d / 2,false,den,den + d,den,num);
if(i)
{
std::copy_n(den,d / 2,t + i / 2);
std::copy_n(num,d / 2,w.data()+ i / 2);
}
}
else
{
split_square<false>(den,den + d,d / 2,false,a.data()+ i,a.data()+ i + d / 2,
a.data()+ i / 2);
}
}
if constexpr(Project)
{
std::swap(a,v);
std::swap(numer,w);
}
}
void wide_reverse(Buffer c,Word *temp,std::size_t d,std::size_t q)
{
const auto t=saved.back().values;
for(std::size_t i=0;i < 2 * n;i += d)
{
half_restore(temp + 2 * i,c.data()+ i / 2,t + 2 * i,d);
}
upper({temp,4 * n},q,2 * d,false);
for(std::size_t i=0;i < n;i += d)
{
split_end(temp + 2 * i,temp + 2 * i + d,d,c.data()+ i);
}
}
static bool wide(std::size_t d,std::size_t q)
{
return d >= 256 && d > 2 * q;
}
void finish_last(Buffer c)const
{
const std::size_t q=n / 2;
std::copy_n(c.data(),q,c.data()+ n);
forward(c.data()+ n,q,1);
forward(c.data(),n,1);
const Word *z=saved.back().values;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
multiply8(c.data(),c.data(),z,n);
}
else
#endif
for(std::size_t i=0;i < n;++i)
{
c[i]=product(c[i],z[i]);
}
shift_axis(c.data()+ q,q,1,true);
const Twiddle half(mul(kRadix,(p + 1)/ 2));
for(std::size_t i=0;i < q;++i)
{
c[i]=times(sub(c[i + q],c[i]),half);
}
for(std::size_t j=q;j > 0;)
{
--j;
c[2 * j + 1]=c[j];
c[2 * j]=c[n + j];
}
}
template <bool Project>
void reduce(Coefs g,Buffer &numer,std::size_t columns,bool trim)
{
Buffer a{storage.get(),2 * n},v,w;
if constexpr(Project)
{
v={storage.get()+ 4 * n,2 * n};
w={storage.get()+ 6 * n,2 * n};
}
std::fill(a.data()+ std::min(n,g.size()),a.data()+ n,0);
a[0]=1;
for(std::size_t i=1;i < std::min(n,g.size());++i)
{
a[i]=sub(0,g[i]);
}
for(std::size_t d=n;d >= 2;d /= 2)
{
const auto q=std::min(n / d,columns);
const bool grow=n / d < columns;
const auto len=q * d *((grow || trim)? 2 : 1);
if(d == n && d >= 16)
{
first_level<Project>(a,numer,g,v,w);
continue;
}
if(grow && wide(d,q))
{
wide_layer<Project>(a,numer,v,w,d,q);
continue;
}
if constexpr(!Project)
{
if(d == 2 && grow)
{
save(n);
Word *z=saved.back().values;
for(std::size_t j=0;j < q;++j)
{
z[q + j]=z[j]=a[2 * j + 1];
}
shift_axis(z + q,q,1);
continue;
}
}
if(grow || trim)
{
extend(a,q,d,true);
if constexpr(Project)
{
extend(numer,q,d,false);
}
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(direct_width(d,len))
{
if constexpr(Project)
{
if(d == 8)
{
direct_project<8>(a.data(),numer.data(),len,v.data());
}
else if(d == 16)
{
direct_project<16>(a.data(),numer.data(),len,v.data());
}
else if(d == 32)
{
direct_project<32>(a.data(),numer.data(),len,v.data());
}
else
{
direct_project<64>(a.data(),numer.data(),len,v.data());
}
}
else
{
save(len);
saved.back().direct=true;
direct_layer<false>(d,a.data());
}
}
else
#endif
if(d == 2)
bottom<2,Project>(a,numer,len);
else if(d == 4)
{
bottom<4,Project>(a,numer,len);
}
else if(d == 8)
{
bottom<8,Project>(a,numer,len);
}
else
{
if constexpr(!Project)
{
save(2 * len);
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(d <= kTileD && len >= 8 * d && vectorized())
{
if constexpr(Project)
{
tile_project(a.data(),len,d,numer.data());
}
else
{
pair_tile<false>(a.data(),d);
}
}
else
#endif
for(std::size_t i=0;i < len;i += d)
{
auto *t=Project ? v.data(): saved.back().values + 2 * i;
split_forward(a.data()+ i,t,d);
if constexpr(Project)
{
split_forward(numer.data()+ i,w.data(),d);
}
split_square<false,Project>(t,t + d,d / 2,false,a.data()+ i,
a.data()+ i + d / 2,a.data()+ i / 2,w.data());
if constexpr(Project)
{
std::copy_n(w.data(),d / 2,numer.data()+ i / 2);
}
}
}
if(trim && !grow)
{
if(d > 2)
{
upper(a,q,d / 2,true);
}
if constexpr(Project)
{
upper(numer,q,d / 2,false);
}
}
}
}
void half_forward(Word *a,const Word *src,std::size_t m)const
{
if(m >= 16)
{
return x_forward(src,a,m,1);
}
for(std::size_t j=0;j < m / 2;++j)
{
a[j]=src[j];
}
std::fill_n(a + m / 2,m / 2,0);
forward(a,m,1);
}
void inverse_product(Row &a,const Row &b,const Row &c,Word *low=nullptr)const
{
const auto m=b.size();
a.resize(m);
inverse_product(a.data(),b.data(),c.data(),m,low);
}
void inverse_product(Word *a,const Word *b,const Word *c,std::size_t m,Word *low)const
{
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(m >= 8 && vectorized())
{
multiply8(a,b,c,m);
}
else
#endif
for(std::size_t i=0;i < m;++i)
{
a[i]=product(b[i],c[i]);
}
if(low && m >= 16)
{
return x_backward(a,low,m,1);
}
for(std::size_t k=m / 2,h=1;k;k /= 2,h *= 2)
{
step<true>(a,k,h,inv.data());
}
scale(a,m,mul(kRadix,invlength(m)));
if(low)
{
for(std::size_t j=0;j < m / 2;++j)
{
low[j]=a[j];
}
}
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
[[gnu::target("avx2")]]
static void derivative8(Word *dst,const Word *src,std::size_t m)
{
auto idx=times(_mm256_setr_epi32(0,1,2,3,4,5,6,7),pack(Twiddle(kRadix)));
const auto step=fill(mul(8,kRadix));
for(std::size_t j=0;j < m;j += 8)
{
put(dst + j,product(load(src + j),idx));
idx=add(idx,step);
}
}
[[gnu::target("avx2")]]
static void residual8(Word *r,const Word *s,const Word *ds,const Word *u,Word t,std::size_t m)
{
const auto by=pack(Twiddle(t));
for(std::size_t j=0;j < m;j += 8)
{
const auto v=times(load(ds + j),by);
put(r + j,product_sum(v,load(u + j),minus(fill(2 * p),load(s + j)),load(r + j)));
}
}
[[gnu::target("avx2")]]
static void integrate8(Word *dst,const Word *recip,std::size_t m)
{
const auto by=pack(Twiddle(kRadix));
for(std::size_t j=0;j < m;j += 8)
{
put(dst + j,times(product(load(dst + j),load(recip + j)),by));
}
}
#endif
static void derivative(Word *dst,const Word *src,std::size_t m)
{
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(m >= 8 && vectorized())
{
return derivative8(dst,src,m);
}
#endif
for(std::size_t j=0;j < m;++j)
{
dst[j]=mul(src[j],j);
}
}
void extend_powers(Word *s,Word *h,Word t,Coefs recip,Word recip0)
{
if(n == 1)
{
return;
}
auto *u=storage.get(),*v=u + n,*r=v + n,*g=r + n;
auto *b=v + n / 2;
b[0]=recip0;
for(std::size_t m=1;m < n;m *= 2)
{
auto *f=2 * m == n ? s : g + 2 * m;
if(2 * m < n)
{
std::copy_n(s,2 * m,f);
}
derivative(g,f,2 * m);
forward(f,2 * m,1);
forward(g,2 * m,1);
half_forward(u,h,2 * m);
half_forward(v,b,2 * m);
auto extend_power=[&](Word *a,const Word *p0,const Word *q0,Word e)
{
derivative(r,a,m);
half_forward(r,r,2 * m);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(m >= 4 && vectorized())
residual8(r,f,g,p0,e,2 * m);
else
#endif
for(std::size_t j=0;j < 2 * m;++j)
r[j]=sub(mul(product(g[j],p0[j]),e),product(f[j],r[j]));
for(std::size_t k=m,stride=1;k;k /= 2,stride *= 2)
step<true>(r,k,stride,inv.data());
scale(r + m,m,mul(kRadix,invlength(2 * m)));
half_forward(r,r + m,2 * m);
inverse_product(r,r,q0,2 * m,r);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(m >= 8 && vectorized())
integrate8(r,recip.data()+ m,m);
else
#endif
for(std::size_t j=0;j < m;++j)
r[j]=mul(r[j],recip[m + j]);
half_forward(r,r,2 * m);
inverse_product(r,r,p0,2 * m,a + m);
};
extend_power(h,u,v,t);
if(2 * m < n)
{
extend_power(b,v,u,p - 1 - t);
}
}
}
public:
Row power_unit(Row s,Word t,Coefs recip,Word recip0=1)
{
if(workspace < 4 * n)
{
allocate_words(4 * n);
}
s.resize(n);
Row h(n);
h[0]=1;
extend_powers(s.data(),h.data(),t,recip,recip0);
return h;
}
explicit CompositionGrid(std::size_t size): n(std::bit_ceil(size))
{
}
Row finish_prefix(Row tail,Coefs f,Coefs g,std::size_t precision,std::size_t r,std::size_t k)
{
allocate_words();
const auto m=n / 2;
Row a(std::max(m,precision - r)),t(n),v(n);
std::copy_n(g.data()+ r,std::min(precision,g.size())- r,a.data());
half_forward(t.data(),a.data(),n);
const bool pairs=k >=(tail.empty()? 5u : 4u);
const auto space=std::max(precision,m +(pairs ? 2 * r : r));
if(tail.empty())
{
tail.resize(space);
std::copy_n(a.data(),m,tail.data()+ r);
scale(tail.data()+ r,m,f[k]);
tail[0]=f[--k];
}
else
{
tail.resize(precision - k * r);
tail.resize(space);
}
auto high=[&](const Row &x,const Row &y,std::size_t width)
{
for(std::size_t i=m;i < width;++i)
{
for(std::size_t j=0;j <= i - m;++j)
{
v[i]=add(v[i],add(mul(x[i - j],y[j]),mul(y[i - j],x[j])));
}
}
};
Row aa,tt;
if(pairs)
{
inverse_product(v,t,t);
if(precision - 2 * r > m)
{
high(a,a,precision - 2 * r);
aa.assign(v.begin(),v.begin()+(precision - 2 * r));
}
tt.resize(n);
half_forward(tt.data(),v.data(),n);
}
while(k)
{
const auto width=precision - k * r;
const bool paired=pairs && k % 2 == 0;
const auto shift=paired ? 2 * r : r;
half_forward(v.data(),tail.data(),n);
if(width <= m)
{
inverse_product(v,v,paired ? tt : t,tail.data()+ shift);
}
else
{
inverse_product(v,v,paired ? tt : t);
high(tail,paired ? aa : a,width);
std::copy_n(v.data(),width,tail.data()+ shift);
}
if(paired)
{
const Twiddle w(f[--k]);
const auto length=width + r;
for(std::size_t j=0;j < r;++j)
{
tail[r + j]=times(a[j],w);
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
add_scaled(tail.data()+ 2 * r,a.data()+ r,width,w);
}
else
#endif
for(std::size_t j=r;j < length;++j)
{
tail[r + j]=add(tail[r + j],times(a[j],w));
}
}
tail[0]=f[--k];
std::fill(tail.begin()+ 1,tail.begin()+ r,0);
}
tail.resize(precision);
for(auto &x : tail)
{
x=normalize(x);
}
return tail;
}
Row compose(Coefs f,Coefs g,std::size_t count,std::size_t leading,std::size_t offset=0)
{
Buffer c;
const auto full=n / std::bit_floor(leading);
const auto requested=std::bit_ceil(count);
const auto columns=requested <= full / 8 ? requested : full;
const bool trim=columns < full;
allocate(columns,trim);
reduce<false>(g,c,columns,trim);
c={storage.get(),2 * n};
std::fill(c.data()+ count,c.data()+ columns,0);
std::copy_n(f.data()+ offset,count,c.data());
const bool last=columns == n;
if(last)
{
finish_last(c);
saved.pop_back();
}
else
{
forward(c.data(),columns,1);
}
for(std::size_t d=last ? 4 : 2;d < n;d *= 2)
{
const auto q=n / d;
auto v=saved.back().values + saved.back().length;
if(q < columns && wide(d,q))
{
wide_reverse(c,v,d,q);
saved.pop_back();
continue;
}
if(trim && q >= columns)
{
extend(c,columns,d / 2,false);
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(saved.back().direct)
{
direct_layer<true>(d,c.data());
}
else
#endif
if(d == 2)
bottom_reverse<2>(c);
else if(d == 4)
{
bottom_reverse<4>(c);
}
else if(d == 8)
{
bottom_reverse<8>(c);
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
else if(d <= kTileD && saved.back().length >= 16 * d && vectorized())
{
pair_tile<true>(c.data(),d);
}
#endif
else
{
for(std::size_t i=saved.back().length / 2;i > 0;)
{
i -= d;
auto t=saved.back().values + 2 * i;
half_restore(v,c.data()+ i / 2,t,d);
split_end(v,v + d,d,c.data()+ i);
}
}
saved.pop_back();
if(!trim && q >= columns)
{
continue;
}
upper(c,std::min(q,columns),d,false);
}
final_level(c,saved.back().values + saved.back().length);
saved.pop_back();
return{c.begin(),c.begin()+ n};
}
template <std::size_t D>
static void small_diagonal(Word *a,std::size_t n)
{
constexpr auto offset=std::uint64_t{16}* p * p;
for(std::size_t i=0;i < 2 * n;i += D)
{
const auto *src=a + i;
Word row[D / 2];
for(std::size_t k=0;k < D / 2;++k)
{
std::uint64_t parts[2]{};
for(std::size_t j=0;j < k;++j)
{
parts[j % 2] += std::uint64_t{src[j]}* src[2 * k - j];
}
parts[0] *= 2;
parts[1] *= 2;
parts[k % 2] += std::uint64_t{src[k]}* src[k];
parts[i >= n] += 2 * src[2 * k + 1];
const auto sum=parts[0] - parts[1] +(parts[0] < parts[1] ? offset : 0);
row[k]=static_cast<Word>(sum % p);
}
std::copy_n(row,D / 2,a + i / 2);
}
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
[[gnu::target("avx2")]]
void diagonal_tile(Word *a,std::size_t d)const
{
alignas(64)Word work[8 * kTileD]{},temp[16 * kTileD];
auto *b=temp + 8 * d;
const auto m=d / 2;
const auto by=pack(Twiddle(mul(kRadix,invlength(m))));
for(std::size_t i=0;i < 2 * n;i += 8 * d)
{
for(std::size_t j=0;j < d;j += 8)
{
tile(a + i + j,d,work + 8 * j,8);
}
x_forward(work,temp,d,8);
x_forward(work + 8 * m,b,d,8);
for(std::size_t j=0;j < m;++j)
{
const auto x=load(temp + 16 * j),y=load(temp + 16 * j + 8);
const auto r=load(b + 16 * j),s=load(b + 16 * j + 8);
put(temp + 8 * j,product(x,y));
put(b + 8 * j,add(product(x,s),product(y,r)));
}
for(std::size_t k=m / 2,h=8;k > 1;k /= 2,h *= 2)
{
step<true>(temp,k,h,inv.data());
step<true>(b,k,h,inv.data());
}
for(std::size_t j=0;j < m / 2;++j)
{
const auto x=load(temp + 8 * j),y=load(temp + 8 * j + 4 * m);
const auto z=add(load(b + 8 * j),load(b + 8 * j + 4 * m));
const auto lo=times(plus(x,y),by);
const auto hi=times(add(sub(x,y),z),by);
const auto t=load(work + 16 * j + 8),r=load(work + 16 * j + 8 + 8 * m);
put(temp + 8 * j,i < n ? add(lo,add(t,t)): sub(lo,add(t,t)));
put(temp + 8 * j + 4 * m,i < n ? add(hi,add(r,r)): sub(hi,add(r,r)));
}
for(std::size_t j=0;j < m;j += 8)
{
tile(temp + 8 * j,8,a + i / 2 + j,m);
}
}
}
template <bool Wide,bool Project>
[[gnu::target("avx2")]]
void half_squares8(const Word *a,const Word *b,std::size_t m,bool neg,Word *lo,Word *hi,
Word *num)const
{
for(std::size_t j=0;j < m;j += 8)
{
const auto v=load(a + 2 * j),w=load(a + 2 * j + 8);
auto x=cross<0x88>(v,w),y=cross<0xdd>(v,w);
if constexpr(Wide)
{
auto z=cross<0x88>(load(inv.data()+ j),load(inv.data()+ j + 4));
if(neg)
{
z=minus(fill(p),z);
}
x=sub(x,z);
y=add(y,z);
}
const auto t=load(b + 2 * j),u=load(b + 2 * j + 8);
if constexpr(Project)
{
auto z=load(num + 2 * j),r=load(num + 2 * j + 8);
const auto c=cross<0x88>(z,r),e=cross<0xdd>(z,r);
z=load(num + 2 * m + 2 * j);
r=load(num + 2 * m + 2 * j + 8);
const auto f=load(inv.data()+ j),g=load(inv.data()+ j + 4);
const Ratio by={cross<0x88>(f,g),cross<0xdd>(f,g)};
const auto low=sub(product(c,y),product(e,x));
const auto high=add(sub(product(c,cross<0xdd>(t,u)),product(e,cross<0x88>(t,u))),
sub(product(cross<0x88>(z,r),y),product(cross<0xdd>(z,r),x)));
put(num + j,reorder(times<false>(low,by)));
put(num + 2 * m + j,reorder(times<false>(high,by)));
}
put(lo + j,reorder(product(x,y)));
put(hi + j,reorder(add(product(x,cross<0xdd>(t,u)),product(y,cross<0x88>(t,u)))));
}
}
[[gnu::target("avx2")]]
static void half_merge8(Word *a,const Word *b,std::size_t h,Word ratio,Word *dst)
{
const auto by=pack(Twiddle(ratio));
for(std::size_t j=0;j < h;j += 8)
{
const auto x=load(a + j),y=load(a + j + h);
const auto z=add(load(b + j),load(b + j + h));
put(dst + j,times(plus(x,y),by));
put(dst + j + h,times(add(sub(x,y),z),by));
}
}
#endif
template <bool Wide=false>
void diagonal_product(const Word *src,Word *a,std::size_t d,bool neg=false)const
{
const auto m=d / 2;
auto b=a + d;
if constexpr(!Wide)
{
split_forward(src,a,d);
}
split_square<Wide>(a,b,m,neg,a,b,a);
}
template <bool Wide,bool Project=false>
void split_square(const Word *a,const Word *b,std::size_t m,bool neg,Word *lo,Word *hi,Word *dst,
Word *num=nullptr)const
{
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(vectorized())
{
half_squares8<Wide,Project>(a,b,m,neg,lo,hi,num);
}
else
#endif
for(std::size_t j=0;j < m;++j)
{
auto x=a[2 * j],y=a[2 * j + 1];
if constexpr(Wide)
{
const auto z=neg ? p - inv[j].w : inv[j].w;
x=sub(x,z);
y=add(y,z);
}
if constexpr(Project)
{
const auto c=num[2 * j],e=num[2 * j + 1];
const auto low=sub(product(c,y),product(e,x));
const auto high =
add(sub(product(c,b[2 * j + 1]),product(e,b[2 * j])),
sub(product(num[2 * m + 2 * j],y),product(num[2 * m + 2 * j + 1],x)));
num[j]=times(low,inv[j]);
num[2 * m + j]=times(high,inv[j]);
}
hi[j]=add(product(x,b[2 * j + 1]),product(y,b[2 * j]));
lo[j]=product(x,y);
}
split_end(lo,hi,m,dst);
if constexpr(Project)
{
split_end(num,num + 2 * m,m,num,true);
}
}
void split_end(Word *a,Word *b,std::size_t m,Word *dst,bool half=false)const
{
for(std::size_t k=m / 2,h=1;k > 1;k /= 2,h *= 2)
{
step<true>(a,k,h,inv.data());
step<true>(b,k,h,inv.data());
}
const auto ratio=mul(kRadix,invlength(half ? 2 * m : m));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(m >= 16 && vectorized())
{
return half_merge8(a,b,m / 2,ratio,dst);
}
#endif
for(std::size_t j=0;j < m / 2;++j)
{
const auto x=a[j],y=a[j + m / 2],z=add(b[j],b[j + m / 2]);
dst[j]=mul(add(x,y),ratio);
dst[j + m / 2]=mul(add(sub(x,y),z),ratio);
}
}
void wide_diagonal(Buffer &a,Buffer &v,std::size_t d,std::size_t q)const
{
wide_forward(a.data(),v.data(),a.data(),d,q);
for(std::size_t i=0;i < 2 * n;i += d)
{
auto *src=i < n ? v.data()+ 2 * i : a.data()+ 2 *(i - n);
diagonal_product<true>(nullptr,src,d,i >= n);
src[d / 2 - 1]=add(src[d / 2 - 1],1);
if(i)
{
std::copy_n(src,d / 2,v.data()+ i / 2);
}
}
std::swap(a,v);
}
Row inverse_diagonal(Coefs g,Word inv_a,Coefs recip)
{
allocate_words(5 * n);
Buffer a{storage.get(),2 * n},v{storage.get()+ 2 * n,2 * n};
const auto used_terms=std::min(n,g.size()- 1);
std::copy_n(g.data()+ 1,used_terms,a.data());
std::fill(a.begin()+ used_terms,a.begin()+ n,0);
for(std::size_t d=n;d >= 2;d /= 2)
{
if(d == n && n >= 16)
{
diagonal_product(a.data(),v.data(),n);
for(std::size_t j=0;j < n / 2;++j)
{
const auto y=add(a[2 * j + 1],a[2 * j + 1]);
a[j]=add(v[j],y);
v[j]=sub(v[j],y);
}
std::copy_n(v.data(),n / 2,a.data()+ n / 2);
continue;
}
if(d == 2 && n >= 16)
{
const auto m=n / 2;
std::copy_n(a.data(),n,v.data());
backward(v.data(),m,2);
for(std::size_t j=0;j < m;++j)
{
a[j]=a[2 * j];
}
for(std::size_t j=0;j < m;++j)
{
a[j + m]=v[2 * j];
}
forward(a.data()+ m,m,1,true);
inverse_product(a.data(),a.data(),a.data(),n,nullptr);
for(std::size_t j=0;j < m;++j)
{
a[j + m]=add(a[j + m],add(v[2 * j + 1],v[2 * j + 1]));
}
break;
}
const auto q=n / d;
if(wide(d,q))
{
wide_diagonal(a,v,d,q);
continue;
}
extend(a,q,d,false);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
if(direct_width(d,n))
{
direct_layer<false,true>(d,a.data());
continue;
}
#endif
if(d == 2)
{
small_diagonal<2>(a.data(),n);
}
else if(d == 4)
{
small_diagonal<4>(a.data(),n);
}
else if(d == 8)
{
small_diagonal<8>(a.data(),n);
}
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
else if(n >= 8 * d && vectorized())
{
diagonal_tile(a.data(),d);
}
#endif
else
{
for(std::size_t i=0;i < 2 * n;i += d)
{
const auto *src=a.data()+ i;
diagonal_product(src,v.data(),d);
for(std::size_t j=0;j < d / 2;++j)
{
const Word y=add(src[2 * j + 1],src[2 * j + 1]);
a[i / 2 + j]=i < n ? add(v[j],y): sub(v[j],y);
}
}
}
}
if(n < 16)
{
backward(a.data(),n,1);
}
Row h(n + 1);
h[1]=inv_a;
auto *s=storage.get()+ 4 * n;
std::copy_n(a.data(),n,s);
extend_powers(s,h.data()+ 1,p - recip[n],recip,power(inv_a,n - 1));
return h;
}
Row project(Coefs g,Coefs w,std::size_t degree,std::size_t count,std::size_t leading)
{
allocate_words(8 * n);
Buffer c{storage.get()+ 2 * n,2 * n};
std::fill_n(c.data(),n,0);
std::copy_n(w.data(),std::min(w.size(),degree + 1),c.data()+ n - 1 - degree);
const auto full=n / std::bit_floor(leading);
const auto requested=std::bit_ceil(count);
const auto columns=requested <= full / 8 ? requested : full;
reduce<true>(g,c,columns,columns < full);
backward(c.data(),columns,1);
Row result(columns);
for(std::size_t i=0;i < columns;++i)
{
result[i]=normalize(c[columns - 1 - i]);
}
return result;
}
};
}
#endif
// SPDX-License-Identifier: CC0-1.0
}
#include <algorithm>
namespace sirkit{
}
#include <bit>
namespace sirkit{
}
#include <cstddef>
namespace sirkit{
}
#include <cstdint>
namespace sirkit{
}
#include <numeric>
namespace sirkit{
}
#include <span>
namespace sirkit{
}
#include <stdexcept>
namespace sirkit{
}
#include <utility>
namespace sirkit{
}
#include <vector>
namespace sirkit{
#ifndef SIRKIT_FPS_COMPOSITION_DEFINED
#define SIRKIT_FPS_COMPOSITION_DEFINED
namespace detail
{
inline constexpr auto kCompositionCapacity=std::size_t{1}<< 18;
inline void CheckCompositionPrecision(std::size_t precision)
{
if(precision > kCompositionCapacity)
{
throw std::length_error("FPS composition: precision exceeds NTT budget");
}
}
inline std::size_t ExponentStep(std::span<const std::uint32_t> source,std::size_t start,std::size_t offset)
{
auto step=start - offset;
for(auto i=start + 1;i < source.size()&& step > 1;++i)
{
if(source[i] != 0)
{
step=std::gcd(step,i - offset);
}
}
return step;
}
inline FormalPowerSeries PickExponents(std::span<const std::uint32_t> source,std::size_t step,
std::size_t offset)
{
std::vector<std::uint32_t> packed;
packed.reserve((source.size()+ step - 1)/ step);
for(auto i=offset;i < source.size();i += step)
{
packed.push_back(source[i]);
}
return FormalPowerSeries(std::move(packed));
}
inline FormalPowerSeries ProjectFpsPowers(const FormalPowerSeries &value,const FormalPowerSeries &weight,
std::size_t degree,std::size_t count)
{
if(count == 0)
{
return{};
}
if(degree >= kCompositionCapacity || count > kCompositionCapacity)
{
throw std::length_error("fps_power_projection: degree or count exceeds NTT budget");
}
if(count == 1)
{
return FormalPowerSeries{weight.get(degree)};
}
if(weight.size()== 0 ||
std::none_of(weight.coefficients().begin(),
weight.coefficients().begin()+ std::min(degree + 1,weight.size()),
[](auto x)
{
return x != 0;
}))
{
return FormalPowerSeries(count);
}
if(count == 2)
{
std::uint32_t ans=0;
const std::size_t start=weight.size()> degree ? 0 : degree - weight.size()+ 1;
for(std::size_t j=start;j < std::min(value.size(),degree + 1);++j)
{
ans=(ans + fps_multiply(value[j],weight[degree - j]))% fps_modulus;
}
return FormalPowerSeries{weight.get(degree),ans};
}
const auto m=std::min(degree + 1,value.size());
std::size_t leading=1;
while(leading < m && value.coefficients()[leading] == 0)
{
++leading;
}
if(leading >= m)
{
const auto c=value.get(0);
if(c == 0)
{
FormalPowerSeries z(count);
z.set(0,weight.get(degree));
return z;
}
std::vector<std::uint32_t> z(count);
z[0]=weight.get(degree);
for(std::size_t i=1;i < count;++i)
{
z[i]=fps_multiply(z[i - 1],c);
}
return FormalPowerSeries(std::move(z));
}
const auto used=std::min(count,1 + degree / leading);
std::vector<std::uint32_t> r;
if(std::none_of(value.coefficients().begin()+ leading + 1,value.coefficients().begin()+ m,
[](auto x)
{
return x != 0;
}))
{
r.resize(used);
std::uint32_t power=1;
for(std::size_t j=0;j < used;++j)
{
r[j]=fps_multiply(weight.get(degree - leading * j),power);
power=fps_multiply(power,value[leading]);
}
}
else if(used <= 5)
{
r.resize(used);
r[0]=weight.get(degree);
const auto &w=weight.coefficients();
const auto h=value.coefficients().begin()+ leading;
std::vector<std::uint32_t> wh(w.begin(),w.begin()+ std::min(w.size(),degree + 1 - leading));
for(std::size_t j=1;j < used;++j)
{
const auto width=degree + 1 - j * leading;
const auto n=std::min(m - leading,width);
if(j + 1 < used)
{
wh=fps_engine().convolution_normalized(std::move(wh),{h,h + n});
if(wh.size()>= width)
{
r[j]=wh[width - 1];
}
wh.resize(std::min(wh.size(),width - leading));
}
else
{
for(auto i=width - wh.size();i < n;++i)
{
r[j]=fps_add(r[j],fps_multiply(wh[width - 1 - i],h[i]));
}
}
}
}
else if(const auto step=ExponentStep(std::span(value.coefficients()).first(m),leading,0);step > 1)
{
return ProjectFpsPowers(
PickExponents(std::span(value.coefficients()).first(m),step,0),
PickExponents(std::span(weight.coefficients()).first(std::min(weight.size(),degree + 1)),step,
degree % step),
degree / step,count);
}
else if(degree + 1 - std::bit_floor(degree)<= leading)
{
const auto width=degree + 1 - leading;
auto wh=fps_engine().convolution_normalized(
{value.coefficients().begin()+ leading,value.coefficients().begin()+ m},
{weight.coefficients().begin(),weight.coefficients().begin()+ std::min(weight.size(),width)});
const auto tail =
CompositionGrid(width).project(value.coefficients(),wh,width - 1,used - 1,leading);
r.resize(used);
r[0]=weight.get(degree);
std::copy_n(tail.data(),std::min(tail.size(),used - 1),r.data()+ 1);
}
else
{
r=CompositionGrid(degree + 1)
.project(value.coefficients(),weight.coefficients(),degree,used,leading);
r.resize(used);
}
if(const auto c=value.get(0);c != 0)
{
if(count >= 64 && used <= 32)
{
std::vector<std::uint32_t> z(count);
auto inv=fps_power(c,fps_modulus - 2),pw=inv;
for(std::size_t j=1;j < used;++j)
{
r[j]=fps_multiply(r[j],pw);
pw=fps_multiply(pw,inv);
}
pw=1;
for(auto &x : z)
{
x=fps_multiply(r[0],pw);
pw=fps_multiply(pw,c);
for(std::size_t j=0;j + 1 < used;++j)
{
r[j]=fps_add(r[j],r[j + 1]);
}
}
return FormalPowerSeries(std::move(z));
}
fps_prepare_inverses(count - 1);
const auto &inv=fps_integer_inverses();
std::vector<std::uint32_t> f(count,1);
std::uint32_t s=1;
for(std::size_t k=1;k < count;++k)
{
s=fps_multiply(s,inv[k]);
f[k]=fps_multiply(f[k - 1],fps_multiply(c,inv[k]));
if(k < r.size())
{
r[k]=fps_multiply(r[k],s);
}
}
r=fps_engine().convolution_normalized(std::move(r),std::move(f));
s=1;
for(std::size_t k=1;k < count;++k)
{
s=fps_multiply(s,static_cast<std::uint32_t>(k));
r[k]=fps_multiply(r[k],s);
}
r.resize(count);
}
FormalPowerSeries result(std::move(r));
result.resize(count);
return result;
}
inline FormalPowerSeries InvertComposition(const FormalPowerSeries &value,std::size_t precision)
{
const auto d=std::bit_ceil(static_cast<std::uint32_t>(precision - 1));
CompositionGrid grid(d);
const auto inv_a=fps_power(value[1],fps_modulus - 2);
fps_prepare_inverses(d);
auto result=grid.inverse_diagonal(value.coefficients(),inv_a,fps_integer_inverses());
result.resize(precision);
return FormalPowerSeries(std::move(result));
}
}
inline FormalPowerSeries fps_compose(const FormalPowerSeries &outer,const FormalPowerSeries &inner,
std::size_t precision)
{
if(precision == 0)
{
return{};
}
detail::CheckCompositionPrecision(precision);
if(inner.get(0)!= 0)
{
throw std::invalid_argument("fps_compose: inner constant must be zero");
}
auto inner_size=std::min(inner.size(),precision);
const auto first=inner.coefficients().begin();
const auto leading=static_cast<std::size_t>(std::find_if(first,first + inner_size,
[](auto x)
{
return x != 0;
})-
first);
if(leading >= inner_size || outer.size()<= 1)
{
FormalPowerSeries answer(precision);
answer.set(0,outer.get(0));
return answer;
}
auto outer_size=std::min(outer.size(),1 +(precision - 1)/ leading);
while(outer_size > 1 && outer.coefficients()[outer_size - 1] == 0)
{
--outer_size;
}
while(inner_size > leading && inner.coefficients()[inner_size - 1] == 0)
{
--inner_size;
}
if(outer_size <= 2 || inner_size == leading + 1)
{
std::vector<std::uint32_t> answer(precision);
answer[0]=outer[0];
if(outer_size == 2)
{
for(std::size_t j=leading;j < inner_size;++j)
{
answer[j]=detail::fps_multiply(outer[1],inner[j]);
}
}
else
{
std::uint32_t power=1;
for(std::size_t j=1;j < outer_size;++j)
{
power=detail::fps_multiply(power,inner[leading]);
answer[j * leading]=detail::fps_multiply(power,outer[j]);
}
}
return FormalPowerSeries(std::move(answer));
}
const auto prefix=std::span(inner.coefficients()).first(inner_size);
if(const auto step=detail::ExponentStep(prefix,leading,0);step > 1)
{
const auto len=(precision - 1)/ step + 1;
const auto h=fps_compose(outer,detail::PickExponents(prefix,step,0),len);
std::vector<std::uint32_t> answer(precision);
for(std::size_t j=0;j < len;++j)
{
answer[j * step]=h[j];
}
return FormalPowerSeries(std::move(answer));
}
const auto degree=outer_size - 1;
const auto half=std::bit_ceil(precision - leading)/ 2;
const bool cache=precision >= 256 && degree >= 3 && degree <= 16 && inner_size - leading > half &&
precision - leading * degree > half;
if(degree <= 8 && !cache)
{
std::vector<std::uint32_t> a(inner.coefficients().begin()+ leading,
inner.coefficients().begin()+ inner_size);
std::vector<std::uint32_t> v{outer[degree]};
for(std::size_t j=degree;j > 0;--j)
{
const auto len=precision - j * leading;
auto r=detail::fps_engine().convolution_normalized(
std::move(v),{a.begin(),a.begin()+ std::min(a.size(),len)});
v.assign(len + leading,0);
v[0]=outer[j - 1];
std::copy_n(r.data(),std::min(r.size(),len),v.data()+ leading);
}
return FormalPowerSeries(std::move(v));
}
if(degree > 8 && std::none_of(outer.coefficients().begin()+ 1,outer.coefficients().begin()+ degree,
[](auto x)
{
return x != 0;
}))
{
std::vector<std::uint32_t> answer(precision);
answer[0]=outer[0];
const auto off=degree * leading;
const auto len=precision - off;
const auto z=detail::fps_power(inner[leading],detail::fps_modulus - 2);
const auto s=detail::fps_multiply(outer[degree],detail::fps_power(inner[leading],degree));
std::vector<std::uint32_t> v(len);
for(std::size_t i=0;i < len;++i)
{
v[i]=detail::fps_multiply(inner.get(i + leading),z);
}
detail::fps_prepare_inverses(std::bit_ceil(len)- 1);
const auto p =
detail::CompositionGrid(len).power_unit(std::move(v),degree,detail::fps_integer_inverses());
for(std::size_t i=0;i < len;++i)
{
answer[i + off]=detail::fps_multiply(p[i],s);
}
return FormalPowerSeries(std::move(answer));
}
const auto m=std::bit_floor(precision - 1);
const auto excess=precision - m;
if(excess > leading)
{
const auto side=excess - leading;
const auto k=1 +(excess - 1)/ leading;
if(m >= 16 && degree > 8 && k <= degree && k <= static_cast<std::size_t>(std::countr_zero(m))&&
side <= m / side)
{
std::vector<std::uint32_t> tail;
const bool direct=degree - k <= 20;
if(!direct)
{
tail=detail::CompositionGrid(precision - k * leading)
.compose(outer.coefficients(),inner.coefficients(),outer_size - k,leading,k);
}
auto answer=detail::CompositionGrid(precision).finish_prefix(
std::move(tail),outer.coefficients(),inner.coefficients(),precision,leading,
direct ? degree : k);
return FormalPowerSeries(std::move(answer));
}
}
else if(degree > 8)
{
const auto width=precision - leading;
auto tail=detail::CompositionGrid(width).compose(outer.coefficients(),inner.coefficients(),
outer_size - 1,leading,1);
tail.resize(width);
auto product=detail::fps_engine().convolution_normalized(
std::move(tail),
{inner.coefficients().begin()+ leading,inner.coefficients().begin()+ inner_size});
std::vector<std::uint32_t> answer(precision);
answer[0]=outer[0];
std::copy_n(product.data(),width,answer.data()+ leading);
return FormalPowerSeries(std::move(answer));
}
if(cache)
{
auto result =
detail::CompositionGrid(2 *(precision - leading))
.finish_prefix({},outer.coefficients(),inner.coefficients(),precision,leading,degree);
return FormalPowerSeries(std::move(result));
}
auto res=detail::CompositionGrid(precision).compose(outer.coefficients(),inner.coefficients(),
outer_size,leading);
res.resize(precision);
return FormalPowerSeries(std::move(res));
}
inline FormalPowerSeries fps_compositional_inverse(const FormalPowerSeries &value,std::size_t precision)
{
if(precision == 0)
{
return{};
}
detail::CheckCompositionPrecision(precision);
if(value.get(0)!= 0 || value.get(1)== 0)
{
throw std::invalid_argument(
"fps_compositional_inverse: expected zero constant and nonzero linear term");
}
if(precision == 1)
{
return FormalPowerSeries(precision);
}
const auto size=std::min(precision,value.size());
std::size_t r=2;
while(r < size && value.coefficients()[r] == 0)
{
++r;
}
if(r == size || std::none_of(value.coefficients().begin()+ r + 1,value.coefficients().begin()+ size,
[](auto x)
{
return x != 0;
}))
{
std::vector<std::uint32_t> answer(precision);
const auto ia=detail::fps_power(value[1],detail::fps_modulus - 2);
answer[1]=ia;
if(r < size)
{
const auto step=detail::fps_multiply(detail::fps_modulus - value[r],detail::fps_power(ia,r));
detail::fps_prepare_inverses(precision - 1);
const auto &inv=detail::fps_integer_inverses();
std::uint32_t factor=ia;
for(std::size_t j=1,k=r;k < precision;++j,k += r - 1)
{
factor=detail::fps_multiply(detail::fps_multiply(factor,step),inv[j]);
for(std::size_t i=0;i < r;++i)
{
factor=detail::fps_multiply(factor,r * j - i);
}
for(std::size_t i=1;i < r;++i)
{
factor=detail::fps_multiply(factor,inv[k - i]);
}
answer[k]=detail::fps_multiply(factor,inv[k]);
}
}
return FormalPowerSeries(std::move(answer));
}
const auto source=std::span(value.coefficients()).first(size);
if(const auto step=detail::ExponentStep(source,r,1);step > 1)
{
const auto length=(precision - 2)/ step + 1;
const auto scale=detail::fps_power(value[1],detail::fps_modulus - 2);
const auto unit=detail::fps_power(scale,static_cast<std::uint32_t>(step));
std::vector<std::uint32_t> h(length);
for(std::size_t i=0;i < length;++i)
{
h[i]=detail::fps_multiply(value.get(1 + i * step),scale);
}
detail::fps_prepare_inverses(std::bit_ceil(length));
detail::CompositionGrid grid(length);
auto z =
grid.power_unit(std::move(h),static_cast<std::uint32_t>(step),detail::fps_integer_inverses());
z.resize(length);
z.insert(z.begin(),0);
const auto y=detail::InvertComposition(FormalPowerSeries(std::move(z)),length + 1);
const auto exponent=detail::fps_power(static_cast<std::uint32_t>(step),detail::fps_modulus - 2);
const auto v=grid.power_unit({y.coefficients().begin()+ 1,y.coefficients().end()},exponent,
detail::fps_integer_inverses());
std::vector<std::uint32_t> answer(precision);
auto factor=scale;
for(std::size_t i=0;i < length;++i)
{
answer[1 + step * i]=detail::fps_multiply(v[i],factor);
factor=detail::fps_multiply(factor,unit);
}
return FormalPowerSeries(std::move(answer));
}
return detail::InvertComposition(value,precision);
}
inline FormalPowerSeries fps_power_projection(const FormalPowerSeries &value,const FormalPowerSeries &weight,
std::size_t degree,std::size_t count)
{
return detail::ProjectFpsPowers(value,weight,degree,count);
}
#endif
#ifndef SIRKIT_POLYNOMIAL_DIFFERENTIAL_OPERATOR_DEFINED
#define SIRKIT_POLYNOMIAL_DIFFERENTIAL_OPERATOR_DEFINED
namespace detail
{
inline FormalPowerSeries DifferentialOperatorQuadraticFlow(const FormalPowerSeries &derivative,std::size_t precision)
{
const auto constant=derivative.get(0);
const auto linear=derivative.get(1);
const auto negative_quadratic=fps_subtract(0,derivative.get(2));
fps_prepare_inverses(precision - 1);
const auto &inverses=fps_integer_inverses();
std::vector<std::uint32_t> u(precision),v(precision);
v[0]=1;
for(std::size_t i=1;i < precision;++i)
{
u[i]=fps_multiply(fps_add(fps_multiply(linear,u[i - 1]),fps_multiply(constant,v[i - 1])),inverses[i]);
v[i]=fps_multiply(fps_multiply(negative_quadratic,u[i - 1]),inverses[i]);
}
const auto reciprocal=FormalPowerSeries(std::move(v)).inverse(precision);
return(FormalPowerSeries(std::move(u))* reciprocal).prefix(precision);
}
inline FormalPowerSeries DifferentialOperatorDifferentiate(const FormalPowerSeries &series,std::size_t steps,
std::size_t precision)
{
fps_prepare_inverses(precision + steps - 1);
const auto &inverses=fps_integer_inverses();
std::uint32_t falling=1;
for(std::size_t i=1;i <= steps;++i)
{
falling=fps_multiply(falling,static_cast<std::uint32_t>(i));
}
std::vector<std::uint32_t> result(precision);
for(std::size_t i=0;i < precision;++i)
{
result[i]=fps_multiply(series.get(i + steps),falling);
falling=fps_multiply(fps_multiply(falling,static_cast<std::uint32_t>(i + steps + 1)),inverses[i + 1]);
}
return FormalPowerSeries(std::move(result));
}
}
[[nodiscard]] inline FormalPowerSeries polynomial_differential_operator_power(const FormalPowerSeries &initial,
const FormalPowerSeries &derivative,
const FormalPowerSeries &multiplier,
std::size_t steps,std::size_t precision)
{
if(precision > detail::kCompositionCapacity || steps > detail::kCompositionCapacity - precision)
{
throw std::length_error("differential operator: steps plus precision exceed composition budget");
}
if(precision == 0)
{
return{};
}
if(steps == 0)
{
return initial.prefix(precision);
}
if(derivative.get(0)== 0)
{
throw std::invalid_argument("differential operator: zero derivative multiplier at x=0");
}
const auto known=precision + steps;
auto derivative_part=derivative.prefix(std::min(derivative.size(),known - 1));
derivative_part.trim();
const auto reciprocal=derivative_part.inverse(known - 1);
const auto coordinate=reciprocal.integral();
const auto reversed=derivative_part.size()<= 3 ? detail::DifferentialOperatorQuadraticFlow(derivative_part,known)
: fps_compositional_inverse(coordinate,known);
auto coefficient=multiplier.prefix(known - 1);
coefficient.trim();
const auto scale=(coefficient * reciprocal).prefix(known - 1).integral().exp(known);
auto initial_part=initial.prefix(known);
initial_part.trim();
const auto flat=fps_compose((initial_part * scale).prefix(known),reversed,known);
const auto applied=detail::DifferentialOperatorDifferentiate(flat,steps,precision);
return(fps_compose(applied,coordinate,precision)* scale.inverse(precision)).prefix(precision);
}
#endif
}
namespace sirkit{}
using namespace sirkit;
// SPDX-License-Identifier: CC0-1.0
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
class VerifyInput{
static constexpr std::size_t buffer_size=1 << 17;
std::FILE* file_;
std::array<unsigned char,buffer_size + 1> buffer_;
std::size_t position_=0,size_=0;
bool good_=true;
int peek(){
if(position_ == size_){
size_=std::fread(buffer_.data(),1,buffer_size,file_);
buffer_[size_]=0;
position_=0;
if(size_ == 0)return EOF;
}
return buffer_[position_];
}
int skip_space(){
int c;
while((c=peek())!= EOF && c <= ' ')++position_;
if(c == EOF)good_=false;
return c;
}
public:
explicit VerifyInput(std::FILE* file=stdin): file_(file){}
VerifyInput(const VerifyInput&)= delete;
VerifyInput& operator=(const VerifyInput&)= delete;
explicit operator bool()const noexcept{return good_;}
bool operator!()const noexcept{return !good_;}
template<class T>
requires(std::is_integral_v<T> && sizeof(T)<= sizeof(std::uint64_t)
&& !std::is_same_v<T,char>)
VerifyInput& operator>>(T& result){
if(!good_)return *this;
int c=skip_space();
if(c == EOF)return *this;
bool negative=false;
if(c == '-' || c == '+'){
negative=c == '-';
++position_;
c=peek();
}
if(c == EOF){
good_=false;
return *this;
}
#ifndef SKIP_RUNTIME_CHECKS
if(c < '0' || c > '9'){
good_=false;
return *this;
}
while(c == '0'){
++position_;
c=peek();
}
std::uint64_t previous=0;
unsigned last_digit=0;
std::size_t digits=0;
#endif
std::uint64_t value=0;
#ifdef SKIP_RUNTIME_CHECKS
for(;;){
const unsigned char* first=buffer_.data()+ position_;
const unsigned char* cursor=first;
while(static_cast<unsigned>(*cursor - '0')< 10){
value=value * 10 + static_cast<unsigned>(*cursor - '0');
++cursor;
}
position_ += static_cast<std::size_t>(cursor - first);
if(position_ != size_)break;
c=peek();
if(c == EOF)break;
}
#else
while(c >= '0' && c <= '9'){
previous=value;
last_digit=static_cast<unsigned>(c - '0');
if(digits <= 20)++digits;
value=value * 10 + static_cast<unsigned>(c - '0');
++position_;
c=peek();
}
#endif
#ifndef SKIP_RUNTIME_CHECKS
constexpr auto maximum=std::numeric_limits<std::uint64_t>::max();
if((c != EOF && c > ' ')|| digits > 20
||(digits == 20 &&(previous > maximum / 10
||(previous == maximum / 10 && last_digit > maximum % 10)))){
good_=false;
return *this;
}
std::uint64_t limit=static_cast<std::uint64_t>(std::numeric_limits<T>::max());
if constexpr(std::is_signed_v<T>)limit += negative;
else if(negative && value != 0)good_=false;
if(value > limit)good_=false;
if(!good_)return *this;
#endif
if constexpr(std::is_signed_v<T>){
constexpr std::uint64_t minimum_magnitude =
static_cast<std::uint64_t>(std::numeric_limits<T>::max())+ 1;
result=negative
?(value == minimum_magnitude ? std::numeric_limits<T>::min()
: static_cast<T>(-static_cast<T>(value)))
: static_cast<T>(value);
}else result=static_cast<T>(value);
return *this;
}
VerifyInput& operator>>(char& result){
if(!good_)return *this;
const int c=skip_space();
if(c != EOF){
result=static_cast<char>(c);
++position_;
}
return *this;
}
VerifyInput& operator>>(std::string& result){
if(!good_)return *this;
int c=skip_space();
if(c == EOF)return *this;
result.clear();
for(;;){
const std::size_t first=position_;
while(position_ < size_ && buffer_[position_] > ' ')++position_;
result.append(reinterpret_cast<const char*>(buffer_.data()+ first),position_ - first);
if(position_ != size_ || peek()== EOF)break;
}
return *this;
}
template<class T> requires std::is_floating_point_v<T>
VerifyInput& operator>>(T& result){
std::string token;
*this >> token;
if(!good_)return *this;
#ifndef SKIP_RUNTIME_CHECKS
char* end=nullptr;
const long double value=std::strtold(token.c_str(),&end);
if(end != token.c_str()+ token.size())good_=false;
else result=static_cast<T>(value);
#else
result=static_cast<T>(std::strtold(token.c_str(),nullptr));
#endif
return *this;
}
};
class VerifyOutput{
static constexpr std::size_t buffer_size=1 << 17;
std::FILE* file_;
std::array<char,buffer_size> buffer_;
std::size_t size_=0;
int precision_=6;
bool fixed_=false,good_=true;
void write(std::string_view text){
while(!text.empty()&& good_){
if(size_ == buffer_.size())flush();
const auto count=std::min(text.size(),buffer_.size()- size_);
std::memcpy(buffer_.data()+ size_,text.data(),count);
size_ += count;
text.remove_prefix(count);
}
}
public:
explicit VerifyOutput(std::FILE* file=stdout): file_(file){}
VerifyOutput(const VerifyOutput&)= delete;
VerifyOutput& operator=(const VerifyOutput&)= delete;
~VerifyOutput(){flush();}
explicit operator bool()const noexcept{return good_;}
bool operator!()const noexcept{return !good_;}
VerifyOutput& fixed(int digits){
if(digits < 0)throw std::invalid_argument("negative output precision");
fixed_=true;
precision_=digits;
return *this;
}
void flush()noexcept{
std::size_t written=0;
while(written < size_ && good_){
const auto count=std::fwrite(buffer_.data()+ written,1,size_ - written,file_);
if(count == 0)good_=false;
written += count;
}
size_=0;
}
template<class T>
requires(std::is_integral_v<T> && sizeof(T)<= sizeof(std::uint64_t)
&& !std::is_same_v<T,char>)
VerifyOutput& operator<<(T value){
if constexpr(std::is_same_v<T,bool>)return *this << static_cast<char>('0' + value);
else{
constexpr std::size_t capacity=std::numeric_limits<std::uint64_t>::digits10 + 3;
if(buffer_.size()- size_ < capacity)flush();
if(!good_)return *this;
const auto end=std::to_chars(buffer_.data()+ size_,buffer_.data()+ size_ + capacity,value).ptr;
size_=static_cast<std::size_t>(end - buffer_.data());
return *this;
}
}
VerifyOutput& operator<<(char value){
if(size_ == buffer_.size())flush();
if(good_)buffer_[size_++]=value;
return *this;
}
VerifyOutput& operator<<(std::string_view value){write(value);return *this;}
VerifyOutput& operator<<(const std::string& value){write(value);return *this;}
VerifyOutput& operator<<(const char* value){write(value);return *this;}
template<class T> requires std::is_floating_point_v<T>
VerifyOutput& operator<<(T value){
char local[128];
const char* format=fixed_ ? "%.*Lf" : "%.*Lg";
const int count=std::snprintf(local,sizeof(local),format,precision_,
static_cast<long double>(value));
if(count < 0)good_=false;
else if(static_cast<std::size_t>(count)< sizeof(local))
write(std::string_view(local,static_cast<std::size_t>(count)));
else{
std::vector<char> text(static_cast<std::size_t>(count)+ 1);
std::snprintf(text.data(),text.size(),format,precision_,static_cast<long double>(value));
write(std::string_view(text.data(),static_cast<std::size_t>(count)));
}
return *this;
}
};
inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
int main()
{
std::size_t steps{},length{};
verify_in >> steps >> length;
std::vector<std::uint32_t> multiplier(length);
for(auto &coefficient : multiplier)
{
verify_in >> coefficient;
}
const auto answer=sirkit::polynomial_differential_operator_power(
{0,1},{-1,0,1},sirkit::FormalPowerSeries(std::move(multiplier)),steps,steps + 2);
for(std::size_t i=0;i < answer.size();++i)
{
verify_out << answer[i] <<(i + 1 == answer.size()? '\n' : ' ');
}
}
