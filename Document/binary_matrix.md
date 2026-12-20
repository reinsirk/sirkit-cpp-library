# BinaryMatrix

[BinaryMatrix](../Math/Binary_Matrix.cpp)は0/1の行列です。要素の和をXOR、積をANDとして計算するGF(2)上で、行列積・階数・逆行列・連立方程式を扱います。Mintは不要です。[使用例](../Examples/binary_matrix_example.cpp)を参照してください。

R行C列、r=min(R,C)、W=ceil(C/64)とします。積では(R,M)*(M,K)の形を用います。

## API

### BinaryMatrix::BinaryMatrix

```text
explicit BinaryMatrix(std::size_t rows = 0, std::size_t cols = 0);
BinaryMatrix(const BinaryMatrix&);
BinaryMatrix(BinaryMatrix&& other) noexcept;
```

指定した形の全0行列を作ります。0×n・n×0でも行数と列数を保持します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::operator=

```text
BinaryMatrix& operator=(const BinaryMatrix& other);
BinaryMatrix& operator=(BinaryMatrix&& other) noexcept;
```

コピーまたは移動で内容を置き換え、自身への参照を返します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::swap

```text
void swap(BinaryMatrix& other) noexcept;
friend void swap(BinaryMatrix& a, BinaryMatrix& b) noexcept;
```

内容と所有する領域を交換します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** O(1)。

### BinaryMatrix::rows

```text
std::size_t rows() const noexcept;
```

行数を返します。

**制約:** なし。

**計算量:** O(1)。

### BinaryMatrix::cols

```text
std::size_t cols() const noexcept;
```

列数を返します。

**制約:** なし。

**計算量:** O(1)。

### BinaryMatrix::empty

```text
bool empty() const noexcept;
```

空ならtrueを返します。

**制約:** なし。

**計算量:** O(1)。

### BinaryMatrix::row_words

```text
std::span<const std::uint64_t> row_words(std::size_t row) const;
```

行を読み取り専用のword spanで返します。word iのbit jは列64i+jに対応します。

**制約:** 行添字が範囲内。viewは所有権移動・再構築まで有効。

**計算量:** O(1)。

### BinaryMatrix::test

```text
bool test(std::size_t row, std::size_t col) const;
```

要素をboolで返す。

**制約:** 行・列添字が範囲内。

**計算量:** O(1)。

### BinaryMatrix::operator()

```text
bool operator()(std::size_t row, std::size_t col) const;
```

指定した要素を返します。

**制約:** r<rows()、c<cols()。

**計算量:** O(1)。

### BinaryMatrix::set

```text
BinaryMatrix& set(std::size_t row, std::size_t col, bool value = true);
```

指定した要素に `value` を代入し、自身への参照を返します。

**制約:** 更新する添字が範囲内。

**計算量:** O(1)。

### BinaryMatrix::set_row

```text
BinaryMatrix& set_row(std::size_t row, std::string_view bits);
```

`row` 行目を文字列 `bits` で丸ごと上書きし、自身への参照を返します。行番号は0始まりで、先頭の文字が列0です。例えば `a.set_row(1, "100")` は、3列の行列の2行目を左から順に1、0、0にします。文字列は呼び出し中だけ参照します。

**制約:** `row < rows()` で、`bits` は列数と同じ長さの `0` と `1` だけからなる文字列です。0列なら空文字列を渡します。検査が有効なとき、行番号が範囲外なら `std::out_of_range`、長さや文字が不正なら `std::invalid_argument` を投げ、行列の内容を保ちます。

**計算量:** O(1+C)時間、追加領域O(1)。

### BinaryMatrix::row_string

```text
std::string row_string(std::size_t row) const;
```

指定した行を列0から順に読み、`0` と `1` を並べた長さ `cols()` の文字列を返します。`set_row` と同じ順序です。0列なら空文字列を返します。戻り値は行列を変更した後も使えます。

```cpp
sirkit::BinaryMatrix a(1, 3);
a.set_row(0, "100");
auto before = a.row_string(0);  // "100"
a.flip(0, 2);
auto after = a.row_string(0);   // "101"
```

**制約:** `row < rows()`。検査が有効なとき、範囲外なら `std::out_of_range` を投げます。

**計算量:** O(1+C)時間。戻り値を除く追加領域はO(1)。

### BinaryMatrix::flip

