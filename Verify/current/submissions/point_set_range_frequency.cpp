#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 51cb3a70d7539dd977e98a49c8bd04af1091453dccc3d959b3b9a8ff7bb548b9
// Verify: https://judge.yosupo.jp/problem/point_set_range_frequency
// Submission: https://judge.yosupo.jp/submission/427336

// Library: DataStructure/Point_Set_Range_Frequency.cpp
// SPDX-License-Identifier: CC0-1.0 AND LicenseRef-SplitMix64-Public-Domain
// SplitMix64部分の提供条件は同梱HashMapの原本を参照。
// 参考（値別の操作列）: https://judge.yosupo.jp/submission/393918
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/point_set_range_frequency.md
//
// API一覧
// PointSetRangeFrequency: std::vectorを渡して要素型を推論できる。
// PointSetRangeFrequency<T>(values): 整数列で初期化する。O(n log(n+1))時間、O(n)領域。
// size(): 要素数を返す。O(1)。
// get(i): 添字iの値を返す。O(1)。
// set(i,value): 添字iの値を置き換える。O(log(n+1))。
// count(l,r,value): 半開区間[l,r)でのvalueの出現回数を返す。O(log(n+1))。
// 添字は0始まり。初期列にない値も指定できる。空区間の答えは0。
// PointSetRangeFrequencyOperation<T>::set(i,value) / count(l,r,value): 一括処理の点代入と照会。
// point_set_range_frequencies<T>(values,operations): すべての照会結果を入力順に返す。
// n+2q<=UINT32_MAX-2。期待O((n+q+1) log(n+2))時間、O(n+q+1)領域。添字と区間はオンライン版と同じ。
//
// [同梱のHashMap]
// [HashMap<Key,Val,Hasher,KeyEqual>]
// Flat table。検索・追加と次要素を探さない削除は期待償却O(1)。列キーのハッシュ計算は列長に比例する。
// 次iteratorを返す削除は空きバケットを走査し、最悪O(capacity)。返却iteratorを順に使う全削除はO(capacity)。
// 再配置・clear・swap・ムーブでiterator/参照は無効。eraseは対象だけを無効にする。
// Key/Valはコピー可能、またはvalue_typeのムーブ構築がnoexceptであること。
// Hasher/KeyEqualは同値なキーに同じハッシュ値を返し、格納中に規則を変えないこと。
// string_view等の借用キーは登録中、参照先の寿命と内容を保つ。削除後は参照先を解放できる。
// 再配置を伴う新規追加の引数には、本表の要素への参照を渡さず先にコピーする。
// HashMap(): 空の表を構築する。必要になるまで配列は確保しない。
// HashMap(n, hash, equal): n要素分を予約し、指定したハッシュ・同値判定で構築する。
// operator[](key): 未登録ならVal{}で追加し、値の参照を返す。
// find(key): 対応するiteratorを返す。未登録はend()。const版は変更できない。
// contain(key)/contains(key): 登録済みならtrueを返す。追加はしない。
// count(key): 登録済みなら1、未登録なら0を返す。
// at(key): 値の参照を返す。未登録はout_of_range。const版は変更できない。
// insert({key, value})/emplace(key, value): 未登録なら追加し、対応するiteratorを返す。
// try_emplace(key, args...): 未登録時だけ値を構築し、{iterator, 追加の有無}を返す。
// insert_or_assign(key, value): 追加または上書きし、{iterator, 追加の有無}を返す。
// get_or_default(key, fallback): 登録値またはfallbackのコピーを返す。追加はしない。
// erase(it, next=true): 対象を削除し次のiteratorを返す。false指定ならend()。
// erase(key): キーを削除し、次のiteratorを返す。未登録・erase(end())はend()。
// erase(key, next): falseなら次要素を探さず削除してend()、trueならerase(key)と同じ。
// begin()/end()/cbegin()/cend(): 格納要素を順序不定で列挙する。キーは変更できない。
// 空表のbeginはO(1)、それ以外は先頭要素まで走査。全列挙はO(C)、C=バケット数、N=登録数。
// size()/empty(): 登録数・空かどうかをO(1)で返す。
// clear(): 全要素を破棄し容量を再利用。O(C)、要素も墓石もなければO(1)。
// reserve(n): n要素分を予約し縮小しない。予約済みはO(1)、再配置は期待O(C+C')。
// rehash(n): nバケット以上・登録数に足りる容量C'へ再配置し墓石を除く。期待O(C+C')。
// 再配置の最悪時間は衝突によりO(C+C'+N^2)。ハッシュ・要素操作をO(1)とした費用。
// capacity()/load_factor(): バケット数・使用率をO(1)で返す。
// swap(other): 内容とハッシュ・同値判定を交換する。コピーは独立した複製。
// swapはHasher/KeyEqualのswapが例外を送出しないことを要求する。
//
// [GenericHash]
// GenericHash(): 実行時に選んだ種で構築する。同じオブジェクトでは結果は一定。
// GenericHash(seed): 指定した種で構築する。std::hash対応型の結果はその実装にも依存する。
// operator()(x): 整数・列挙・浮動小数・tuple・range・std::hash対応型を再帰的にハッシュ化する。
// unorderedコンテナの要素順は無視する。独自の同値関係には対応するHasherも用意する。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
#include <emmintrin.h>
#endif
#include <array>
#include <numeric>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GENERIC_HASH_DEFINED
#define SIRKIT_GENERIC_HASH_DEFINED
struct GenericHash {
private:
    std::uint64_t seed_;
    static constexpr std::uint64_t mix(std::uint64_t x) noexcept {
        x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
        x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
        return x ^ (x >> 31);
    }
    template <class> static constexpr bool dependent_false = false;
    template <class T> static constexpr bool integral_pair = requires (const T& value) {
        value.first; value.second;
        requires std::is_integral_v<std::remove_cvref_t<decltype(value.first)>>;
        requires std::is_integral_v<std::remove_cvref_t<decltype(value.second)>>;
    };
    template <class T>
    std::uint64_t raw(const T& value) const {
        using U = std::remove_cvref_t<T>;
        if constexpr (std::is_integral_v<U>) {
            static_assert(sizeof(U) <= sizeof(std::uint64_t), "GenericHash: integer exceeds 64 bits");
            return static_cast<std::uint64_t>(value);
        } else if constexpr (std::is_enum_v<U>) {
            return static_cast<std::uint64_t>(static_cast<std::underlying_type_t<U>>(value));
        } else if constexpr (requires { typename std::tuple_size<U>::type; }) {
            std::uint64_t result = seed_;
            std::apply([&](const auto&... elements) {
                ((result = result * UINT64_C(11995408973635179863) + raw(elements)), ...);
            }, value);
            return mix(result ^ std::tuple_size_v<U>);
        } else if constexpr (requires { typename U::hasher; typename U::key_equal; std::begin(value); std::end(value); }) {
            // 同じ要素集合は列挙順にかかわらず同じ値になる。
            std::uint64_t sum = 0, second = 0, count = 0;
            for (const auto& element : value) {
                const auto h = mix(raw(element) + seed_);
                sum += h;
                second += h * h;
                ++count;
            }
            return mix(sum ^ std::rotl(second, 23) ^ count);
        } else if constexpr (requires { { std::hash<U>{}(value) } -> std::convertible_to<std::size_t>; }) {
            // 浮動小数の+0/-0もstd::hashに従い等しい値にする。
            return static_cast<std::uint64_t>(std::hash<U>{}(value));
        } else if constexpr (requires { std::begin(value); std::end(value); }) {
            std::uint64_t result = seed_, count = 0;
            for (const auto& element : value) {
                result = result * UINT64_C(11995408973635179863) + raw(element);
                ++count;
            }
            return mix(result ^ count);
        } else {
            static_assert(dependent_false<U>, "GenericHash: provide std::hash or a custom Hasher for this key");
        }
    }
public:
    GenericHash() : GenericHash(static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count())) {}
    explicit constexpr GenericHash(std::uint64_t seed) noexcept : seed_(mix(seed) | 1) {}
    template <class T>
    std::uint64_t operator()(const T& value) const noexcept(
        std::is_integral_v<T> || std::is_enum_v<T> || integral_pair<T>) {
        using U = std::remove_cvref_t<T>;
        if constexpr (std::is_integral_v<U> || std::is_enum_v<U>) {
            return (raw(value) ^ seed_) * UINT64_C(11995408973635179863);
        } else if constexpr (integral_pair<U>) {
            return (raw(value.first) ^ seed_) * UINT64_C(11995408973635179863) +
                   (raw(value.second) ^ seed_) * UINT64_C(10150724397891781847);
        } else return raw(value) * seed_;
    }
};
#endif

