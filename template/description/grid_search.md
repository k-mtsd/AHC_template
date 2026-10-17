# 連結成分を調べる・単位費用で全探索する

普通の経路探索には [GridSearch](grid_path.md) を使ってください。ここでは、セルの連結成分をまとめて求める関数と、単位費用で全探索する `Bfs4` を紹介します。

**壁を追加した結果、通路が分断されたか**、**空き領域のうち最大のものはどれか**を調べるなら `connected_components4`。**複数の拠点から全セルへの距離と最寄り拠点を求める**なら `Bfs4` の複数始点探索が使えます。

## まず連結成分を求める

壁以外のセルを上下左右でつなぎ、各領域に番号を付けます。

```cpp
#include "ahc_grid.hpp"
#include <iostream>

int main() {
    auto board = ahc::from_strings({"..#..", "..#.."});
    auto components = ahc::connected_components4(board.shape(), [&](int id) {
        return board[id] != '#';
    });

    std::cout << components.count() << '\n';  // 2領域
    int label = components.labels(0, 0);
    std::cout << components.sizes[label] << '\n';  // 左の領域は4マス
    // 壁のセルのラベルは -1
}
```

`labels` は各セルの成分番号、`sizes[label]` はその成分のセル数です。壁のラベルは `-1` なので、サイズを読む前に `label >= 0` を確認します。

この関数が扱うのは、指定した条件を満たす**セル同士の無向4近傍**です。辺ごとの壁や一方通行の条件は指定できません。

特定の色だけを通行可能にして、その色の領域を調べることもできます。全色を一度に色ごとに分ける機能や、盤面変更後に成分だけを差分更新する機能はありません。

## Bfs4を使う場面

全到達領域を単位費用で調べ、距離・親・最寄り始点の配列を直接読みたい場合に使います。

```cpp
#include "ahc_grid.hpp"
#include <iostream>

int main() {
    auto board = ahc::from_strings({"...", ".#.", "..."});
    ahc::Bfs4 bfs(board.shape());
    int start = board.shape().id(0, 0);
    int goal = board.shape().id(2, 2);
    auto can_step = [&](int from, int to) {
        return board[from] != '#' && board[to] != '#';
    };

    bfs.run(start, can_step);
    std::cout << bfs.distance(goal) << '\n';  // 4。到達不能なら-1
    auto path = bfs.path_to(goal);           // 始点・終点を含むID列

    bfs.run({start, goal}, can_step);        // 2始点から同時に探索
    int nearest = bfs.root(board.shape().id(0, 2));
    std::cout << nearest << '\n';            // 0。同距離なら先の始点
}
```

壁のない盤面なら `bfs.run(start)` だけで探索できます。`can_step(from,to)` には辺の壁や一方通行の条件も書けます。

## 操作ごとの計算量

`N = H × W`、`K` は渡した始点数（重複も含む）、`L` は復元経路のセル数、`C` は連結成分数です。通行判定1回を `O(1)` とします。

| 操作・API | 得られるもの・用途 | 時間 | メモリ・確保 |
| --- | --- | --- | --- |
| `Bfs4(shape)`・`reset(shape)` | 距離・親・最寄り始点・キューを準備する | O(N) | O(N)、4本の `int` 配列を確保 |
| `run(start)` / `run(sources)` | 到達可能な全セルの距離と経路を計算する | O(N + K) | 準備した領域を再利用、通常は追加確保なし |
| `distance`・`parent`・`root`・`reached` | 1セルの距離・親・最寄り始点・到達可否 | O(1) | 追加なし |
| `visited_count`・`ready`・`shape` | 到達セル数・結果の有無・盤面の形状 | O(1) | 追加なし |
| `distances`・`parents`・`roots` | 全結果配列への読み取り専用参照 | O(1) | コピーなし。参照先は次の探索で上書き |
| `path_to(goal)` | 始点・終点を含む経路を独立した配列で得る | O(L + 1) | 戻り値に O(L)。到達不能は空 |
| `Bfs4` のコピー / 結果配列のコピー | 前回結果を保存する | O(N) | O(N)、独立した配列を確保 |
| `connected_components4` | 全セルの領域番号と、領域ごとの面積を求める | O(N) | 戻り値 O(N + C)、一時キュー O(N)。毎回確保 |
| `components.count()`・`labels[id]`・`sizes[label]` | 成分数・所属領域・領域の面積を読む | O(1) | 追加なし |

距離・親・最寄り始点は、到達不能なら `-1`。始点の親も `-1` です。`run` に自身の結果配列を始点列として渡す場合だけ、始点退避に追加 `O(K)` の時間・メモリが必要です。空盤面でも定数の処理は残ります。

## 使うときの注意

- `Bfs4` は毎回全配列を初期化します。同じオブジェクトを再利用すると確保は省けますが、全初期化は省けません。近くの目標だけを調べるなら [GridSearch](grid_path.md) を使います。
- 始点は通行条件によらず距離0で登録されます。壁を始点にしたくない場合は、呼び出す前に確認します。
- 探索中は壁・通行条件を変更しません。`can_step` は未訪問の隣接先にだけ呼ばれます。
- 次の `run` で結果は上書きされます。配列を残すならコピーします。`path_to` の戻り値は独立しています。
- 結果は正常に探索を終えてから読みます。探索途中で例外になった場合は無効です。`ready()` で結果の有無を確認できます。
- 壁を変えたら探索・連結成分は再計算します。セル1個の変更でも自動で結果が更新されるわけではありません。

## 詳しい仕様

複数始点の同点順序、失敗時の状態、結果参照の寿命は [詳細仕様](reference/grid_search.md) を参照。0/1費用・Dijkstra・距離上限・目標打切りは [GridSearch](grid_path.md) にあります。
