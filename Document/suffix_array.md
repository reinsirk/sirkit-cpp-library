# 接尾辞配列

[Suffix_Array.cpp](../String/Suffix_Array.cpp) は文字列や数列の各位置から始まる接尾辞を辞書順に並べ、その開始位置を返します。同じ列からパターンを繰り返し探すときは、接尾辞配列を一度作って使い回せます。

```cpp
const std::string text = "banana";
const auto sa = sirkit::build_suffix_array(text);        // {5, 3, 1, 0, 4, 2}
const auto lcp = sirkit::build_lcp_array(text, sa);      // {1, 3, 0, 0, 2}
const auto [first, last] = sirkit::SuffixArrayEqualRange(text, sa, "ana");
// [first, last) は [1, 3)。一致する開始位置は sa[1] = 3 と sa[2] = 1。
const auto words = sirkit::build_suffix_array(std::vector<std::string>{"cat", "dog", "cat"}); // {2, 0, 1}
```

[実行できる使用例](../Examples/suffix_array_example.cpp) では整数列に上限を指定する呼び出しも扱います。

## API

列 `s` の長さを $n$ とし、添字は 0 から数えます。入力は変更せず、返した `vector` が結果を所有します。計算量は要素の比較と添字アクセスが定数時間の場合です。

どの関数も $n$ が `INT_MAX-1` 以上なら `std::length_error` を投げます。`SKIP_RUNTIME_CHECKS` を定義すると、列長と `upper` 自体の範囲の検査を残し、以下の既定の検査を省きます。入力の条件は同じです。

### build_suffix_array

```text
inline std::vector<int> build_suffix_array(const std::string &s);
template<class View> requires std::same_as<View, std::string_view>
std::vector<int> build_suffix_array(View s);
template<class Char> requires (std::same_as<Char, char> || std::same_as<Char, const char>)
std::vector<int> build_suffix_array(Char *s);
inline std::vector<int> build_suffix_array(const std::vector<int> &s, int upper);
template<class T>
std::vector<int> build_suffix_array(const std::vector<T> &s);
```

長さ $n$ の配列 `sa` を返します。`sa[i]` は辞書順で $i$ 番目の接尾辞の開始位置です。空接尾辞を含めず、空列なら空配列を返します。

- 文字列は符号なしバイト順です。`std::string` と `std::string_view` は途中の `'\0'` も扱えます。C 文字列は最初の `'\0'` で終わるので、終端を含めて読み出せるポインターを渡してください。既定では `nullptr` に `std::invalid_argument` を投げます。
- `upper` を指定する場合は各要素を 0 以上 `upper` 以下にします。既定では範囲外の要素に `std::out_of_range` を投げます。`upper` が負または `INT_MAX-1` 以上なら、空列でも `std::length_error` を投げます。
- `vector<T>` だけを渡す場合、`T` の `<` が狭義弱順序を定める必要があります。`==` や要素のコピーは不要です。負数や `std::uint64_t` の最大値も扱えます。`vector<char>` の順序は処理系の `char` の符号に従います。

文字列と固定幅の整数列は $O(n+1)$ 時間、一般の `vector<T>` は $O(n\log(n+1)+1)$ 時間で構築します。領域はいずれも $O(n+1)$ で、`upper` に比例する領域は不要です。

### build_lcp_array

```text
template<class T>
std::vector<int> build_lcp_array(const std::vector<T> &s, const std::vector<int> &sa);
inline std::vector<int> build_lcp_array(const std::string &s, const std::vector<int> &sa);
template<class Sequence>
    requires requires(const Sequence &s) { s.size(); s[0] == s[0]; }
std::vector<int> build_lcp_array(const Sequence &s, const std::vector<int> &sa);
```

返り値の $i$ 番目は `sa[i]` と `sa[i+1]` から始まる接尾辞の最長共通接頭辞の長さです。要素数は $n \ge 2$ で $n-1$ 個、$n \le 1$ で 0 個です。

`sa` には `s` の正しい接尾辞配列を渡します。`std::string_view` や `std::array` にも使えます。要素の `==` は接尾辞を並べたときの同値関係と一致させてください。既定では `sa` の長さが違う場合、添字が範囲外の場合、同じ添字が重複する場合に `std::invalid_argument` を投げます。辞書順は検査しません。

時間・領域はいずれも $O(n+1)$ です。

### SuffixArrayEqualRange

```text
inline std::pair<int, int> SuffixArrayEqualRange(std::string_view s, const std::vector<int> &sa,
                                               std::string_view pattern);
template<std::integral T>
std::pair<int, int> SuffixArrayEqualRange(const std::vector<T> &s, const std::vector<int> &sa,
                                         const std::vector<T> &pattern);
```

`pattern` で始まる接尾辞が占める `sa` 内の半開区間 `[first, last)` を返します。出現回数は `last - first` です。一致がなければ両端は辞書順での挿入位置になり、空パターンなら `[0, n)` になります。

`sa` は文字列なら符号なしバイト順、整数列なら `T` の順序で作った正しい接尾辞配列を渡します。既定では `sa` の長さが違えば `std::invalid_argument` を、実際に参照した添字が範囲外なら `std::out_of_range` を投げます。未参照の添字は検査しません。

パターン長を $m$ とすると、時間は $O((m+1)\log(n+2))$、追加領域は $O(1)$ です。

## 関連資料

接尾辞配列と最長共通接頭辞の関数は [ACL の文字列 API](https://atcoder.github.io/ac-library/production/document_ja/string.html) に合わせた引数・戻り値で使えます。Library Checker の [Suffix Array](https://judge.yosupo.jp/problem/suffixarray) と [Number of Substrings](https://judge.yosupo.jp/problem/number_of_substrings) が検証対象です。

[アルゴリズム解説](algorithms/suffix_array.md)