#ifndef SIRKIT_HASH_CAPACITY_DEFINED
#define SIRKIT_HASH_CAPACITY_DEFINED
namespace detail {
inline void CheckHashCapacity(std::size_t requested, std::size_t maximum, const char* message) {
    if (requested > maximum) throw std::length_error(message);
}
}
#endif

#ifndef SIRKIT_HASH_MAP_DEFINED
#define SIRKIT_HASH_MAP_DEFINED
template <class Key, class Val, class Hasher = GenericHash, class KeyEqual = std::equal_to<Key>>
class HashMap {
public:
    using key_type = Key;
    using mapped_type = Val;
    using value_type = std::pair<const Key, Val>;
    using Data = value_type;
    using size_type = std::size_t;
private:
    // 自明にコピー・破棄できる型は、GCCのx86では登録時に構築する。
    // 構築に失敗しうる型はoptionalで未構築状態を管理する。
#if defined(__GNUC__) && !defined(__clang__) && (defined(__x86_64__) || defined(__i386__))
    union CompactSlot {
        value_type value;
        CompactSlot() noexcept {}
        value_type& operator*() noexcept { return value; }
        const value_type& operator*() const noexcept { return value; }
        value_type* operator->() noexcept { return std::addressof(value); }
        const value_type* operator->() const noexcept { return std::addressof(value); }
        template <class... Args> void emplace(Args&&... args) {
            value_type next(std::forward<Args>(args)...);
            std::construct_at(std::addressof(value), std::move(next));
        }
        void reset() noexcept {} // 自明な破棄なので、削除状態だけをstate_で変更する。
    };
#else
    struct CompactSlot {
        value_type value{};
        value_type& operator*() noexcept { return value; }
        const value_type& operator*() const noexcept { return value; }
        value_type* operator->() noexcept { return std::addressof(value); }
        const value_type* operator->() const noexcept { return std::addressof(value); }
        template <class... Args> void emplace(Args&&... args) {
            value_type next(std::forward<Args>(args)...);
            std::destroy_at(std::addressof(value));
            std::construct_at(std::addressof(value), std::move(next));
        }
        void reset() noexcept {} // 自明な破棄なので、削除状態だけをstate_で変更する。
    };
#endif
    using Slot = std::conditional_t<
        std::is_nothrow_default_constructible_v<value_type> &&
        std::is_nothrow_move_constructible_v<value_type> &&
        std::is_trivially_copy_constructible_v<value_type> &&
        std::is_trivially_destructible_v<value_type>, CompactSlot, std::optional<value_type>>;
    static_assert(std::is_copy_constructible_v<value_type> ||
                  std::is_nothrow_move_constructible_v<value_type>,
                  "HashMap: entries must be copyable or nothrow movable");
    static_assert(std::is_copy_constructible_v<Hasher> && std::is_copy_constructible_v<KeyEqual> &&
                  std::is_nothrow_swappable_v<Hasher> && std::is_nothrow_swappable_v<KeyEqual>,
                  "HashMap: Hasher and KeyEqual must be copyable and nothrow swappable");
    std::vector<Slot> slots_;
    std::vector<std::uint8_t> state_; // 0=空、1=登録済み、2=削除済み
    size_type size_ = 0, occupied_ = 0;
    unsigned shift_ = 64;
    [[no_unique_address]] Hasher hash_;
    [[no_unique_address]] KeyEqual equal_;
#ifndef SKIP_RUNTIME_CHECKS
    size_type generation_ = 0;
#endif
    void invalidate() noexcept {
#ifndef SKIP_RUNTIME_CHECKS
        ++generation_;
#endif
    }
    size_type max_capacity() const noexcept {
        return std::bit_floor(std::min(slots_.max_size(), state_.max_size()));
    }
    static size_type threshold(size_type capacity) noexcept { return capacity == 0 ? 0 : (capacity - 1) / 2; }
    // 戻り値から整数への変換も、再配置で要素を移動してよいかの判定に含める。
    static constexpr bool kNothrowHash = noexcept(
        static_cast<std::uint64_t>(std::declval<const Hasher&>()(std::declval<const Key&>())));
    size_type bucket(const Key& key, unsigned shift) const noexcept(kNothrowHash) {
        const auto h = static_cast<std::uint64_t>(hash_(key));
        if constexpr (std::is_same_v<Hasher, GenericHash>) return static_cast<size_type>(h >> shift);
        else return static_cast<size_type>((h * UINT64_C(11995408973635179863)) >> shift);
    }
    size_type locate(const Key& key) const {
        if (slots_.empty()) return 0;
        size_type p = bucket(key, shift_);
        while (state_[p] == 1) {
            if (equal_(slots_[p]->first, key)) return p;
            p = (p + 1) & (slots_.size() - 1);
        }
        if (state_[p] == 0) return slots_.size();
        while (state_[p]) {
            if constexpr (std::is_same_v<Slot, CompactSlot> && std::is_integral_v<Key> &&
                          (std::is_same_v<KeyEqual, std::equal_to<Key>> ||
                           std::is_same_v<KeyEqual, std::equal_to<void>>)) {
                if (equal_(slots_[p]->first, key)) return state_[p] == 1 ? p : slots_.size();
            } else if (state_[p] == 1 && equal_(slots_[p]->first, key)) return p;
            p = (p + 1) & (slots_.size() - 1);
        }
        return slots_.size();
    }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
    // 単純な型の再配置で、登録状態を16バケットずつ判定する。
    void rebuild_simd(size_type capacity) {
        std::vector<Slot> next(capacity);
#if defined(__GNUC__) && !defined(__clang__) && (defined(__x86_64__) || defined(__i386__))
        // 値の構築前に領域を一定間隔で書き、ランダムな初回書き込みの負担を抑える。
        if constexpr (std::is_same_v<Slot, CompactSlot>) {
            if (capacity >= 256) {
                constexpr size_type stride = std::max(size_type{1}, size_type{4096} / sizeof(Slot));
                for (size_type i = 0; i < capacity; i += stride)
                    *reinterpret_cast<volatile unsigned char*>(std::addressof(next[i])) = 0;
            }
        }
#endif
        std::vector<std::uint8_t> state(capacity, 0);
        const auto shift = static_cast<unsigned>(64 - std::countr_zero(capacity));
        const auto live = _mm_set1_epi8(1);
        for (size_type base = 0; base < slots_.size(); base += 16) {
            const auto states = _mm_loadu_si128(reinterpret_cast<const __m128i*>(state_.data() + base));
            unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi8(states, live)));
            while (mask) {
                const size_type i = base + std::countr_zero(mask);
                size_type p = bucket(slots_[i]->first, shift);
                while (state[p]) p = (p + 1) & (capacity - 1);
                next[p].emplace(std::as_const(*slots_[i])); // 自明なコピーなので、hashが投げても元の値を保つ。
                state[p] = 1;
                mask &= mask - 1;
            }
        }
        slots_.swap(next);
        state_.swap(state);
        occupied_ = size_;
        shift_ = shift;
        invalidate();
    }
