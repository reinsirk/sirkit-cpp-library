// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Wide_Prefix_Sum.cpp
// 参考（多分木の累積和）: https://en.algorithmica.org/hpc/data-structures/segment-trees/
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/wide_prefix_sum.md
//
// API一覧
// WidePrefixSum<T>(n または vector<T>): 32/64ビット整数。n個の0または初期列からO(n+1)で構築。
// 各初期値はT型。Tが64ビットなら、全値をTで表せる32ビット整数型でもよい。
// WidePrefixSum<T>(n,generate): generate(i)を i=0,...,n-1 の順に各1回呼び、各初期値を得る。
// prefetch(i): 後で参照する位置を先読みするヒント。0<=i<=size() の範囲外は無視。O(1)。
// size(): 要素数。add(i,x): 0始まりの点加算。prefix(r): [0,r) の和。sum(l,r): [l,r) の和。
// 更新と照会はO(log(n+1))。加算は型幅で周回。64バイト単位の多分木を使う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <cstddef>
#include <cstring>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WIDE_PREFIX_SUM_DEFINED
#define SIRKIT_WIDE_PREFIX_SUM_DEFINED

template <class T>
class WidePrefixSum
{
    static_assert(std::is_integral_v<T> && (sizeof(T) == 4 || sizeof(T) == 8));
    using U = std::make_unsigned_t<T>;
    static constexpr std::size_t width = 64 / sizeof(T);
    struct alignas(64) Block
    {
        U sums[width];
        // 各コンストラクタとマスクの作成時に全要素を書き込む。
        constexpr Block() noexcept
        {
        }
    };
    static_assert(sizeof(Block) == sizeof(U) * width);
    static constexpr auto masks = []
    {
        std::array<Block, width> table{};
        for (std::size_t i = 0; i < width; ++i)
        {
            for (std::size_t j = 0; j < width; ++j)
            {
                table[i].sums[j] = j > i ? ~U{} : U{};
            }
        }
        return table;
    }();

    std::size_t n_;
    std::vector<Block> blocks_;

    // 各ブロックの配列を越えて U* を進めず、バイト列として連続した記憶域を参照する。
    U read(std::size_t offset, std::size_t index) const
    {
        const auto all = std::as_bytes(std::span{blocks_});
        U result;
        std::memcpy(&result, all.data() + sizeof(U) * (offset * width + index), sizeof(U));
        return result;
    }

    U prefix_unchecked(std::size_t r) const
    {
        U result = 0;
        std::size_t offset = 0, last = n_;
        while (r)
        {
            result += read(offset, r);
            r /= width;
            last /= width;
            offset += last + 1;
        }
        return result;
    }

    static std::size_t block_count(std::size_t n)
    {
        std::size_t count = 0;
        while (n)
        {
            n /= width;
            count += n + 1;
        }
        return count;
    }

public:
    explicit WidePrefixSum(std::size_t n) : n_(n), blocks_(block_count(n))
    {
        for (auto &block : blocks_)
        {
            for (auto &value : block.sums)
            {
                value = 0;
            }
        }
    }

    // 先頭から順に初期値を作る。上の段は子の総和を同じ場所で累積和に直す。
    template <class Generate, class V = std::remove_cvref_t<std::invoke_result_t<Generate &, std::size_t>>>
        requires(std::is_same_v<T, V> || (std::is_integral_v<V> && sizeof(V) == 4 && sizeof(T) == 8 &&
                                          (std::is_signed_v<T> || std::is_unsigned_v<V>)))
    WidePrefixSum(std::size_t n, Generate &&generate) : n_(n), blocks_(block_count(n))
    {
        if (n == 0)
        {
            return;
        }
        std::size_t offset = 0, size = n;
        // 完全なブロックは全枠を書き込む。各段の端だけを先に0で埋める。
        const auto clear_tail = [&](std::size_t index)
        {
            std::memset(blocks_[index].sums, 0, sizeof(Block));
        };
        clear_tail(n / width);
        const auto level = [&](auto get)
        {
            const auto full = size / width;
            const auto next = offset + full + 1;
            if (full)
            {
                clear_tail(next + full / width);
            }
            const auto write = [&](std::size_t b, std::size_t count)
            {
                U sum = 0;
                auto &slots = blocks_[offset + b].sums;
                std::size_t j = 0;
                // 2個分を読み出してから上書きし、累積和への依存を短くする。
                for (; j + 1 < count; j += 2)
                {
                    const U first = static_cast<U>(get(b, j));
                    const U second = static_cast<U>(get(b, j + 1));
                    slots[j] = sum;
                    slots[j + 1] = sum + first;
                    sum += first + second;
                }
                if (count == width)
                {
                    blocks_[next + b / width].sums[b % width] = sum;
                }
                else
                {
                    if (j < count)
                    {
                        const U value = static_cast<U>(get(b, j));
                        slots[j] = sum;
                        sum += value;
                    }
                    slots[count] = sum;
                }
            };
            for (std::size_t b = 0; b < full; ++b)
            {
                write(b, width);
            }
            if (size % width)
            {
                write(full, size % width);
            }
            size = full;
            offset = next;
        };
        level([&](std::size_t b, std::size_t j)
              {
                  return generate(b * width + j);
              });
        while (size)
        {
            level([&](std::size_t b, std::size_t j)
                  {
                      return blocks_[offset + b].sums[j];
                  });
        }
    }

