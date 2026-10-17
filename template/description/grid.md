# 盤面を持つ・近くのマスを調べる

`Grid<T>` は値を持つ盤面、`GridShape` は座標と近傍だけを扱います。座標は0始まりの `(行, 列)` です。

使うのは、**1マスを変更した後に隣接マスだけ再評価する**、**駒を1歩動かす**、**壁までの見通しを調べる**といった場面です。すでに盤面の配列があるなら、`GridShape` だけ追加して座標変換と近傍列挙を使えます。

## まず使う

文字盤面を作り、`(1,1)` に隣接する壁以外のマスを `*` にします。

```cpp
#include "ahc_grid.hpp"
#include <iostream>

int main() {
    auto board = ahc::from_strings({"..#", "..."});
    const auto& shape = board.shape();
    int center = shape.id(1, 1);

    for (int next : shape.neighbors4(center)) {
        if (board[next] != '#') board[next] = '*';
    }
    for (const auto& row : ahc::to_strings(board)) {
        std::cout << row << '\n';
    }
    // 出力: .*#
    //       *.*
}
```

4近傍は **上・右・下・左** の順で、盤外は自動で除かれます。壁の判定は自分で書きます。

## 値を読む・書く

```cpp
ahc::Grid<int> cost(3, 4, 1);  // 3行4列、初期値1
cost(1, 2) = 7;               // 行・列でアクセス
int id = cost.shape().id(1, 2);
int value = cost[id];         // 同じマスをIDで読む。7
auto pos = cost.shape().coord(id);  // pos.row == 1, pos.col == 2
cost.fill(0);                 // 全マスを0にする
```

IDは `row * width + col` です。`board[id]`・`board(row,col)` は有効な位置を渡す前提です。範囲を検査したい場合は `board.at(...)` を使います。

すでに配列を持っているなら `ahc::GridShape shape(H, W);` だけ使えます。値のコピーや新しい盤面の確保は不要です。

## 近傍以外も調べる

- **斜めを含む8近傍**：`shape.neighbors8(id)`。
- **1歩進む**：`shape.step(id, ahc::Dir4::Right)`。盤外なら空の `std::optional`。
- **端から反対側へ回る**：`shape.wrapped_step(id, direction)`。
- **座標が盤内か**：`shape.contains(row, col)`。IDなら `contains_id(id)`。
- **障害物を無視した距離**：`ahc::manhattan(a, b)`。`a`・`b` は `ahc::Cell{row,col}`。

一直線に進み、壁を見つけたら止める例です。始点自身は処理しません。

```cpp
shape.for_each_ray(center, ahc::Dir4::Right, [&](int next) {
    if (board[next] == '#') return false;  // このマスで停止
    board[next] = '*';
    return true;
});
```

方向には `Up`・`Right`・`Down`・`Left` があり、`ahc::opposite(d)` で逆向きを得られます。

## 操作ごとの計算量

`N = H × W`、`R` は直線走査で実際に調べるセル数です。要素1個のコピー・代入とコールバック1回を `O(1)` とします。「追加メモリ」は戻り値を含み、既存の盤面は含みません。

| 操作・API | 使う場面 | 時間 | 追加メモリ |
| --- | --- | --- | --- |
| `GridShape(H, W)` | 値の配列を持たず、座標・近傍だけ扱う | O(1) | O(1) |
| `id`・`coord`・`contains`・`contains_id` | 座標とIDの変換、盤外判定 | O(1) | O(1) |
| `neighbors4/8`・`for_each_neighbor4` | 変更マスの周囲を再評価する | O(1)：最大4/8セル | O(1)、動的確保なし |
| `step`・`wrap`・`wrapped_step` | 1歩移動、端をまたぐ移動 | O(1) | O(1) |
| `for_each_ray` | 壁や盤端までの見通し・直進 | O(R + 1) | O(1) |
| `manhattan`・`chebyshev`、方向変換の各関数 | 障害物を無視した距離、旋回、方向文字の変換 | O(1) | O(1) |
| `Grid<T>(H, W, value)`・盤面のコピー | 盤面を作る、独立した候補状態を持つ | O(N) | O(N) |
| `grid[id]`・`grid(r,c)`・`at` | 1セルを読む・書く | O(1) | O(1) |
| `shape`・寸法照会・`data`・`begin/end` | 形状や内部配列を参照する | O(1) | O(1)、コピーなし |
| `fill(value)` | 全セルを同じ値にする | O(N) | O(1) |
| `reset(H, W, value)` | 新しい寸法・値の盤面に置き換える | O(N) + 旧要素の破棄 | O(N)、新たに確保 |
| ムーブ構築・`swap` | 配列の所有権を移す・交換する | O(1) | O(1) |
| `from_strings` / `to_strings` | 文字盤面の入力・出力に変換する | O(H + N) | それぞれ O(N) / O(H + N) |

コピー代入・ムーブ代入では、代入先の旧要素を破棄する費用もかかります。自作セル型の破棄が1個 `O(1)` なら旧セル数に比例し、`int`・`char` のような型は個別の破棄処理が不要です。空盤面の `O(N)` 操作にも定数の処理は残り、文字列変換は幅0でも行数分を処理します。

## 使うときの注意

- `neighbors4/8` は盤内の位置を返すだけです。セルの壁・辺の壁・8近傍の角抜け禁止は判定しません。
- `Grid<bool>` は使えません。フラグの盤面には `Grid<std::uint8_t>` を使います。
- 探索の候補ごとに盤面をコピーすると毎回 `O(N)` です。局所変更で済む場合は変更セルだけを保存し、棄却時に戻します。
- 空盤面には有効なIDがありません。周期境界の操作も空盤面には使えません。
- 近傍列挙は動的確保なしです。大量に繰り返す場合は、同じ順序で処理する `for_each_neighbor4(id, callback)` も使えます。

## 次に使うもの

回転・切出し・矩形和は [盤面操作と集計](grid_ops.md)、壁や費用付きの経路探索は [GridSearch](grid_path.md) を使います。

全API、境界条件、例外、参照の寿命は [詳細仕様](reference/grid.md) を参照。