#endif
    void rebuild(size_type capacity) {
        detail::CheckHashCapacity(capacity, max_capacity(), "HashMap: capacity overflow");
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
        if constexpr (std::is_same_v<Slot, CompactSlot>) {
            if (slots_.size() >= 64) { rebuild_simd(capacity); return; }
        }
#endif
        std::vector<Slot> next(capacity);
#if defined(__GNUC__) && !defined(__clang__) && (defined(__x86_64__) || defined(__i386__))
        // 値の構築前に領域を一定間隔で書き、ランダムな初回書き込みの負担を抑える。
        if constexpr (std::is_same_v<Slot, CompactSlot>) {
            if (capacity >= 256) {
                constexpr size_type stride = std::max(size_type{1}, size_type{4096} / sizeof(Slot));
                for (size_type i = 0; i < capacity; i += stride)
                    *reinterpret_cast<volatile unsigned char*>(std::addressof(next[i])) = 0;
            }
        }
#endif
        std::vector<std::uint8_t> state(capacity, 0);
        const auto shift = static_cast<unsigned>(64 - std::countr_zero(capacity));
        if constexpr (std::is_nothrow_move_constructible_v<value_type> && kNothrowHash) {
            for (size_type i = 0; i < slots_.size(); ++i) {
                if (state_[i] != 1) continue;
                size_type p = bucket(slots_[i]->first, shift);
                while (state[p]) p = (p + 1) & (capacity - 1);
                next[p].emplace(std::move(*slots_[i]));
                state[p] = 1;
            }
        } else {
            // 例外を送出しうるハッシュは、移動を始める前に全移動先を計算する。
            std::vector<std::pair<size_type, size_type>> positions;
            positions.reserve(size_);
            for (size_type i = 0; i < slots_.size(); ++i) {
                if (state_[i] != 1) continue;
                size_type p = bucket(slots_[i]->first, shift);
                while (state[p]) p = (p + 1) & (capacity - 1);
                state[p] = 1;
                positions.emplace_back(i, p);
            }
            for (const auto& [old, dest] : positions) {
                if constexpr (std::is_nothrow_move_constructible_v<value_type>)
                    next[dest].emplace(std::move(*slots_[old]));
                else next[dest].emplace(std::as_const(*slots_[old]));
            }
        }
        slots_.swap(next);
        state_.swap(state);
        occupied_ = size_;
        shift_ = shift;
        invalidate();
    }
    size_type insertion_slot(const Key& key) {
        if (slots_.empty()) rebuild(8);
        size_type p = bucket(key, shift_), first_deleted = slots_.size();
        while (state_[p]) {
            if constexpr (std::is_same_v<Slot, CompactSlot> && std::is_integral_v<Key> &&
                          (std::is_same_v<KeyEqual, std::equal_to<Key>> ||
                           std::is_same_v<KeyEqual, std::equal_to<void>>)) {
                // 外部参照のない整数と標準比較だけ、同値キーの墓石で止める。
                if (equal_(slots_[p]->first, key)) return p;
            } else if (state_[p] == 1 && equal_(slots_[p]->first, key)) return p;
            if (state_[p] == 2 && first_deleted == slots_.size()) first_deleted = p;
            p = (p + 1) & (slots_.size() - 1);
        }
        if (size_ == threshold(slots_.size())) {
            detail::CheckHashCapacity(slots_.size(), max_capacity() / 2, "HashMap: capacity overflow");
            rebuild(slots_.size() * 2);
            return insertion_slot(key);
        }
        if (first_deleted != slots_.size()) return first_deleted;
        if (occupied_ == threshold(slots_.size())) {
            rebuild(slots_.size());
            return insertion_slot(key);
        }
        return p;
    }
    void mark_inserted(size_type p) noexcept {
        if (state_[p] == 0) ++occupied_;
        state_[p] = 1;
        ++size_;
    }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
    size_type next_live(size_type p) const noexcept {
        const auto capacity = state_.size();
        if (capacity - p >= 4) {
            if (state_[p] == 1) return p;
            if (state_[p+1] == 1) return p+1;
            if (state_[p+2] == 1) return p+2;
            if (state_[p+3] == 1) return p+3;
            p += 4;
        }
        const auto live = _mm_set1_epi8(1);
        while (capacity - p >= 16) {
            const auto states = _mm_loadu_si128(reinterpret_cast<const __m128i*>(state_.data()+p));
            const unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi8(states,live)));
            if (mask) return p + std::countr_zero(mask);
            p += 16;
        }
        while (p < capacity && state_[p] != 1) ++p;
        return p;
    }
    size_type previous_live(size_type p) const noexcept {
        if (p >= 4) {
            if (state_[p-1] == 1) return p-1;
            if (state_[p-2] == 1) return p-2;
            if (state_[p-3] == 1) return p-3;
            if (state_[p-4] == 1) return p-4;
            p -= 4;
        }
        const auto live = _mm_set1_epi8(1);
        while (p >= 16) {
            const auto states = _mm_loadu_si128(reinterpret_cast<const __m128i*>(state_.data()+p-16));
            const unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi8(states,live)));
            if (mask) return p - 16 + std::bit_width(mask) - 1;
            p -= 16;
        }
        while (p != 0) { --p; if (state_[p] == 1) return p; }
        return state_.size();
    }