```text
BinaryMatrix& flip(std::size_t row, std::size_t col);
```

要素を変更し、自身への参照を返す。

**制約:** 行・列添字が範囲内。

**計算量:** O(1)。

### BinaryMatrix::swap_rows

```text
void swap_rows(std::size_t a, std::size_t b);
```

指定した2行を交換します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** W=ceil(C/64)としてO(W)。

### BinaryMatrix::xor_rows

```text
void xor_rows(std::size_t target, std::size_t source, std::size_t first_col = 0);
```

指定列以降だけXORする。自己XORも可。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** W=ceil(C/64)としてO(W)。

### BinaryMatrix::identity

```text
static BinaryMatrix identity(std::size_t n);
```

n次単位行列を返します。

**制約:** n次行列を確保できる容量。

**計算量:** O(1+n ceil(n/64))時間・領域。

### BinaryMatrix::transpose

```text
BinaryMatrix transpose() const;
```

転置した行列を返します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** O(1+RC)時間。

### BinaryMatrix::multiply

```text
BinaryMatrix multiply(const BinaryMatrix& other) const;
```

左の行列を A、引数を B として積 AB を返します。例えば A のある行が `101` なら、積の同じ行は B の行0と行2の XOR です。A と B は変更しません。

**制約:** 左行列の列数と右行列の行数が同じ。

**計算量:** K が16以上なら O(1+R(1+M)⌈K/64⌉) 時間、16未満なら O(1+MK+R⌈K/64⌉+RK⌈M/64⌉) 時間。

### BinaryMatrix::operator*

```text
BinaryMatrix operator*(const BinaryMatrix& other) const;
```

積を返します。

**制約:** 左行列の列数と右行列の行数が同じ。

**計算量:** K が16以上なら O(1+R(1+M)⌈K/64⌉) 時間、16未満なら O(1+MK+R⌈K/64⌉+RK⌈M/64⌉) 時間。

### BinaryMatrix::operator*=

```text
BinaryMatrix& operator*=(const BinaryMatrix& other);
```

積で自身を置き換え、自身への参照を返します。正方行列なら `a *= a` で二乗できます。

**制約:** 左行列の列数と右行列の行数が同じ。

**計算量:** K が16以上なら O(1+R(1+M)⌈K/64⌉) 時間、16未満なら O(1+MK+R⌈K/64⌉+RK⌈M/64⌉) 時間。

### BinaryMatrix::operator+=

```text
BinaryMatrix& operator+=(const BinaryMatrix& other);
```

同形行列のGF(2)上の和を自身に代入して自身への参照を返します。

**制約:** 両行列の行数・列数が同じ。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::operator^=

```text
BinaryMatrix& operator^=(const BinaryMatrix& other);
```

同形行列のGF(2)上の和を自身に代入して自身への参照を返します。

**制約:** 両行列の行数・列数が同じ。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::operator+

```text
friend BinaryMatrix operator+(BinaryMatrix a, const BinaryMatrix& b);
```

同形行列のGF(2)上の和を新しい行列で返します。

**制約:** 両行列の行数・列数が同じ。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::operator^

```text
friend BinaryMatrix operator^(BinaryMatrix a, const BinaryMatrix& b);
```

同形行列のGF(2)上の和を新しい行列で返します。

**制約:** 両行列の行数・列数が同じ。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::operator==

```text
bool operator==(const BinaryMatrix& other) const noexcept;
```

値と形が等しいかを返します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::pow

```text
BinaryMatrix pow(std::uint64_t exponent) const;
```

正方行列の非負整数乗を返します。指数が0なら単位行列を返します。

**制約:** 正方行列。powの指数は非負。

**計算量:** O(log(k+1))回の行列積。

### BinaryMatrix::rank

```text
std::size_t rank() const;
```

独立な行を最大で何本選べるかを返します。たとえば、3行が `101`、`011`、`110` なら、3行目は先の2行の XOR なので階数は2です。入力の行列は変化しません。

1〜64列では行列をコピーせず、最大64語の作業領域で計算します。階数が列数に達すると、その時点で計算を終えます。

**制約:** なし。

**計算量:** r=min(R,C)、W=ceil(C/64)としてO(1+RC+RrW)時間。

### BinaryMatrix::rank_from_rows

```text
template<class NextRow>
static std::size_t rank_from_rows(std::size_t rows, std::size_t cols, NextRow&& next_row);
```

