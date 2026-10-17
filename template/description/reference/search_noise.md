# 辺に固定ノイズを加える（詳細仕様）

[使い方ガイドへ戻る](../search_noise.md)

**実装済み。C++17、標準ライブラリのみ。** [search_noise.hpp](../../src/search_noise.hpp) は辺の両端とseedから非負ノイズを決める。同じ辺は何回呼んでも同じ値になり、探索中の費用を固定できる。

```cpp
#include "ahc_grid.hpp"

auto moves = ahc::GridMoves4::from_strings({"...", "..."});
ahc::Grid<int> costs(moves.shape(), 1);
ahc::GridSearch<double> search(moves.shape());
auto cost = ahc::with_edge_noise(ahc::enter_cost(costs), 0.25, 123);
search.dijkstra_to(ahc::Cell{0, 0}, ahc::Cell{1, 2}, moves, cost);
```

ノイズ付き費用で最短になる経路を返す。**元の費用での最短距離を保ちたいなら `SearchOptions::tie_seed` を使う。** 費用ノイズは遠回りも許す候補生成向けで、元の問題の評価値は復元した経路から別に求める。

| API | 意味 |
| --- | --- |
| `EdgeNoise(amplitude, seed, symmetric=false)` | ノイズ関数を作る。振幅は有限の非負double |
| `noise(from, to)` | `[0, amplitude]` のdouble。呼出し順・回数に依存しない |
| `amplitude()` / `seed()` / `symmetric()` | 設定値の取得 |
| `with_edge_noise(base_cost, amplitude, seed, symmetric=false)` | `base_cost(from,to) + noise(from,to)` を返す関数を作る |

振幅0ではノイズは厳密に0。通常は有向辺ごとに値を持ち、`symmetric=true` なら両向きの**ノイズだけ**を一致させる。基礎費用や通行条件は対称化しない。`EdgeNoise` はコピー可能で、動的な乱数生成器や辺数分の配列を持たない。固定ハッシュから53bitを取り出してスケールし、丸めによって上端の振幅と等しくなることも許す。厳密な独立乱数や経路の一様抽出は保証しない。

`base_cost` は算術型の有限・非負値を返す。戻り値は常にdoubleなので、ノイズ付き探索には `GridSearch<double>` または `ShortestPath<double>` を使う。大きな整数をdoubleへ変換すると正確に表せない場合があり、振幅0でも基礎費用の整数としての厳密性までは保証しない。

不正な振幅・基礎費用は `invalid_argument`、doubleへの変換範囲超過や加算で非有限値になった場合は `overflow_error`。ノイズ関数自身は頂点IDの範囲を検査しない。探索側が有効なIDを渡す前提で、32bitの各IDを組み合わせて使う。

関数オブジェクトは値で保持する。move専用の関数も渡せるが、その場合は `with_edge_noise` の戻り値もmove専用になる。参照キャプチャ先や `std::ref` の対象は利用者が保持する。関数自身に状態があっても、探索中の同じ辺の基礎費用は変えない。ノイズ生成はO(1)、追加メモリO(1)、確保なし。基礎費用の呼出し・関数のコピーの費用は別。

[テスト](../../tests/search_noise_test.cpp) は再現性、呼出し順独立、対称性、値域、seed変更、0振幅、型と例外、move専用関数の保持を検証する。[盤面の統合テスト](../../tests/grid_path_test.cpp) は固定したノイズ付き辺表を作り、独立Floyd法と距離を照合する。結果は [検証記録](../../tests/results/search-expanded.md) を参照。ノイズ付き盤面探索の性能測定はローカル専用の `template/benchmarks/` に保存している。ノイズ生成単独の速度や、ノイズによる解品質の改善は未測定。
