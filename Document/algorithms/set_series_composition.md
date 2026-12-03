# 集合冪級数の合成・Power Projectionの仕組み

集合冪級数 $g$ の空集合の係数を $c$ とし、$h=g-c$ とします。$h$ の積で非零の寄与が生じるには、すべての因子に空でない互いに素な集合を割り当てる必要があります。要素が $n$ 個なら $h^{n+1}=0$ です。したがって $f(g)$ は $f(c+x)$ の先頭 $n+1$ 項だけを $h$ へ代入して求められます。

Power Projectionは、各 $g^k$ の係数と重みの内積を取ります。合成が多項式の係数を各 $g^k$ の寄与へ配るのに対し、内積は同じ寄与を各 $k$ へ集めるので、計算を転置したものです。空でない集合を使う部分は、集合サイズ別ゼータ変換を使う計算としてまとめられます。

集合サイズ $0,\ldots,n$ の各組を $2^n$ 個の添字で処理する費用が $O((n+1)^2 2^n)$、定数項に対応する変換が長さ $M$ の多項式について $O((n+1)M)$ 回です。

## 参考資料

- [Björklund ほか Fourier Meets Möbius](https://www.cs.helsinki.fi/u/mkhkoivi/publications/stoc-2007.pdf)

[集合冪級数の合成・Power Projection](../set_series_composition.md)
