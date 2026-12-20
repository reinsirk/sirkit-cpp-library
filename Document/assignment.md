# 最小費用割当

行ごとに異なる列を選び、選んだ要素の合計を最小化します。負の費用と横長の行列にも対応します。

```cpp
std::vector<std::vector<std::int64_t>> cost{{8, 1, 4}, {2, 5, 3}};
auto result = sirkit::minimum_assignment(cost);
```

## `minimum_assignment`

```text
AssignmentResult minimum_assignment(std::span<const std::vector<std::int64_t>> cost);
```

費用行列は $n$ 行 $m$ 列で、$n \le m$ が必要です。列番号は0始まりです。最適解が複数あれば、そのうち1つを返します。戻り値の `cost` は最小の合計費用、`column[i]` は行 $i$ に割り当てた列です。空行列の結果は費用0・空の割当です。各費用の絶対値は `INT64_MAX/(2*n+3)` 以下です。

初期化で全行を割り当てられれば $O(nm)$ 時間、最悪で $O(n^2m)$ 時間です。追加領域は $O(n+m)$ です。

[使用例](../Examples/assignment_example.cpp) ／ [Verify](../Verify/current/submissions/assignment.cpp)

[アルゴリズム解説](algorithms/assignment.md)