#endif
public:
    template <bool Const>
    class BasicIterator {
        friend class HashMap;
        template <bool> friend class BasicIterator;
        using Owner = std::conditional_t<Const, const HashMap, HashMap>;
        Owner* owner_ = nullptr;
        size_type index_ = 0;
#ifndef SKIP_RUNTIME_CHECKS
        size_type generation_ = 0;
#endif
        BasicIterator(Owner* owner, size_type index) noexcept : owner_(owner), index_(index) {
#ifndef SKIP_RUNTIME_CHECKS
            generation_ = owner->generation_;
#endif
        }
        void check(bool element) const {
#ifndef SKIP_RUNTIME_CHECKS
            if (!owner_ || generation_ != owner_->generation_ || index_ > owner_->slots_.size() ||
                (element && index_ == owner_->slots_.size()) ||
                (index_ < owner_->slots_.size() && owner_->state_[index_] != 1))
                throw std::out_of_range("HashMap: invalid iterator");
#else
            (void)element;
#endif
        }
    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using iterator_concept = std::bidirectional_iterator_tag;
        using value_type = typename HashMap::value_type;
        using difference_type = std::ptrdiff_t;
        using reference = std::conditional_t<Const, const value_type&, value_type&>;
        using pointer = std::conditional_t<Const, const value_type*, value_type*>;
        BasicIterator() noexcept = default;
        template <bool Other> requires (Const && !Other)
        BasicIterator(const BasicIterator<Other>& other) noexcept : owner_(other.owner_), index_(other.index_) {
#ifndef SKIP_RUNTIME_CHECKS
            generation_ = other.generation_;
#endif
        }
        reference operator*() const { check(true); return *owner_->slots_[index_]; }
        pointer operator->() const { return std::addressof(operator*()); }
        BasicIterator& operator++() {
            check(true);
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
            if constexpr (!std::is_same_v<Slot, CompactSlot>) {
                index_ = owner_->next_live(index_ + 1);
                return *this;
            }
#endif
            do { ++index_; } while (index_ < owner_->slots_.size() && owner_->state_[index_] != 1);
            return *this;
        }
        BasicIterator operator++(int) { auto copy = *this; ++*this; return copy; }
        BasicIterator& operator--() {
            check(false);
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
            if constexpr (!std::is_same_v<Slot, CompactSlot>) {
                const auto p = owner_->previous_live(index_);
                if (p != owner_->slots_.size()) { index_ = p; return *this; }
#ifndef SKIP_RUNTIME_CHECKS
                throw std::out_of_range("HashMap: iterator before begin");
#else
                index_ = 0;
                return *this;
#endif
            }
#endif
            auto p = index_;
            while (p != 0) { --p; if (owner_->state_[p] == 1) { index_ = p; return *this; } }
#ifndef SKIP_RUNTIME_CHECKS
            throw std::out_of_range("HashMap: iterator before begin");
#else
            index_ = 0;
            return *this;
#endif
        }
        BasicIterator operator--(int) { auto copy = *this; --*this; return copy; }
        template <bool Other> bool operator==(const BasicIterator<Other>& other) const noexcept {
            return owner_ == other.owner_ && index_ == other.index_;
        }
    };
    using iterator = BasicIterator<false>;
    using const_iterator = BasicIterator<true>;
    using itr = iterator;

    HashMap() = default;
    explicit HashMap(size_type expected, Hasher hash = {}, KeyEqual equal = {})
        : hash_(std::move(hash)), equal_(std::move(equal)) { reserve(expected); }
    HashMap(const HashMap&) = default;
    HashMap(HashMap&& other) noexcept(std::is_nothrow_copy_constructible_v<Hasher> &&
                                    std::is_nothrow_copy_constructible_v<KeyEqual> &&
                                    std::is_nothrow_swappable_v<Hasher> &&
                                    std::is_nothrow_swappable_v<KeyEqual>)
        : hash_(std::as_const(other.hash_)), equal_(std::as_const(other.equal_)) { swap(other); }
    HashMap& operator=(HashMap other) { swap(other); return *this; }
    void swap(HashMap& other) noexcept(std::is_nothrow_swappable_v<Hasher> && std::is_nothrow_swappable_v<KeyEqual>) {
        static_assert(std::is_nothrow_swappable_v<Hasher> && std::is_nothrow_swappable_v<KeyEqual>,
                      "HashMap: Hasher and KeyEqual must be nothrow swappable");
        using std::swap;
        swap(hash_, other.hash_); swap(equal_, other.equal_);
        slots_.swap(other.slots_); state_.swap(other.state_);
        swap(size_, other.size_); swap(occupied_, other.occupied_); swap(shift_, other.shift_);
        invalidate(); other.invalidate();
    }
    iterator begin() noexcept {
        if (size_ == 0) return end();
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
        if constexpr (!std::is_same_v<Slot, CompactSlot>) return iterator(this,next_live(0));
#endif
        size_type p = 0; while (state_[p] != 1) ++p;
        return iterator(this, p);
    }
    const_iterator begin() const noexcept {
        if (size_ == 0) return end();
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
        if constexpr (!std::is_same_v<Slot, CompactSlot>) return const_iterator(this,next_live(0));
#endif
        size_type p = 0; while (state_[p] != 1) ++p;
        return const_iterator(this, p);
    }
    iterator end() noexcept { return iterator(this, slots_.size()); }
    const_iterator end() const noexcept { return const_iterator(this, slots_.size()); }
    const_iterator cbegin() const noexcept { return begin(); }
    const_iterator cend() const noexcept { return end(); }
    iterator find(const Key& key) { return iterator(this, locate(key)); }
    const_iterator find(const Key& key) const { return const_iterator(this, locate(key)); }
    bool contains(const Key& key) const { return locate(key) != slots_.size(); }
    bool contain(const Key& key) const { return contains(key); }
    int count(const Key& key) const { return contains(key) ? 1 : 0; }
    size_type size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    size_type capacity() const noexcept { return slots_.size(); }
    double load_factor() const noexcept { return slots_.empty() ? 0.0 : static_cast<double>(size_) / slots_.size(); }
    Val& at(const Key& key) {
        const auto p = locate(key);
        if (p == slots_.size()) throw std::out_of_range("HashMap::at: missing key");
        return slots_[p]->second;
    }
    const Val& at(const Key& key) const {
        const auto p = locate(key);
        if (p == slots_.size()) throw std::out_of_range("HashMap::at: missing key");
        return slots_[p]->second;
    }
    Val get_or_default(const Key& key, Val fallback = Val{}) const {
        const auto p = locate(key);
        return p == slots_.size() ? std::move(fallback) : slots_[p]->second;
    }
    template <class... Args>
    std::pair<iterator, bool> try_emplace(const Key& key, Args&&... args) {
        const auto p = insertion_slot(key);
        if (state_[p] == 1) return {iterator(this, p), false};
        slots_[p].emplace(std::piecewise_construct, std::forward_as_tuple(key),
                          std::forward_as_tuple(std::forward<Args>(args)...));
        mark_inserted(p);
        return {iterator(this, p), true};
    }
    Val& operator[](const Key& key) { return try_emplace(key).first->second; }
    iterator insert(const value_type& entry) { return try_emplace(entry.first, entry.second).first; }
    iterator insert(value_type&& entry) { return try_emplace(entry.first, std::move(entry.second)).first; }
    iterator emplace(const Key& key, const Val& value) { return try_emplace(key, value).first; }
    template <class V>
    std::pair<iterator, bool> insert_or_assign(const Key& key, V&& value) {
        auto result = try_emplace(key, std::forward<V>(value));
        if (!result.second) result.first->second = std::forward<V>(value);
        return result;
    }
    iterator erase(const_iterator it, bool get_next = true) {
#ifndef SKIP_RUNTIME_CHECKS
        if (it.owner_ != this || it.generation_ != generation_ || it.index_ > slots_.size())
            throw std::out_of_range("HashMap::erase: foreign or stale iterator");
#endif
        if (it.index_ == slots_.size()) return end();
#ifndef SKIP_RUNTIME_CHECKS
        if (state_[it.index_] != 1)
            throw std::out_of_range("HashMap::erase: invalid iterator");
#endif
        const auto p = it.index_;
        slots_[p].reset(); state_[p] = 2; --size_;
        if (!get_next) return end();
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__x86_64__) || defined(__i386__)) && defined(__GNUC__) && !defined(__clang__)
        if constexpr (!std::is_same_v<Slot, CompactSlot>) return iterator(this,next_live(p+1));