    explicit WidePrefixSum(const std::vector<T> &a)
        : WidePrefixSum(a.size(), [&](std::size_t i)
                        {
                            return a[i];
                        })
    {
    }

    template <class V>
        requires(std::is_integral_v<V> && sizeof(V) == 4 && sizeof(T) == 8 && (std::is_signed_v<T> || std::is_unsigned_v<V>))
    explicit WidePrefixSum(const std::vector<V> &a)
        : WidePrefixSum(a.size(), [&](std::size_t i)
                        {
                            return a[i];
                        })
    {
    }

    std::size_t size() const
    {
        return blocks_.empty() ? 0 : n_;
    }

    void prefetch(std::size_t i) const noexcept
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__))
        if (i <= n_ && !blocks_.empty())
        {
            const auto all = std::as_bytes(std::span{blocks_});
            __builtin_prefetch(all.data() + i * sizeof(U));
            if (n_ >= width)
            {
                __builtin_prefetch(all.data() + ((n_ / width + 1) * width + i / width) * sizeof(U));
            }
        }
#else
        static_cast<void>(i);
#endif
    }

    void add(std::size_t i, T x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("WidePrefixSum::add");
        }
#endif
        std::size_t offset = 0, last = n_;
        do
        {
            auto &block = blocks_[offset + i / width];
            const auto &mask = masks[i % width];
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__SSE2__) || defined(__ARM_NEON))
            // 命令幅ごとに処理し、同じ加算値を各段で使い回す。
#if defined(__AVX512F__)
            constexpr std::size_t bytes = 64;
#elif defined(__AVX2__)
            constexpr std::size_t bytes = 32;
#else
            constexpr std::size_t bytes = 16;
#endif
            typedef U Pack __attribute__((vector_size(bytes)));
            for (std::size_t j = 0; j < width; j += bytes / sizeof(U))
            {
                Pack values, enabled;
                std::memcpy(&values, block.sums + j, bytes);
                std::memcpy(&enabled, mask.sums + j, bytes);
                values += enabled & static_cast<U>(x);
                std::memcpy(block.sums + j, &values, bytes);
            }
#else
            for (std::size_t j = 0; j < width; ++j)
            {
                block.sums[j] += static_cast<U>(x) & mask.sums[j];
            }
#endif
            i /= width;
            last /= width;
            offset += last + 1;
        } while (last);
    }

    T prefix(std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (r > size())
        {
            throw std::out_of_range("WidePrefixSum::prefix");
        }
#endif
        return static_cast<T>(prefix_unchecked(r));
    }

    T sum(std::size_t l, std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > size())
        {
            throw std::out_of_range("WidePrefixSum::sum");
        }
#endif
        // 最下段だけで答えが出る範囲。ムーブ元の空の木ではデータを読まない。
        if (r < width)
        {
            if (r == 0)
            {
                return 0;
            }
            return static_cast<T>(blocks_[0].sums[r] - blocks_[0].sums[l]);
        }
        if (l == 0)
        {
            return static_cast<T>(prefix_unchecked(r));
        }

        // 両端が同じ上位ブロック内なら、そこから上の寄与は差を取ると消える。
        // 近い両端は上位の桁が一致するまで、遠い両端は原則同じ段数だけたどる。
        const auto diff = l ^ r;
        // n が段の変わり目に近いときは、最上段が必要な右端だけをそこまでたどる。
        const auto top = n_ - n_ / width;
        std::size_t last = diff < width * width * width ? diff : (r > top ? r : top);
        std::size_t offset = 0, size = n_;
        U result = 0;
        do
        {
            result += read(offset, r) - read(offset, l);
            l /= width;
            r /= width;
            last /= width;
            size /= width;
            offset += size + 1;
        } while (last);
        return static_cast<T>(result);
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
