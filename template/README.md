# AHC グリッドライブラリ

**[ahc_grid.hpp](single_include/ahc_grid.hpp) を1ファイルコピーすれば使えます。**
C++17・標準ライブラリのみ。提出コードの先頭へ中身を貼り付けても使えます。

## まず壁ありBFSを動かす

`#` が壁、`.` が通れるマスです。

```cpp
#include "ahc_grid.hpp"
#include <iostream>

int main() {
    auto moves = ahc::GridMoves4::from_strings({
        "...",
        ".#.",
        "..."
    });
    ahc::GridSearch<> search(moves.shape());
    const ahc::Cell start{0, 0}, goal{2, 2};

    search.run_to(start, goal, moves);
    std::cout << search.distance(goal) << '\n';      // 4
    std::cout << search.directions_to(goal) << '\n'; // 例: RRDD
}
```

`main.cpp` と `ahc_grid.hpp` を同じディレクトリに置き、`g++ -std=c++17 -O2 main.cpp` でコンパイルできます。
全マスへの距離を求めるなら `search.run(start, moves)` にします。

## やりたいことから選ぶ

| やりたいこと | ガイド |
| --- | --- |
| 壁ありBFS、0/1費用、コスト付き探索、ランダムな経路 | [盤面の経路探索](description/grid_path.md) |
| 盤面を持つ、座標とIDを変換する、4/8近傍を回す | [グリッドの基本操作](description/grid.md) |
| ピースを回転・貼付する、矩形内の壁や得点を集計する、被覆数をまとめて作る | [盤面操作と集計](description/grid_ops.md) |
| 連結成分、結果配列を直接使う軽量BFS | [連結成分と軽量BFS](description/grid_search.md) |
| 向き・時刻を状態に含める、一般グラフを探索する | [状態IDの最短路](description/shortest_path.md) |
| 自作の探索に固定ノイズだけ加える | [辺ノイズ](description/search_noise.md) |

各ガイドに具体的な用途、動く使用例、操作ごとの時間・メモリ計算量を載せています。型・例外・寿命や計算量の詳しい条件は [詳細仕様](description/reference/README.md) を使ってください。
そのまま動くコードは [使用例一覧](examples/README.md) にあります。

## 速度・検証・開発

[正しさの検証](tests/results/grid-specialized.md) · [変更・ビルドの手順](DEVELOPING.md)

性能測定コードと結果はローカル専用の `benchmarks/` に保存し、Gitには含めません。