#endif
        auto next = p;
        do { ++next; } while (next < slots_.size() && state_[next] != 1);
        return iterator(this, next);
    }
    iterator erase(iterator it, bool get_next = true) { return erase(const_iterator(it), get_next); }
    iterator erase(const Key& key) { return erase(find(key)); }
    iterator erase(const Key& key, bool get_next) { return erase(find(key), get_next); }
    void clear() noexcept {
        if (occupied_ == 0) { invalidate(); return; }
        for (size_type i = 0; i < slots_.size(); ++i) if (state_[i] == 1) slots_[i].reset();
        std::fill(state_.begin(), state_.end(), std::uint8_t{0});
        size_ = occupied_ = 0; invalidate();
    }
    void reserve(size_type count) {
        if (count <= threshold(slots_.size())) return;
        if (count > threshold(max_capacity())) throw std::length_error("HashMap::reserve: capacity overflow");
        size_type capacity = 8;
        while (count > threshold(capacity)) capacity *= 2;
        rebuild(capacity);
    }
    void rehash(size_type requested) {
        if (requested > max_capacity()) throw std::length_error("HashMap::rehash: capacity overflow");
        size_type capacity = 8;
        while (requested > capacity || size_ > threshold(capacity)) capacity *= 2;
        rebuild(capacity);
    }
};
#endif

#ifndef SIRKIT_POINT_SET_RANGE_FREQUENCY_DEFINED
#define SIRKIT_POINT_SET_RANGE_FREQUENCY_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckPointSetRangeFrequencySize(std::size_t size, std::size_t limit)
{
    if (size > limit)
    {
        throw std::length_error("PointSetRangeFrequency: too many values");
    }
}
} // namespace detail

template <std::integral T = std::int64_t>
class PointSetRangeFrequency
{
public:
    explicit PointSetRangeFrequency(std::span<const T> values)
    {
        // 添字0は空ノード。添字i+1は列の要素iに対応する。
        /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckPointSetRangeFrequencySize(values.size(), std::numeric_limits<Index>::max() - 1);
        nodes_.reserve(values.size() + 1);
        nodes_.emplace_back();
        for (const auto value : values)
        {
            nodes_.emplace_back(value);
        }

        std::vector<Index> order(values.size());
        std::iota(order.begin(), order.end(), Index{1});
        std::sort(order.begin(), order.end(), [this](Index a, Index b)
                  {
                      return Less(a, b);
                  });
        root_ = Build(order);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return nodes_.size() - static_cast<std::size_t>(!nodes_.empty());
    }

    [[nodiscard]] T get(std::size_t i) const
    {
        CheckIndex(i);
        return nodes_[i + 1].value;
    }

    void set(std::size_t i, T value)
    {
        CheckIndex(i);
        const auto item = static_cast<Index>(i + 1);
        auto &node = nodes_[item];
        if (node.value == value)
        {
            return;
        }

        root_ = Erase(root_, item);
        node = Node{value, 0, 0, 1, 1};
        root_ = Insert(root_, item);
    }

    [[nodiscard]] std::size_t count(std::size_t left, std::size_t right, T value) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("PointSetRangeFrequency: invalid range");
        }
#endif
        if (left == right)
        {
            return 0;
        }
        auto root = root_;
        while (root != 0)
        {
            const auto &node = nodes_[root];
            const std::size_t index = root - 1;
            if (node.value < value || (node.value == value && index < left))
            {
                root = node.right;
            }
            else if (node.value > value || index >= right)
            {
                root = node.left;
            }
            else
            {
                return 1 + nodes_[node.left].count - Rank(node.left, value, left) + Rank(node.right, value, right);
            }
        }
        return 0;
    }

