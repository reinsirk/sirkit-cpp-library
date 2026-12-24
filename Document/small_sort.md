# 32ビット整数のソート

符号付き32ビット整数を昇順に並べ替えます。通常は `sort_int32` を使います。短い配列を何度も整列する場合や、大きな作業配列を確保したくない場合は `small_sort` を直接呼べます。

どちらにも変更できる `std::vector<std::int32_t>`、`std::array<std::int32_t, N>`、組み込み配列をそのまま渡せます。戻り値はなく、指定範囲を直接書き換えます。空の範囲や1要素でも使えます。負数、重複、32ビット整数の最小値・最大値を含められます。

## sort_int32(values)

```cpp
void sirkit::sort_int32(std::span<std::int32_t> values);
```

要素数 n が256以下なら `small_sort` を使います。それより長いときは値の上位ビットでグループに分け、短くなった各グループを整列します。値域が十分狭ければ、値ごとの個数から整列結果を直接作ります。

```cpp
std::vector<std::int32_t> values(200000);
for (int i = 0; i < 200000; ++i) values[i] = (i * 7919) % 200000;
sirkit::sort_int32(values);
// values[0] は 0、values[199999] は 199999
```

32ビット整数を固定すると、時間・追加領域はともに O(n+1) です。大きな配列の分割では最大 n 個の整数を一時的に確保します。20万要素なら作業配列は約0.8 MBで、別に分割用の集計表を使います。

## small_sort(values)

```cpp
void sirkit::small_sort(std::span<std::int32_t> values);
```

頂点ごとに短い隣接リストを整列する場合などに使えます。257要素以上でも呼べます。その場合は `std::sort` で処理します。

```cpp
std::vector<std::int32_t> a{9, -4, 7, 3, 0, 3, 5, 1, 2, -1};
sirkit::small_sort(a);
// a は {-4, -1, 0, 1, 2, 3, 3, 5, 7, 9}

std::vector<std::int32_t> b{5, 4, 3, 2, 1};
sirkit::small_sort(std::span(b).subspan(1, 3));  // 添字 [1, 4) だけを整列
// b は {5, 2, 3, 4, 1}
```

要素数を n とすると、時間は O(1 + n log(n+1))、追加領域は O(1 + log(n+1)) です。

x86-64 の GCC・Clang で AVX2 が利用できる場合、8〜256要素には専用の処理を使います。実行時にCPUを判定するため、ファイル全体に `-mavx2` を指定する必要はありません。ほかの長さや環境では標準C++で整列します。取り込み前に `SIRKIT_DISABLE_SIMD` を定義すると専用の処理を無効にできます。

比較関数を指定する場合は `std::sort`、整数を整列したときの元の添字が必要な場合は [RadixSortOrder](radix_sort.md) を使えます。

[実行例](../Examples/small_sort_example.cpp) · [Verify（yukicoder No.275）](https://yukicoder.me/problems/no/275) · [アルゴリズム解説](algorithms/small_sort.md)