入力から階数だけを求めたいときに使います。すでに行列を持っている場合は、そのまま `rank()` を呼べます。

```cpp
const std::vector<std::string> lines{"10", "01", "11", "次のデータ"};
std::size_t i = 0;
const auto rank = sirkit::BinaryMatrix::rank_from_rows(3, 2, [&]() -> std::string_view {
    return lines.at(i++);
});
// rank は 2。3行目も取得するので、lines.at(i) は「次のデータ」。
```

`next_row()` は呼ばれるたびに、次の1行を `std::string` や `std::string_view` で返します。行はその場で処理するので、読み込み用の文字列を次の呼び出しで使い回せます。行数または列数が0なら、関数は1行も要求せず0を返します。それ以外では、正常に終了するまでに必ず行数分だけ呼びます。

**制約:** 各行は長さ `cols` の0と1の文字列で、先頭が列0です。検査が有効な場合、階数が確定した後も長さや文字に誤りがあれば `std::invalid_argument` を送出します。読み込み済みの行は巻き戻しません。

**計算量:** 行の取得時間を除き、64列以下なら O(1+RC) 時間・O(1) 追加領域。65列以上では作業行列を1個作り、O(1+RC+RrW) 時間・O(1+RW) 追加領域です。

### BinaryMatrix::determinant

```text
bool determinant() const;
```

正方行列が正則なら `true`、特異なら `false` を返します。GF(2) ではこれがそのまま行列式の値です。0×0 の行列式は 1 です。元の行列は変わりません。

逆行列が存在するかだけを調べるときに使います。途中で支点のない列を見つけたら、残りの列を処理せずに `false` を返せます。逆行列そのものが必要なら、直接 `inverse()` を呼んで戻り値を確認すると、消去を繰り返さずに済みます。

**制約:** 正方行列。

**計算量:** r=min(R,C)、W=ceil(C/64)としてO(1+RC+RrW)時間。

### BinaryMatrix::inverse

```text
std::optional<BinaryMatrix> inverse() const;
```

逆行列をoptionalで返します。非正則ならnullopt、0×0なら空の単位行列を返します。

**制約:** 正方行列。

**計算量:** r=min(R,C)、W=ceil(C/64)としてO(1+RC+RrW)時間。

### BinaryMatrix::solve

```text
std::optional<LinearSolution> solve(std::span<const std::uint8_t> rhs) const;
```

Ax=rhsの解をoptional<LinearSolution>で返します。解がなければnulloptです。rhsは行数と同じ個数のuint8_tの0/1で指定します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** 消去O(1+RC+RrW)に核の生成O(R+C+C(C-rank))を加える。

### BinaryMatrix::reset

```text
void reset(std::size_t rows = 0, std::size_t cols = 0);
```

全要素が0の行列に初期化し直します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### BinaryMatrix::clear

```text
void clear() noexcept;
```

内容を空に戻します。

**制約:** 共通の型・入力条件を満たすこと。

**計算量:** R行C列にO(1+R ceil(C/64))時間・領域。移動構築・swapはO(1)。

### LinearSolution::LinearSolution

```text
LinearSolution();
LinearSolution(std::vector<std::uint8_t> value, BinaryMatrix basis, std::vector<std::size_t> pivots);
LinearSolution(const LinearSolution&);
LinearSolution(LinearSolution&& other) noexcept;
```

空または指定した入力から構築します。コピーは独立、移動は所有権を移します。

**制約:** なし。

**計算量:** コピーはparticular・pivot_columns・kernelの保持量に比例。移動構築・swapはO(1)、代入は旧状態の破棄も加える。

### LinearSolution::operator=

```text
LinearSolution& operator=(const LinearSolution& other);
LinearSolution& operator=(LinearSolution&& other) noexcept;
```

コピーまたは移動で内容を置き換え、自身への参照を返します。

**制約:** なし。

**計算量:** コピーはparticular・pivot_columns・kernelの保持量に比例。移動構築・swapはO(1)、代入は旧状態の破棄も加える。

### LinearSolution::swap

```text
void swap(LinearSolution& other) noexcept;
friend void swap(LinearSolution& a, LinearSolution& b) noexcept;
```

内容と所有する領域を交換します。

**制約:** なし。

**計算量:** コピーはparticular・pivot_columns・kernelの保持量に比例。移動構築・swapはO(1)、代入は旧状態の破棄も加える。


