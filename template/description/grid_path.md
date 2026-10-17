# 盤面で経路を探す

[ahc_grid.hpp](../single_include/ahc_grid.hpp) をコピーして使う。上下左右の移動に対応し、壁・費用・探索方法を引数で指定する。C++17、追加ライブラリは不要。

## いつ使うか

| やりたいこと | 選ぶ操作 |
| --- | --- |
| 壁を避けて最少手数で目的地へ行く | BFSの `run_to` |
| 無料の移動と、1回分の費用がかかる移動を組み合わせる | 0/1 BFS |
| 地形・通行料などの合計費用を最小にする | Dijkstra |
| 複数の拠点から各セルへの最小費用と担当拠点を求める | 複数始点の `run` と `root` |
| 探索に渡す経路候補をseedごとに変える | 最短距離を保つなら `tie_seed`、遠回りも許すなら費用ノイズ |

向きや時刻でも次の移動が変わる場合は、[状態を増やせるShortestPath](shortest_path.md) を使う。

## 壁を避けるBFS

```cpp
#include "ahc_grid.hpp"
#include <iostream>

int main() {
    auto moves = ahc::GridMoves4::from_strings({"..#..", ".....", "....."});
    const ahc::Cell start{0, 0}, goal{0, 4};
    ahc::GridSearch<> search(moves.shape());

    search.run_to(start, goal, moves);
    std::cout << search.distance(goal) << '\n';      // 6。
    std::cout << search.directions_to(goal) << '\n'; // U/R/D/Lの移動列。
    auto cells = search.cell_path_to(goal);          // 始点・終点を含む座標列。
}
```

`#` が通れないセル。`set_blocked(p)` でセルを、`set_wall(p, ahc::Dir4::Right)` で右隣との辺を塞げる。最後の引数に `false` を渡すと解除する。

`run_to` は目標で止まり、`run(start, moves)` は到達できる全セルを調べる。目標へ到達できなければ距離は `-1`、経路は空になる。

以下のコードは、この例の `main` 内に順に追加して試せる。

## 0/1の費用を最小化する

```cpp
ahc::Grid<int> cost(moves.shape(), 0);
cost(1, 2) = 1;
ahc::GridSearchOptions<> options;
options.algorithm = ahc::SearchAlgorithm::ZeroOneBfs;

search.run_to(start, goal, moves, options, ahc::enter_cost(cost));
std::cout << search.distance(goal) << '\n'; // 0。下の行を回れば通過料は不要。
```

`enter_cost(cost)` は移動先のセルの費用を使う。始点の費用は含めない。0/1 BFSは、各移動の費用が厳密に0か1のときに使う。

## 一般の非負費用を最小化する

```cpp
cost.fill(1);
cost(1, 2) = 9;
options.algorithm = ahc::SearchAlgorithm::Dijkstra;

search.run_to(start, goal, moves, options, ahc::enter_cost(cost));
std::cout << search.distance(goal) << '\n'; // 8。高いセルを避ける。
```

辺ごとの費用なら、最後の引数に `[](int from, int to) { return ...; }` を渡す。通行条件は別なので、壁を巨大な費用で表す必要はない。

`GridSearch<>` の距離は `int64_t`。小数費用を使う場合は、探索器と設定を `GridSearch<double>`・`GridSearchOptions<double>` に揃える。Dijkstraの費用は有限・非負にする。

## 違う経路の候補を作る

最短距離を保ち、同点の経路を選ぶ順序だけ変えるなら `tie_seed` を指定する。BFS・0/1 BFS・Dijkstraで使える。

```cpp
ahc::GridSearchOptions<> ties;
ties.tie_seed = 42;
search.run_to(start, goal, moves, ties); // BFS。距離は6のまま。
```

遠回りも許して候補を変えるなら、Dijkstraの各辺の費用に0〜幅の固定ノイズを足す。

```cpp
ahc::GridSearch<double> noisy_search(moves.shape());
ahc::GridSearchOptions<double> noisy;
noisy.algorithm = ahc::SearchAlgorithm::Dijkstra;
noisy.noise = ahc::NoiseOptions{0.2, 42}; // ノイズ幅、seed。
noisy_search.run_to(start, goal, moves, noisy, ahc::enter_cost(cost));
auto candidate = noisy_search.cell_path_to(goal);
```

