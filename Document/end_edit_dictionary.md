# 末尾の編集で最も近い登録語

[End_Edit_Dictionary.cpp](../String/End_Edit_Dictionary.cpp) は、入力語の末尾を削ったり、末尾に文字を足したりして登録語に変えるとき、費用が最小の語を探します。同額の場合は先に登録した語が優先です。削除と追加の費用は問い合わせごとに変えられます。

## 使い方

```cpp
sirkit::EndEditDictionary words;
words.insert("kitten"); // ID 0
words.insert("k");      // ID 1

const auto a = words.nearest("kite");
const auto b = words.nearest_then_insert("kite", 2, 1);
const auto c = words.nearest("kite");
```

| 結果 | 選んだ語 | `id` | `common` | `distance` |
| --- | --- | --- | --- | --- |
| `a` | `k` | 1 | 1 | 3 |
| `b` | `kitten` | 0 | 3 | 5 |
| `c` | `kite` | 2 | 4 | 0 |

削除と追加がともに1なら、`kite` の末尾から3文字削除して `k` にするのが最安です。削除を2、追加を1とした場合は、末尾の `e` を削除して `ten` を加えると費用5で `kitten` になります。`b` を求めたときに `kite` 自身も登録されるので、次の検索では編集が不要です。

## 辞書を作る

```text
sirkit::EndEditDictionary();
std::size_t insert(std::string_view word);
std::size_t size() const noexcept;
bool empty() const noexcept;
void clear() noexcept;
```

辞書は最初は空です。`insert` は `word` を登録し、0から始まる登録順のIDを返します。同じ語を再び登録してもIDは新しい番号です。入力は内部に保存するので、呼び出し後に元の文字列を変更したり破棄したりできます。

`size` は重複を含む登録数、`empty` は登録数が0かどうかを返します。`clear` は確保済みの領域を保持したまま全登録を消し、次のIDを0に戻します。コピーした辞書は独立です。移動元の辞書は空に戻ります。

## 最も近い語を探す

```text
std::optional<sirkit::EndEditMatch> nearest(
    std::string_view word, std::uint32_t erase_cost = 1, std::uint32_t append_cost = 1) const;
std::optional<sirkit::EndEditMatch> nearest_then_insert(
    std::string_view word, std::uint32_t erase_cost = 1, std::uint32_t append_cost = 1);
```

`nearest` は `word` を登録語に変える費用を比べます。末尾から1バイト削除する費用が `erase_cost`、末尾に1バイト追加する費用が `append_cost` です。空の辞書では `std::nullopt` を返します。

`nearest_then_insert` は登録前の `nearest` と同じ結果を返し、`word` を登録します。辞書が空の場合も登録します。新しいIDは呼び出し直前の `size()` と同じです。

`sirkit::EndEditMatch` には次の3つの公開メンバーがあり、`==` で結果どうしを比較できます。

| メンバー | 型 | 意味 |
| --- | --- | --- |
| `id` | `std::size_t` | 最小費用の登録語のうち最小のID |
| `common` | `std::size_t` | 入力語と選んだ語の最長共通接頭辞のバイト数 |
| `distance` | `std::uint64_t` | 最小費用 |

選んだ語そのものが必要なら、登録順に元の語を別途保存して `id` で参照してください。入力語を先頭から `common` バイト残し、選んだ語の残りを追加すれば最小費用で変換できます。

## 制約と例外

- 任意のバイト列を扱えます。空の語や途中にゼロを含む語も登録できます。UTF-8の文字列も長さや費用をバイト単位で数えます。
- 両方の費用を正にしてください。どちらかが0なら `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この検査だけを省略します。
- 登録数、登録語に現れる異なる空でない接頭辞の総数、入力語のバイト数はそれぞれ `INT32_MAX` 以下です。超える場合は `std::length_error` を送出します。

## 計算量

入力語の長さを $L$、登録語に現れる空でない接頭辞の種類数を $P$ とします。辞書の領域はこれまでの $P$ の最大値を $P_{\max}$ として $O(1+P_{\max})$ です。

| 操作 | 時間 |
| --- | --- |
| 空の辞書の作成、`size`、`empty` | $O(1)$ |
| `nearest` | $O(1+L)$ |
| `insert`、`nearest_then_insert` | 償却 $O(1+L)$、1回の最悪時は $O(1+P+L)$ |
| `clear`、コピー構築 | $O(1+P)$ |

[使用例](../Examples/end_edit_dictionary_example.cpp) ／ [Verify](../Verify/current/submissions/end_edit_dictionary.cpp) ／ [登録語の個数や辞書順を調べるTrie](trie.md)

[アルゴリズム解説](algorithms/end_edit_dictionary.md)