```cpp
BinaryMatrix a(2,3);
a.set_row(0, "101").set_row(1, "011");
auto gram = a * a.transpose();  // 2行はそれぞれ1が2個、共通の1が1個。結果は 01, 10。
auto result = a.solve(std::vector<std::uint8_t>{1,0});
// 特解は(1,0,0)、核の基底は(1,1,1)。
```

解の`particular`は列数個の特解、`kernel`は各行が核の基底となる(列数−rank)行の行列、`pivot_columns`は消去のピボット列です。任意の解は、特解と核基底の任意の組合せをXORして作れます。基底の具体的な形に依存せず使ってください。

0行では全変数が自由となり、特解は全0・核は単位行列です。0列ではrhsが全0の場合だけ解を持ちます。最初の非0で終了するため、後続の未参照rhsまで検査する保証はありません。

## 計算量・所有と検査

R行C列、W=ceil(C/64)、r=min(R,C)とします。行をまとめて1本のvectorで保持し、格納はR*W語です。構築・コピーはO(1+RW)、要素操作はO(1)、行交換と行のXORは最悪O(W)、転置はO(1+RC)です。

R×M と M×K の積は結果に R⌈K/64⌉ 語を使います。K が16以上なら、右行列の行を組み合わせる作業表に通常は最大32 KiB、AVX2で大きな行列を扱う場合は最大1 MiBを使います。ただし AVX2 で R ≥ 1024、M ≥ 512、⌈K/64⌉ ≥ 16 をすべて満たす場合は、各行で 0 と 1 の少ない側を数えます。少ない側だけを列挙する場合は O(R+⌈K/64⌉) 語、表を使う場合は64 KiBの表と O(R) 語を使います。K が16未満なら、転置に K⌈M/64⌉ 語を使います。M が0でも結果は R×K の全0行列です。

rankの消去はO(1+RC+RrW)時間、inverseは正方行列で同規模です。solveはこれにO(R+C+C(C−rank))時間を追加し、核出力に(C−rank)ceil(C/64)語、特解・ピボット列にO(C)領域を使います。powはO(log(k+1))回の行列積です。

512行以上かつ64列以上の掃き出しでは、作業用の行列に加えて、行の XOR を1表あたり256行分保存します。階数と連立方程式は1表、逆行列は2表、行列式は必要になったときに4表を使います。4096列なら1表は128 KiB、逆行列で合計256 KiB、行列式で最大512 KiBです。`rank()` は64列以下でこの表を使いません。

全てのconst計算は入力と既存viewを保ちます。コピーは独立し、コピー代入・reset・積代入とLinearSolutionのコピー代入は、確保失敗時に旧内容を維持します。move/swapはO(1)、move元は行列なら0×0、解なら全フィールド空です。row_wordsのviewは成功したreset・clear・代入・所有権移動まで有効で、通常の要素変更は同じ領域に反映されます。

`SKIP_RUNTIME_CHECKS`は番号・形・`set_row` の長さと文字・rhs長と参照したrhsの0/1検査を除きます。内部容量積の保護、0次元・0係数の判定は維持します。AVX2 対応環境では、`set_row` と `row_string` で64文字ずつ文字列とビット列を相互変換し、行列式の表を使った更新で4語ずつ XOR します。端数は標準C++で処理します。K が16未満の積で使うビット集計はDynamicBitsetと共有します。対応環境では、長い内積の偶奇をAVX2、AVX-512F、Neonで処理します。`SIRKIT_DISABLE_SIMD`で専用経路とCPU判定を除外できます。 [DynamicBitsetの対応環境](dynamic_bitset.md)・[共有部品の生成器](../Scripts/generate_binary_matrix.py)

VerifyはLibrary Checkerの[積](https://judge.yosupo.jp/problem/matrix_product_mod_2)・[階数](https://judge.yosupo.jp/problem/matrix_rank_mod_2)・[行列式](https://judge.yosupo.jp/problem/matrix_det_mod_2)・[逆行列](https://judge.yosupo.jp/problem/inverse_matrix_mod_2)・[連立方程式](https://judge.yosupo.jp/problem/system_of_linear_equations_mod_2)です。行操作・累乗・境界・所有権は独立ローカル参照で補います。

[アルゴリズム解説](algorithms/binary_matrix.md)
