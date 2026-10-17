# 詳細仕様

型・引数・境界・例外・結果の寿命・計算量を確認するためのページです。
初めて使う場合は [使い方ガイド](../README.md) へ戻ってください。

| 部品 | 詳細仕様 | 使い方 |
| --- | --- | --- |
| `GridSearch`・壁・費用 | [grid_path](grid_path.md) | [盤面の経路探索](../grid_path.md) |
| `Grid`・`GridShape`・方向 | [grid](grid.md) | [グリッドの基本操作](../grid.md) |
| 盤面変換・矩形集計 | [grid_ops](grid_ops.md) | [盤面操作と集計](../grid_ops.md) |
| `Bfs4`・連結成分 | [grid_search](grid_search.md) | [連結成分と軽量BFS](../grid_search.md) |
| `ShortestPath` | [shortest_path](shortest_path.md) | [状態IDの最短路](../shortest_path.md) |
| `EdgeNoise` | [search_noise](search_noise.md) | [辺ノイズ](../search_noise.md) |

部品の仕様を書く場合は [仕様の雛形](_TEMPLATE.md) を使います。
正しさの検証履歴は `tests/` に置きます。性能測定のコード・生データ・詳細な履歴はローカル専用の `template/benchmarks/` に保存し、公開仕様には必要な条件・結果・未確認の範囲を残します。