private:
    using Index = std::uint32_t;

    struct Node
    {
        T value{};
        Index left = 0, right = 0, count = 0, height = 0;
    };

    std::vector<Node> nodes_;
    Index root_ = 0;

    void CheckIndex(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("PointSetRangeFrequency: invalid index");
        }
#else
        (void)i;
#endif
    }

    bool Less(Index a, Index b) const
    {
        const auto a_value = nodes_[a].value;
        const auto b_value = nodes_[b].value;
        return a_value < b_value || (a_value == b_value && a < b);
    }

    void Pull(Index root)
    {
        auto &node = nodes_[root];
        const auto &left = nodes_[node.left];
        const auto &right = nodes_[node.right];
        node.count = left.count + right.count + 1;
        node.height = std::max(left.height, right.height) + 1;
    }

    Index RotateLeft(Index root)
    {
        auto &node = nodes_[root];
        const auto pivot = node.right;
        node.right = nodes_[pivot].left;
        nodes_[pivot].left = root;
        Pull(root);
        Pull(pivot);
        return pivot;
    }

    Index RotateRight(Index root)
    {
        auto &node = nodes_[root];
        const auto pivot = node.left;
        node.left = nodes_[pivot].right;
        nodes_[pivot].right = root;
        Pull(root);
        Pull(pivot);
        return pivot;
    }

    Index Balance(Index root)
    {
        Pull(root);
        auto &node = nodes_[root];
        const auto &left = nodes_[node.left];
        const auto &right = nodes_[node.right];
        if (left.height > right.height + 1)
        {
            if (nodes_[left.right].height > nodes_[left.left].height)
            {
                node.left = RotateLeft(node.left);
            }
            return RotateRight(root);
        }
        if (right.height > left.height + 1)
        {
            if (nodes_[right.left].height > nodes_[right.right].height)
            {
                node.right = RotateRight(node.right);
            }
            return RotateLeft(root);
        }
        return root;
    }

    Index Build(std::span<const Index> order)
    {
        if (order.empty())
        {
            return 0;
        }
        const auto middle = order.size() / 2;
        const auto root = order[middle];
        nodes_[root].left = Build(order.first(middle));
        nodes_[root].right = Build(order.subspan(middle + 1));
        Pull(root);
        return root;
    }

    Index Insert(Index root, Index item)
    {
        if (root == 0)
        {
            return item;
        }
        auto &node = nodes_[root];
        if (Less(item, root))
        {
            node.left = Insert(node.left, item);
        }
        else
        {
            node.right = Insert(node.right, item);
        }
        return Balance(root);
    }

    Index ExtractMinimum(Index root, Index &minimum)
    {
        auto &node = nodes_[root];
        if (node.left == 0)
        {
            minimum = root;
            return node.right;
        }
        node.left = ExtractMinimum(node.left, minimum);
        return Balance(root);
    }

    Index Erase(Index root, Index item)
    {
        auto &node = nodes_[root];
        if (root == item)
        {
            if (node.left == 0)
            {
                return node.right;
            }
            if (node.right == 0)
            {
                return node.left;
            }

            Index successor = 0;
            const auto new_right = ExtractMinimum(node.right, successor);
            nodes_[successor].left = node.left;
            nodes_[successor].right = new_right;
            return Balance(successor);
        }
        if (Less(item, root))
        {
            node.left = Erase(node.left, item);
        }
        else
        {
            node.right = Erase(node.right, item);
        }
        return Balance(root);
    }

    // (value, bound) より小さい (値,添字) の組を数える。
    std::size_t Rank(Index root, T value, std::size_t bound) const
    {
        std::size_t result = 0;
        while (root != 0)
        {
            const auto &node = nodes_[root];
            if (node.value < value || (node.value == value && root - 1 < bound))
            {
                result += nodes_[node.left].count + 1;
                root = node.right;
            }
            else
            {
                root = node.left;
            }
        }
        return result;
    }
};

template <std::integral T, class Allocator>
PointSetRangeFrequency(const std::vector<T, Allocator> &)
    -> PointSetRangeFrequency<T>;

template <std::integral T>
struct PointSetRangeFrequencyOperation
{
    std::size_t left, right;
    T value;
    bool is_assignment;

    static constexpr PointSetRangeFrequencyOperation set(std::size_t position, T value) noexcept
    {
        return {position, 0, value, true};
    }

    static constexpr PointSetRangeFrequencyOperation count(std::size_t left, std::size_t right, T value) noexcept
    {
        return {left, right, value, false};
    }
};

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
using PointFrequencyIndex = std::uint32_t;
inline constexpr auto kPointFrequencyInsert = std::numeric_limits<PointFrequencyIndex>::max();
inline constexpr auto kPointFrequencyErase = kPointFrequencyInsert - 1;

struct PointFrequencyEvent
{
    PointFrequencyIndex first, last, answer;

    [[nodiscard]] bool is_query() const noexcept { return answer < kPointFrequencyErase; }
};

class PointFrequencyBits
{
public:
    explicit PointFrequencyBits(std::size_t size) : words_(size / 64 + 1), tree_(words_.size() + 1) {}

    // 照会が多ければ、各ワードの手前の個数を直接引けるようにする。
    bool initialize(std::span<const PointFrequencyEvent> &events)
    {
        if (events.size() < words_.size())
        {
            return false;
        }
        const auto first = std::find_if(events.begin(), events.end(), [](const auto &event)
        {
            return event.answer != kPointFrequencyInsert;
        });
        const auto initial = static_cast<std::size_t>(first - events.begin());
        const auto remaining = events.subspan(initial);
        // 末尾までの書き換え量を操作数の定数倍に制限する。
        const auto budget = 64ULL * remaining.size() / words_.size();
        std::size_t changes = 0;
        bool prefix = true;
        for (const auto &event : remaining)
        {
            if (!event.is_query() && ++changes > budget)
            {
                prefix = false;
                break;
            }
        }
        if (!prefix && initial < words_.size())
        {
            return false;
        }
        for (const auto &event : events.first(initial))
        {
            words_[event.first / 64] |= mask(event.first);
        }
        events = remaining;
        if (prefix)
        {
            for (std::size_t i = 1; i < tree_.size(); ++i)
            {
                tree_[i] = tree_[i - 1] + std::popcount(words_[i - 1]);
            }
            return true;
        }
        // 挿入が十分続くので、ワードごとの個数から Fenwick 木を線形構築する。
        for (std::size_t i = 1; i < tree_.size(); ++i)
        {
            tree_[i] += std::popcount(words_[i - 1]);
            const auto parent = i + (i & -i);
            if (parent < tree_.size())
            {
                tree_[parent] += tree_[i];
            }
        }
        return false;
    }

