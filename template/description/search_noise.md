# 辺の費用にノイズを加える

`with_edge_noise` は、元の費用へ非負ノイズを加えた費用関数を作ります。
seedを変えて経路候補を作りたいときに使え、同じseed・同じ辺のノイズは呼び出す順序や回数で変わりません。

例えば、複数の経路を順番に配置する探索で、毎回同じ通路ばかり使う初期解を変えたいときに使います。seedを変えて候補を作り、元の評価値で採用する候補を選びます。各回の探索中はseedを固定します。

## まず動かす

```cpp
#include "ahc_grid.hpp"
#include <iostream>

int main() {
    auto moves = ahc::GridMoves4::from_strings({"...", "..."});
    ahc::Grid<int> costs(moves.shape(), 1);
    ahc::GridSearch<double> search(moves.shape());

    auto cost = ahc::with_edge_noise(ahc::enter_cost(costs), 0.25, 123);
    search.dijkstra_to(ahc::Cell{0, 0}, ahc::Cell{1, 2}, moves, cost);

    std::cout << search.distance(ahc::Cell{1, 2}) << '\n';
    std::cout << search.directions_to(ahc::Cell{1, 2}) << '\n';
}
```

この例の各移動費用は `1 + [0, 0.25]` になります。
戻り値は常にdoubleなので、探索側も `GridSearch<double>` または `ShortestPath<double>` にします。

## 設定と使い分け

| 引数 | 意味 |
| --- | --- |
| `amplitude` | ノイズの最大値。有限・非負で、0ならノイズなし |
| `seed` | 別のノイズを作るための値 |
| `symmetric=true` | 辺の両向きでノイズだけを同じにする。既定はfalse |

**ノイズを加えると、元の費用での最短経路は保証されません。**
元の最短距離を保って同点だけを選び直す場合は、探索設定の `tie_seed` を使います。

元の問題の評価値は、復元した経路から別に計算します。
基礎費用は探索中に変えず、`enter_cost` で参照する盤面は費用関数を使い終わるまで保持してください。

ノイズだけを取り出すには `ahc::EdgeNoise(amplitude, seed)` を使います。

## 操作ごとの計算量

| 操作 | 時間 | メモリ |
| --- | --- | --- |
| `EdgeNoise` の構築・設定値の取得 | O(1) | O(1) |
| `noise(from, to)` | 1辺O(1) | 追加O(1)、動的確保なし |
| `with_edge_noise(base_cost, ...)` の作成 | 基礎費用関数のコピー／moveの費用 + O(1) | 基礎費用関数の保持分 + O(1) |
| 作成した費用関数の呼び出し | 基礎費用の計算時間 + O(1) | ノイズ部分の追加O(1) |

辺数分のノイズ配列は作りません。探索中にE回費用を求めるなら、ノイズ生成の追加時間はO(E)です。探索全体の計算量は [GridSearch](grid_path.md#操作ごとの計算量)・[ShortestPath](shortest_path.md#操作ごとの計算量) を参照してください。seedを変えてM回探索する場合は、そのM回分の費用がかかります。

[API・例外・数値・参照寿命の詳細](reference/search_noise.md) を参照してください。
