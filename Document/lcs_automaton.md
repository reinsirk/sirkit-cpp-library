# LCS オートマトン

`sirkit::LCSAutomaton` は、固定した文字列との最長共通部分列（LCS）の長さを、入力を1バイト読むたびに更新します。途中の状態をコピーして別の文字列を続けたり、指定した文字集合で作れる語を LCS 長ごとに数えたりできます。

```cpp
const sirkit::LCSAutomaton machine("aba");
auto mask = machine.advance(machine.start(), "bx");
assert(machine.length(machine.step(mask, 'a')) == 2);
assert(machine.length(machine.step(mask, 'b')) == 1);

const auto table = machine.reachable("ab");
const auto counts = table.distribution<std::uint64_t>(2);
assert((counts == std::vector<std::uint64_t>{0, 1, 3, 0}));
```

長さ2の語のうち、`bb` の LCS 長は1、`aa`、`ab`、`ba` の LCS 長は2です。共通部分列そのものを求める場合は[最長共通部分列](longest_common_subsequence.md)を使えます。

## 構築

```text
explicit LCSAutomaton(std::string_view pattern);
```

長さ $N$ の固定文字列 `pattern` を前処理します。$0\le N\le64$ が必要で、65バイト以上なら `std::length_error` を送出します。入力の単位は8ビットのバイトです。NUL を含む場合は、長さも指定して `std::string_view` を渡してください。

`pattern` への参照は保持しません。構築は $O(N+256)$ 時間、$O(256)$ 領域です。

## `size`、`start`

```text
std::size_t size() const noexcept;
static constexpr LCSAutomaton::Mask start() noexcept;
```

`size()` は $N$、`start()` は空の入力に対応する状態0を返します。どちらも $O(1)$ 時間です。

`LCSAutomaton::Mask` は `std::uint64_t` です。下位 $N$ ビットだけを使い、固定文字列の先頭から順に、接頭辞を1バイト延ばすと LCS 長が増える位置を1にします。最下位ビットが先頭に対応します。

以下の `mask` には同じ固定文字列の初期状態か、そこから遷移した状態を渡してください。通常版では下位 $N$ ビットの外に1があれば `std::out_of_range` を送出します。下位 $N$ ビットに収まるときは、到達できない状態も受け付けます。その場合、実際の語との LCS 長は保証しません。

## `step`、`advance`

```text
LCSAutomaton::Mask step(LCSAutomaton::Mask mask, char c) const;
LCSAutomaton::Mask advance(LCSAutomaton::Mask mask, std::string_view text) const;
```

`step` は1バイト `c`、`advance` は `text` 全体を読んだ後の状態を返します。元の状態は変わりません。空文字列を渡すと同じ状態を返します。

`step` は $O(1)$ 時間、`advance` は $O(1+|\mathrm{text}|)$ 時間です。

## `length`、`prefix_length`

```text
int length(LCSAutomaton::Mask mask) const;
int prefix_length(LCSAutomaton::Mask mask, std::size_t end) const;
```

これまでに読んだ語と、固定文字列全体または先頭 `end` バイトとの LCS 長を返します。どちらも $O(1)$ 時間です。通常版で `end` が $N$ を超えると `std::out_of_range` を送出します。

## `reachable`

```text
LCSAutomaton::Table reachable(std::string_view alphabet, std::size_t max_states = 65536) const;
```

`alphabet` に含まれるバイトだけを使って到達できる状態の遷移表を作ります。同じバイトが何度現れても1種類と数えます。空の集合に対する状態は初期状態1個だけです。遷移表は元のオートマトンや文字列の破棄後も使えます。

初期状態を含めた状態数の上限は `max_states` と $2^{32}-1$ の小さい方です。上限を超えると `std::length_error` を送出します。`max_states = 0` なら必ずこの例外になります。状態数は最大 $2^N$ なので、上限を引き上げる際はメモリ使用量に注意してください。

疎な状態集合の探索では、一時的なハッシュ表が `std::pmr` の既定のメモリリソースを使います。既定値を `std::pmr::null_memory_resource()` に切り替えていると、確保時に `std::bad_alloc` が発生します。

状態数を $D$、固定文字列と `alphabet` に共通するバイトの種類数を $K$、同じ遷移先をまとめた辺の総数を $E$ とします。構築は平均 $O(256+|\mathrm{alphabet}|+D(K+1))$ 時間、$O(256+D+E)$ 領域です。

## `Table::size`、`Table::mask`、`Table::length`

```text
std::size_t size() const noexcept;
LCSAutomaton::Mask mask(std::size_t id) const;
int length(std::size_t id) const;
```

`size()` は $D$、`mask(id)` は対応する状態のビット列、`length(id)` は LCS 長を返します。いずれも $O(1)$ 時間です。

遷移表では状態を0以上 $D$ 未満の ID で指定します。初期 ID は0です。ID は表ごとに決まり、`mask` の値とは区別します。通常版で表の範囲外の ID を渡すと `std::out_of_range` を送出します。

## `Table::step`

```text
std::uint32_t step(std::size_t id, char c) const;
```

`c` を読んだ次の ID を $O(1)$ 時間で返します。指定できる `c` は `alphabet` に含まれるバイトです。通常版で集合外のバイトを渡すと `std::invalid_argument` を送出します。

## `Table::transitions`

```text
std::span<const LCSAutomaton::Transition> transitions(std::size_t id) const;
```

遷移先ごとにまとめた辺の一覧を $O(1)$ 時間で返します。各辺の `std::uint32_t to` は次の ID、`int multiplicity` はそこへ進むバイトの種類数です。一覧をすべて読む時間は辺の本数に比例します。

返した `span` は表の内部を参照します。表の破棄、移動、代入後には使わないでください。

## `Table::distribution`

```text
template <class Count>
std::vector<Count> distribution(std::size_t m) const;
```

`alphabet` で作れる長さ `m` の語を数えます。戻り値は長さ $N+1$ で、添字 $k$ の値は LCS 長が $k$ の語の個数です。`m = 0` では空の語を1個と数えます。文字集合が空で `m > 0` ならすべて0です。

`Count` には `bool` 以外の整数型や剰余型を使えます。`Count{}` が0、`Count{1}` が1を表し、`Count` 同士の `+=` が使える型が必要です。`Count * std::uint16_t` の結果は `Count` に代入できるようにしてください。

文字集合に $A$ 種類のバイトがあれば、語の総数は $A^m$ です。正確な個数を求めるときは、総数が収まる型を使ってください。符号付き整数の桁あふれは未定義動作です。符号なし整数は型のビット数を $w$ として $2^w$ を法とする値になります。

`Count::mod()` が2以上 $2^{31}-1$ 以下の整数定数式で、`std::uint64_t` から構築できる型はその法で計算する剰余型として扱います。たとえば [`sirkit::ModInt998244353`](modint.md) を指定できます。

型の演算を $O(1)$ として、$O(N+D+m(D+E))$ 時間、$O(N+D)$ 追加領域です。

## 検査の省略

`SKIP_RUNTIME_CHECKS` を定義すると `mask`、`end`、ID、`Table::step` のバイトの検査を省きます。引数の範囲は呼び出し側で守ってください。固定文字列の長さと状態数の上限は常に検査します。

[使用例](../Examples/lcs_automaton_example.cpp) ／ [Verify](../Verify/current/submissions/lcs_automaton.cpp)

[アルゴリズム解説](algorithms/lcs_automaton.md)