    void run_prefix(std::span<const PointFrequencyEvent> remaining, std::vector<PointFrequencyIndex> &answers)
    {
        for (const auto &event : remaining)
        {
            if (event.is_query())
            {
                answers[event.answer] = tree_[event.last / 64] - tree_[event.first / 64]
                                        + partial(event.last) - partial(event.first);
            }
            else
            {
                const auto word = event.first / 64;
                words_[word] ^= mask(event.first);
                const auto delta = event.answer == kPointFrequencyInsert ? 1U : -1U;
                for (std::size_t i = word + 1; i < tree_.size(); ++i)
                {
                    tree_[i] += delta;
                }
            }
        }
    }

    void change(PointFrequencyIndex position, bool insert)
    {
        const std::size_t word = position / 64;
        words_[word] ^= mask(position);
        for (auto i = word + 1; i < tree_.size(); i += i & -i)
        {
            tree_[i] += insert ? PointFrequencyIndex{1} : PointFrequencyIndex(-1);
        }
    }

    [[nodiscard]] PointFrequencyIndex count(PointFrequencyIndex left, PointFrequencyIndex right) const
    {
        auto result = static_cast<PointFrequencyIndex>(partial(right) - partial(left));
        left /= 64;
        right /= 64;
        for (; right != 0; right &= right - 1)
        {
            result += tree_[right];
        }
        for (; left != 0; left &= left - 1)
        {
            result -= tree_[left];
        }
        return result;
    }

    void clear_touched(std::span<const PointFrequencyEvent> events)
    {
        if (events.size() >= words_.size() / 8)
        {
            std::ranges::fill(words_, 0);
            std::ranges::fill(tree_, 0);
            return;
        }
        // Every position that was ever set occurs in an insertion event.
        // Repeatedly clearing the affected Fenwick cells is harmless.
        for (const auto &event : events)
        {
            if (event.answer == kPointFrequencyInsert)
            {
                const auto word = event.first / 64;
                words_[word] = 0;
                for (std::size_t i = word + 1; i < tree_.size(); i += i & -i)
                {
                    tree_[i] = 0;
                }
            }
        }
    }

private:
    static std::uint64_t mask(PointFrequencyIndex position) noexcept
    {
        return std::uint64_t{1} << (position % 64);
    }

    int partial(PointFrequencyIndex position) const noexcept
    {
        return std::popcount(words_[position / 64] & (mask(position) - 1));
    }

    std::vector<std::uint64_t> words_;
    std::vector<PointFrequencyIndex> tree_;
};

inline void PointFrequencyRun(std::span<const PointFrequencyEvent> events, std::vector<PointFrequencyIndex> &answers,
                              PointFrequencyBits &bits)
{
    constexpr std::size_t kSmallGroup = 160;
    if (events.size() <= kSmallGroup)
    {
        std::array<PointFrequencyIndex, kSmallGroup> present;
        std::size_t count = 0;
        for (const auto &event : events)
        {
            if (event.is_query())
            {
                PointFrequencyIndex answer = 0;
                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto offset = static_cast<PointFrequencyIndex>(present[i] - event.first);
                    answer += offset < event.last - event.first;
                }
                answers[event.answer] = answer;
            }
            else if (event.answer == kPointFrequencyInsert)
            {
                present[count++] = event.first;
            }
            else
            {
                const auto it = std::find(present.begin(), present.begin() + count, event.first);
                *it = present[--count];
            }
        }
        return;
    }

    const auto last = std::find_if(events.rbegin(), events.rend(), [](const auto &event) { return event.is_query(); }).base();
    const auto needed = events.first(static_cast<std::size_t>(last - events.begin()));
    auto remaining = needed;
    if (bits.initialize(remaining))
    {
        bits.run_prefix(remaining, answers);
        bits.clear_touched(needed);
        return;
    }
    for (const auto &event : remaining)
    {
        if (event.is_query())
        {
            answers[event.answer] = bits.count(event.first, event.last);
        }
        else
        {
            bits.change(event.first, event.answer == kPointFrequencyInsert);
        }
    }
    bits.clear_touched(needed);
}
} // namespace reinsirk::detail

