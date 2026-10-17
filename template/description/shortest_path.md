# 状態IDで最短路を求める

`ShortestPath` は、一般グラフや「位置×向き」「位置×時刻」の最短路に使います。
通常の4近傍の盤面なら、[GridSearch](grid_path.md) の方が短く書けます。

例えば、車の方向転換に費用があるなら「セル×向き」、予約されたセルへの同時進入を避けるなら「セル×時刻」を状態にします。ワープ・8方向移動・待機なども、自分で遷移を列挙できます。

## まず動かす

頂点に `0` から連続するIDを付け、次の頂点と費用を `emit` で渡します。
この例では、頂点0から頂点2への距離が5、経路が0→1→2になります。

```cpp
#include "ahc_grid.hpp"
#include <iostream>
#include <utility>
#include <vector>

int main() {
    std::vector<std::vector<std::pair<int, int>>> edges(3);
    edges[0] = {{1, 2}, {2, 7}};
    edges[1] = {{2, 3}};

    ahc::ShortestPath<> search(3);
    auto expand = [&](int from, auto emit) {
        for (auto [to, cost] : edges[from]) emit(to, cost);
    };
    search.dijkstra(0, expand);

    std::cout << search.distance(2) << '\n';  // 5
    for (int v : search.path_to(2)) std::cout << v << ' ';  // 0 1 2
    std::cout << '\n';
}
```

`expand` は、その場で合法な遷移を生成しても構いません。
同じ `search` を次の探索でも使うと、作業領域を再利用できます。

## 探索方法を選ぶ

| 呼び出し | 辺の費用 | 遷移の渡し方 |
| --- | --- | --- |
| `search.bfs(sources, expand)` | すべて1 | `emit(to)` |
| `search.zero_one_bfs(sources, expand)` | 0または1 | `emit(to, cost)` |
| `search.dijkstra(sources, expand)` | 有限・非負 | `emit(to, cost)` |

費用型の既定は `int64_t` です。小数を使う場合は `ShortestPath<double>` にします。
指定した探索方法に合わない費用は、例外になります。

## 始点を増やす

`sources` には1個のID、`std::vector<int>`、`{0, 2}` のような始点列を渡せます。
各始点の初期距離は0で、最も安く到達できる始点からの経路を求めます。

- 複数始点：`search.dijkstra({0, 2}, expand)`
- 始点ごとの初期費用：`search.dijkstra_from({{0, 0}, {2, 5}}, expand)`

始点の重複はまとめられます。空の始点列も使え、その場合は到達した頂点がありません。

## 目標・距離上限・同点の選び方

`SearchOptions<Cost>` を最後の引数へ渡します。すべて省略できます。

| 設定 | 使う場面 |
| --- | --- |
| `goal` | 目標の距離が確定したら終了する |
| `max_distance` | 初期費用を含め、上限以下だけを探索する |
| `tie_seed` | 最短距離を保ったまま、同点の経路の選び方を変える |

上の例の探索呼び出しは、次のように置き換えられます。

```cpp
ahc::SearchOptions<> options;
options.goal = 2;
options.max_distance = 10;
options.tie_seed = 123;
search.dijkstra(0, expand, options);
```

同じ入力とseedなら結果を再現できます。異なるseedで必ず別経路になるわけではありません。
費用そのものを変えて候補を作る場合は、[辺ノイズ](search_noise.md) を使います。

## 結果を読むときの注意

- `distance(v)` は距離、`path_to(v)` は始点・終点を含むID列です。
- `parent(v)` は直前の頂点、`root(v)` は選ばれた始点です。経路の出発点の親は `-1` です。
- `exhausted()==true` なら指定範囲を探索済みです。到達不能・上限外の距離は `-1`、経路は空になります。
- 目標で打ち切った後は、`settled(v)` を確認してから他の頂点の結果を読みます。未確定の結果を読むと例外になり、未確定だけでは到達不能と判断できません。

探索中は遷移・費用・始点を固定し、同じ `search` をcallbackから再実行しないでください。
探索中に例外が出た場合は `ready()==false` になり、次の探索まで結果を使えません。

## 状態を増やす

次の移動が向きや時刻で変わる場合は、それもIDに含めます。
[位置×向き・位置×時刻の実行例](../examples/grid_state_minimal.cpp) には、方向転換の費用と予約セルの回避を載せています。

状態数の積が `int` に収まることを確認し、必要なメモリも見積もります。
[状態の作り方](reference/shortest_path.md#状態を増やす)、[例外・数値の仕様](reference/shortest_path.md#失敗時の状態と数値)、[計算量・メモリ](reference/shortest_path.md#計算量と確保) は詳細仕様を参照してください。

## 操作ごとの計算量

全状態数を `V`、始点入力数を `K`、今回距離候補に登録した状態数を `R`、実際に `emit` した辺の延べ数を `E`、経路の状態数を `L` とします。`R` は未確定の候補も含みます。辺・費用を生成するcallbackの処理時間は、以下に別途加えてください。

| 操作 | 時間 | メモリ |
| --- | --- | --- |
| 構築・`reset` | O(V) | 基本領域O(V) |
| `bfs` | O(K + R + E + 1) | 基本領域に加え、FIFOキューO(R) |
| `zero_one_bfs` | O(K + R + E + 1) | 基本領域に加え、dequeは安全な上界としてO(R + E) |
| `dijkstra`・`dijkstra_from` | O(K + (R + E + 1) log(R + E + 2)) | 基本領域に加え、ヒープO(R + E) |
| `distance`・`parent`・`root`・`settled`・`settled_count` | 1回O(1) | 追加O(1) |
| `path_to` | O(L + 1) | 戻り値O(L) |

**Dijkstraのヒープは「1状態につき1個」ではありません。** 距離を改善するたびに候補を追加し、古い候補は取り出したときに捨てるため、辺数を含む上界で記載しています。

- `goal`・`max_distance` で途中終了すれば、触れた `R`・`E` に応じた処理になります。ただし最悪時は全体を探索し、基本領域O(V)も必要です。
- BFS・0/1 BFSの `tie_seed` は、展開する状態ごとの候補辺数を `d` として、合計O(Σ d log(d + 1))時間・最大O(max d)領域を追加します。出辺の多い一般グラフでは並べ替え費用に注意してください。Dijkstraの `tie_seed` は上表の計算量を変えません。
- 同じ探索器では作業領域の容量を再利用します。通常は全状態を初期化しませんが、初回・容量不足時に確保が入り、約2^31回に1回の世代番号の周回ではO(V)の初期化が入ります。

例えばNセルで4方向を状態に持つなら `V = 4N`、T段階の時刻を持つなら `V = TN`。状態を増やすほど、探索を途中で止めても基本領域は増えます。
