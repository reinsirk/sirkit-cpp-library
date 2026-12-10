// SPDX-License-Identifier: CC0-1.0
// 参考（区間併合と辺数の調整）: https://arxiv.org/html/2611.37194v1
// 参考（同じ費用の経路の交換）: https://arxiv.org/html/2408.00227v1#S3
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/fixed_link_monge_shortest_path.md
//
// API一覧
// fixed_link_monge_shortest_path(n,k,cost): 0..n-1の完全な前向きDAGで、0からn-1へちょうどk辺の最短路。
// FixedLinkMongePath<T>{weight,vertices}: 最小重みと始点・終点を含む頂点列。同値なら最適経路の1つ。
// n>=2なら1<=k<n。n=1,k=0では重み0・頂点列{0}。cost(a,b)はa<bの辺の重みを返す。
// cost(a,c)+cost(b,d)<=cost(a,d)+cost(b,c)（a<b<c<d）が必要。負の重みも可。
// T{}は0。加減算・順序比較を正確に行えること。計算途中の値もTに収まること。
// n>=2ではh=min(k-1,n-1-k)。重み取得とTの演算がO(1)なら時間O(n log(h+2))・領域O(n)。
