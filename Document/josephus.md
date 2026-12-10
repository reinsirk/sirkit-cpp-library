# ヨセフスの問題

番号0から始め、円環を順に数えて `step` 番目を取り除きます。取り除いた直後の人から1と数え直します。最後の1人の番号だけを求める操作と、除去順をすべて出す操作があります。

## 最後に残る番号

```text
std::uint64_t josephus_survivor(std::uint64_t count, std::uint64_t step);
```

`count` と `step` は正の整数です。いずれかが0なら `std::invalid_argument` です。番号は0から `count-1` です。間隔が1か2なら定数時間で求めます。一般には $O(\min(n,\mathrm{step}\log(n+1)))$ 時間で、通常の漸化式は $O(1)$、一周分をまとめる方法は $O(\mathrm{step}\log(n+1))$ 補助領域を使います。ここで $n$ は人数です。

## 除去順

```text
std::vector<int> josephus_order(int count, std::uint64_t step);
```

取り除く順に番号を返し、最後に残る人の番号を末尾に置きます。人数は0以上、間隔は正です。0人なら空列、負の人数か間隔0なら `std::invalid_argument` です。$O(1+n\log(n+1))$ 時間・$O(n+1)$ 領域です。

## 使用例

```cpp
const auto order = sirkit::josephus_order(7, 3);
assert((order == std::vector{2, 5, 1, 6, 4, 0, 3}));
assert(sirkit::josephus_survivor(7, 3) == 3);
```

最初は0・1・2と数え、2を取り除きます。次は3・4・5と数えるので5が除かれます。

[使用例](../Examples/josephus_example.cpp)・[Verify](../Verify/current/submissions/josephus_survivor_aoj0085.cpp)

[アルゴリズム解説](algorithms/josephus.md)