ノイズは各辺で固定され、同じ入力・seedなら再現できる。返る距離にはノイズも含まれるので、元の費用で評価する場合は経路から計算する。ノイズには浮動小数の距離型が必要。

どちらもseedを変えたときの経路変更や、一様な抽出は保証しない。設定を使い回す場合は `options = {};` で初期状態へ戻せる。

## 複数始点・近場だけの探索

```cpp
search.run(std::vector<ahc::Cell>{{0, 0}, {2, 4}}, moves);
int nearest = search.root(goal); // 選ばれた始点のセルID。この例は14。

ahc::GridSearchOptions<> nearby;
nearby.max_distance = 3;
search.run(start, moves, nearby); // 距離3以下の全セルを調べる。
```

`root`・`parent` はセルID、`path_to` はID列を返す。IDは `row * width + col`。座標で指定するときは `ahc::Cell{row, col}` と書く（裸の `{0, 1}` はIDが0と1の2始点）。

## 結果を読むときの注意

- `run_to` の後は、目標以外の距離を読む前に `settled(v)` を確認する。未確定セルは到達不能と区別できず、距離や経路の取得は例外になる。
- `run` が全探索を終えた後は、到達不能・距離上限外の距離は `-1`。0費用の辺は上限に達しても探索する。
- 壁セルを始点に指定しても距離0で登録される。開始可能かの確認が必要なら `moves.blocked(start)` を使う。
- 盤面・通行条件・費用の形状を揃え、探索中は変更しない。`enter_cost` が借りる費用盤面は、探索が終わるまで保持する。

探索器は作業領域を再利用できるので、反復する場合も同じ `search` でよい。各呼び出しで前回の結果を置き換える。

## 操作ごとの計算量

全セル数を `N = H × W`、始点入力数を `K`、今回距離候補に登録したセル数を `R`、復元する経路のセル数を `L` とする。`R` は未確定の候補も含み、`settled_count()` とは異なる。通行判定・費用計算がO(1)の4近傍での値。

| 操作 | 時間 | メモリ |
| --- | --- | --- |
| `GridMoves4`・`GridSearch` の構築、探索器の `reset` | O(N) | 保持領域O(N) |
| `GridMoves4::from_strings` | O(H + N) | 盤面と作業用にO(N) |
| `set_blocked`・`set_wall`・`set_directed_wall` | 1回O(1) | 追加O(1) |
| `blocked`・`moves(from, to)` | 1回O(1) | 追加O(1) |
| BFS・0/1 BFSの `run` / `run_to` | O(K + R + 1) | 基本領域O(N)に加え、キューO(R) |
| Dijkstraの `run` / `run_to`・`dijkstra_from` | O(K + (R + 1) log(R + 2)) | 基本領域O(N)に加え、ヒープO(R) |
| `distance`・`parent`・`root`・`settled`・`settled_count` | 1回O(1) | 追加O(1) |
| `path_to`・`cell_path_to`・`directions_to` | O(L + 1) | 戻り値・作業用にO(L) |

- **全体を探索すると `R ≤ N`**。単一始点ならBFS・0/1 BFSはO(N)、DijkstraはO(N log(N + 1))。`run_to` や距離上限は探索範囲を減らせるが、最悪の計算量は同じ。
- **反復時は探索器を再利用する**。通常は全セルの初期化が不要だが、初回・容量不足時はキューなどを確保し直す。約2^31回に1回の世代番号の周回ではO(N)の初期化が入る。確保した容量は次回も保持する。
- **複数始点をまとめて1回探索する**。始点ごとの探索をK回実行するわけではない。`vector<Cell>` は毎回O(K)時間・一時領域でID列に変換するため、繰り返すなら `vector<int>` を使える。
- **乱択は定数倍の処理を増やす**。4近傍の `tie_seed` は上の計算量を変えないが、ハッシュ計算や最大4辺の並べ替えが加わる。費用ノイズも1辺あたりO(1)を追加する。

`enter_cost` の作成・数値の取得はO(1)。`reverse_edges` の作成費用は渡す関数のコピー／move次第で、`reverse_edges(moves)` はO(N)のコピーになる。`reverse_edges(std::ref(moves))` ならO(1)で借用する。壁や費用の変更後は、必要に応じて探索をやり直す。

始点ごとの初期費用、一方通行、逆向き探索、全API・例外・計算量は [詳細仕様](reference/grid_path.md) を参照。向きや時刻も状態に含める場合は [ShortestPath](shortest_path.md) を使う。