template <std::integral T>
[[nodiscard]] std::vector<std::uint32_t> point_set_range_frequencies(
    std::span<const T> values, std::span<const PointSetRangeFrequencyOperation<T>> operations)
{
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckPointSetRangeFrequencySize;
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kPointFrequencyErase;
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kPointFrequencyInsert;
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::PointFrequencyBits;
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::PointFrequencyEvent;
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::PointFrequencyIndex;
    using /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::PointFrequencyRun;
    using Index = PointFrequencyIndex;
    constexpr auto limit = kPointFrequencyErase - 1;
    CheckPointSetRangeFrequencySize(values.size(), limit);
    CheckPointSetRangeFrequencySize(operations.size(), (limit - values.size()) / 2);

    std::size_t query_count = 0;
    for (const auto &operation : operations)
    {
        if (operation.is_assignment)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (operation.left >= values.size())
            {
                throw std::out_of_range("point_set_range_frequencies: invalid index");
            }
#endif
        }
        else
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (operation.left > operation.right || operation.right > values.size())
            {
                throw std::out_of_range("point_set_range_frequencies: invalid range");
            }
#endif
            ++query_count;
        }
    }
    if (query_count == 0)
    {
        return {};
    }
    // ごく短い列では、値ごとに操作を分類するより直接数える方が軽い。
    if (values.size() <= 16)
    {
        std::vector<T> current(values.begin(), values.end());
        std::vector<Index> answers;
        answers.reserve(query_count);
        for (const auto &operation : operations)
        {
            if (operation.is_assignment)
            {
                current[operation.left] = operation.value;
            }
            else
            {
                answers.push_back(static_cast<Index>(std::count(current.begin() + operation.left,
                                                                current.begin() + operation.right, operation.value)));
            }
        }
        return answers;
    }
    const bool only_queried_values = query_count < (values.size() + operations.size()) / 2;
    HashMap<T, Index> keys(only_queried_values ? query_count : values.size() + operations.size());
    std::vector<Index> saved(operations.size());
    std::vector<Index> offsets(1);
    std::vector<Index> current(values.size());
    const auto id = [&](T value)
    {
        const auto [position, inserted] = keys.try_emplace(value, static_cast<Index>(keys.size()));
        if (inserted)
        {
            offsets.push_back(0);
        }
        return position->second;
    };
    if (only_queried_values)
    {
        for (std::size_t i = 0; i < operations.size(); ++i)
        {
            if (!operations[i].is_assignment)
            {
                saved[i] = id(operations[i].value);
            }
        }
    }
    const auto classify = [&](T value)
    {
        return only_queried_values ? keys.get_or_default(value, kPointFrequencyInsert) : id(value);
    };
    const auto record = [&](Index key)
    {
        if (key != kPointFrequencyInsert)
        {
            ++offsets[key + 1];
        }
    };
    for (Index i = 0; i < current.size(); ++i)
    {
        current[i] = classify(values[i]);
        record(current[i]);
    }

    for (std::size_t i = 0; i < operations.size(); ++i)
    {
        const auto &operation = operations[i];
        if (operation.is_assignment)
        {
            const auto position = static_cast<Index>(operation.left);
            const auto next = classify(operation.value);
            saved[i] = kPointFrequencyErase; // 同じ分類への代入は巻き戻しも不要。
            if (current[position] != next)
            {
                saved[i] = current[position];
                record(current[position]);
                current[position] = next;
                record(next);
            }
        }
        else
        {
            if (operation.left == operation.right)
            {
                saved[i] = kPointFrequencyInsert;
            }
            else if (!only_queried_values)
            {
                saved[i] = keys.get_or_default(operation.value, kPointFrequencyInsert);
            }
            // まだ一度も現れていない値の答えは初期値の 0 のまま。
            if (saved[i] != kPointFrequencyInsert && offsets[saved[i] + 1] == 0)
            {
                saved[i] = kPointFrequencyInsert;
            }
            record(saved[i]);
        }
    }

    // 累積した末尾から逆順に詰める。代入を戻すたびに current が一つ前の状態になる。
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    auto queries = static_cast<Index>(query_count);
    std::vector<Index> answers(queries);
    if (offsets.back() == 0)
    {
        return answers;
    }
    auto grouped = std::make_unique_for_overwrite<PointFrequencyEvent[]>(offsets.back());
    const auto prepend = [&](Index key, PointFrequencyEvent event)
    {
        if (key != kPointFrequencyInsert)
        {
            grouped[--offsets[key + 1]] = event;
        }
    };
    const auto total = offsets.back();
    for (std::size_t i = operations.size(); i-- > 0;)
    {
        const auto &operation = operations[i];
        const auto left = static_cast<Index>(operation.left);
        const auto key = saved[i];
        if (!operation.is_assignment)
        {
            prepend(key, {left, static_cast<Index>(operation.right), --queries});
        }
        else if (key != kPointFrequencyErase)
        {
            prepend(current[left], {left, 0, kPointFrequencyInsert});
            prepend(key, {left, 0, kPointFrequencyErase});
            current[left] = key;
        }
    }
    for (Index i = static_cast<Index>(current.size()); i-- > 0;)
    {
        prepend(current[i], {i, 0, kPointFrequencyInsert});
    }
    offsets.push_back(total);
    PointFrequencyBits bits(values.size());
    const std::span<const PointFrequencyEvent> grouped_events(grouped.get(), total);
    for (std::size_t i = 1; i + 1 < offsets.size(); ++i)
    {
        PointFrequencyRun(grouped_events.subspan(offsets[i], offsets[i + 1] - offsets[i]), answers, bits);
    }
    return answers;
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


// Verify support: Verify/current/common/unsigned_decimal_input.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

// 空白区切りの10桁以内の非負整数。入力の末尾には空白がなくてもよい。
class VerifyUnsignedDecimalInput
{
    static constexpr std::size_t capacity = 1 << 17;
    unsigned char buffer_[capacity + 11];
    std::size_t pos_ = 0, end_ = 0;

    void refill()
    {
        if (pos_ > end_) throw std::runtime_error("missing integer");
        end_ -= pos_;
        std::memmove(buffer_, buffer_ + pos_, end_);
        pos_ = 0;
        end_ += std::fread(buffer_ + end_, 1, capacity - end_, stdin);
        std::memset(buffer_ + end_, 0, 11);
    }

public:
    // AtMostEightDigits は8桁以下と保証できる欄だけで指定する。
    template <bool AtMostEightDigits = false>
    std::uint32_t next()
    {
        for (;;)
        {
            if (pos_ + 11 > end_) refill();
            if (pos_ == end_) throw std::runtime_error("missing integer");
            if (buffer_[pos_] > ' ') break;
            ++pos_;
        }
        const auto *p = buffer_ + pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, p, 8);
            // 数字はビット4が立ち、空白・改行・タブ・番兵では立たない。
            const unsigned len = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            word <<= ((8 - len) * 8) & 63;
            word &= 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
            p += len;
        }
        if constexpr (!AtMostEightDigits || std::endian::native != std::endian::little)
        {
            while (*p > ' ') value = value * 10 + (*p++ - '0');
        }
        pos_ = static_cast<std::size_t>(p - buffer_);
        ++pos_;
        return value;
    }
};
#endif


#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
using Operation = sirkit::PointSetRangeFrequencyOperation<std::uint32_t>;

Operation read_operation(VerifyUnsignedDecimalInput &input)
{
    // 添字と区間端は20万以下。代入値と照会値は10桁まで読む。
    const auto type = input.next<true>();
    const auto first = input.next<true>();
    if (type == 0)
    {
        return Operation::set(first, input.next());
    }
    const auto last = input.next<true>();
    return Operation::count(first, last, input.next());
}

void answer_online(VerifyUnsignedDecimalInput &input, const std::vector<std::uint32_t> &values, std::size_t q)
{
    sirkit::PointSetRangeFrequency frequency(values);
    while (q-- > 0)
    {
        const auto operation = read_operation(input);
        if (operation.is_assignment)
        {
            frequency.set(operation.left, operation.value);
        }
        else
        {
            verify_out << frequency.count(operation.left, operation.right, operation.value) << '\n';
        }
    }
}
}

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto n = input.next<true>();
    const auto q = input.next<true>();
    std::vector<std::uint32_t> values(n);
    for (auto &value : values)
    {
        value = input.next();
    }
    if (n < 16)
    {
        answer_online(input, values, q);
        return 0;
    }
    std::vector<Operation> operations;
    operations.reserve(q);
    for (std::size_t i = 0; i < q; ++i)
    {
        operations.push_back(read_operation(input));
    }
    for (const auto answer : sirkit::point_set_range_frequencies<std::uint32_t>(values, operations))
    {
        verify_out << answer << '\n';
    }
}
