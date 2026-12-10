# Floor Sum の重み付き和と二乗和の仕組み

高さ $q_i=\lfloor(ai+b)/m\rfloor$ の列に、$y=0,\ldots,q_i-1$ の点があると考えます。$\sum_i q_i$ は点の個数、$\sum_i i q_i$ は横座標の和、$\sum_i q_i(q_i-1)/2$ は縦座標の和です。

$a,b$ を法で割った商の部分は、$q_i$ に一次式を足したものです。二乗に関わる項を展開すると、定数と $i,i^2$ の和、残りの高さの3種類の集計だけが要ります。法で割った余りの部分は階段を転置して数えます。横座標と縦座標の役割が交換されるので、転置後にも同じ3種類を追えば元に戻せます。負の係数は商の取り出しで処理し、等式の最後に答えを法 $2^{64}$ へ写します。互除法と同様に法が縮み、各段の更新が定数回なので $O(\log(m+1))$ 時間です。

## 参考資料

- [AtCoder Library の sum_floor_linear 仕様](https://atcoder.github.io/ac-library/production/document_ja/math.html)

[Floor Sum の重み付き和と二乗和](../floor_sum_moments.md)
