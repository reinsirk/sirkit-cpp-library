# 編集距離と操作列の復元

`edit_alignment(source, target)` は元の列を先の列にそろえる最小編集回数と、その操作列を返します。

[編集距離と上限付きの判定](edit_distance.md)も使うなら [Edit_Distance.cpp](../String/Edit_Distance.cpp) だけで足ります。操作列の復元だけなら [Edit_Alignment.cpp](../String/Edit_Alignment.cpp) も使えます。

## `edit_alignment`

```text
EditAlignment edit_alignment(std::string_view source, std::string_view target);
template <class A, std::size_t NX, class B, std::size_t NY, class Equal = std::equal_to<>>
EditAlignment edit_alignment(std::span<A, NX> source, std::span<B, NY> target, Equal equal = {});
template <class A, class SourceAllocator, class B, class TargetAllocator, class Equal = std::equal_to<>>
    requires(!std::is_same_v<A, bool> && !std::is_same_v<B, bool>)
EditAlignment edit_alignment(const std::vector<A, SourceAllocator> &source,
                             const std::vector<B, TargetAllocator> &target, Equal equal = {});
```

文字列は `std::string_view`、列は `std::span` または `std::vector` で渡せます。`std::vector<bool>` は対象外です。空の列も扱えます。最小回数の操作列が複数あれば、いずれかを返します。

戻り値 `EditAlignment` の `distance` は挿入・削除・置換の合計回数です。`steps` を先頭から走査すると、どの要素を対応づけるかが分かります。両列の添字を $0$ から始め、操作ごとに進めます。

| 操作 | 元の列 | 先の列 |
| --- | --- | --- |
| `EditAction::kMatch`（一致） | 進める | 進める |
| `EditAction::kReplace`（置換） | 進める | 進める |
| `EditAction::kErase`（削除） | 進める | 保持 |
| `EditAction::kInsert`（挿入） | 保持 | 進める |

`std::vector` と `std::span` では第3引数に一致判定を指定できます。判定には元の値、先の値の順で渡ります。既定の判定は `==` です。

長さを $n,m$ とすると、一致判定が定数時間なら $O(nm+n+m+1)$ 時間です。操作列を除く追加領域は $O(1+\min(n,m)+\log(\max(n,m)+1))$ です。

```cpp
const std::vector<int> source{1, 2, 3}, target{1, 3};
const auto alignment = sirkit::edit_alignment(source, target);
assert(alignment.distance == 1);
```

[操作列をたどる使用例](../Examples/edit_alignment_example.cpp)・[AtCoder Verify](../Verify/current/submissions/edit_alignment_sequence_matching.cpp)

[アルゴリズム解説](algorithms/edit_alignment.md)
