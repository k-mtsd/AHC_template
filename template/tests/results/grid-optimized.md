# グリッド探索の最適化と反復利用の検証

以下は確認当時の構成・コマンドを残した記録です。`template/benchmarks/` は現在ローカル専用でcloneには含まれず、通常テストには不要です。

確認日：2026-10-16。状態：成功。`ShortestPath` の世代印・同点乱択・0/1キューと、`GridMoves4` の隣接判定を最適化した。公開API、距離、同点時の経路選択、入力検査の契約は維持する。性能の記録（`template/benchmarks/archive/results/grid-optimized.md`）は別にまとめる。

## ビルド・実行

Ubuntu 22.04.5 LTS / WSL2、Intel Core i7-12700、g++ 13.1.0、Python 3.10.12。C++17、標準ライブラリのみ。共通フラグは `-Wall -Wextra -Wpedantic -Werror`。

```sh
python3 template/amalgamate.py --check
python3 template/build.py test examples bench --release --build-dir /tmp/ahc-grid-opt-release
ASAN_OPTIONS=detect_leaks=0 python3 template/build.py test examples --sanitize --build-dir /tmp/ahc-grid-opt-sanitize
```

最終ソースで7テスト・6使用例をRelease（`-O3 -DNDEBUG`）とASan/UBSan（`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`）で実行し、26実行が成功。全7ベンチマークもReleaseでビルドした。LeakSanitizerはptrace環境の制約により無効化しており、リーク検査は未実施。

## 追加した回帰検証

- [最短路テスト](../shortest_path_test.cpp)：73頂点の作業領域を600回再利用し、BFS・0/1 BFS・開始費用付きDijkstra、空始点、目標打切り、距離上限、同点乱択、callback失敗、コピー・ムーブを切り替える。毎回新しく構築した探索器と、距離・親・始点・経路・確定状態を照合した。既存の独立最短路参照との比較も全実行した。
- 確定済み頂点へ向かう辺も、ID・費用が不正なら従来どおり拒否する。同点乱択のために候補を減らしても検査を飛ばさないことを確認した。
- BFSのFIFOは各頂点を1回だけ登録するため、取り出し時の重複検査と緩和時の旧距離比較を省略した。int8_tの距離127から、既登録・未確定の距離127の頂点へ辺がある場合にも、加算時のoverflowを従来どおり検出する。
- [壁と盤面のテスト](../grid_path_test.cpp)：縦横それぞれ0〜4の全形状で、セル壁・辺壁の変更後、全ID対の通行可否を座標による独立参照と比較した。幅1・幅2、左右の行またぎ、空盤面、範囲外ID、コピー・ムーブも扱う。
- [統一入口のテスト](../grid_unified_test.cpp)：既存の360通りの算法・設定とFloyd法との比較、ノイズ・例外時の結果保持も成功した。

補助検証として、旧版と新版に同じランダム有向グラフを与えた。`mt19937(87142)`、頂点数1〜40、各150試行の計6,000件で、各頂点の出次数0〜14（重複・自己辺あり）、BFS・0/1・Dijkstra、目標・距離上限・乱択・複数の開始費用を組み合わせた。正常結果、探索完了状態、確定数・集合、距離・親・始点・全経路が一致した。この照合は独立最短路との正しさ検証を置き換えない。

通常の32bit世代番号を実際に約21億回進める試験は行っていない。周回の補助検証では一時コピーの印と世代だけを8bitに狭め、同じ最短路テストを実行した。複数回の周回後も成功した。配布ヘッダの型は32bitのまま。

## 単一ヘッダと管理境界

新しい一時ディレクトリに [ahc_grid.hpp](../../single_include/ahc_grid.hpp) だけを配置し、7テスト・6使用例のincludeを単一ヘッダに差し替えてReleaseで実行した。分割ヘッダ・研究資料を置かず、環境のincludeパスも外した13実行が成功した。

単一ヘッダの2翻訳単位でのリンク・実行、単一版と分割版の両include順も成功。生成器と6ヘッダだけのコピーでは、同期検査→意図的な生成物の不一致を拒否→再生成→byte単位の一致を確認した。

`research/` は除外され、`git ls-files -- research` は空。既存の `past_problems` の除外も保持する。比較用に保存した旧ヘッダは本ライブラリ自身のコードであり、提供解法や研究資料は含めない。公開側のローカルリンクと、API・計算量・採用計画の整合性を確認した。

他のコンパイラ・OS、LeakSanitizer、実コンテストでの得点は未確認。次の独立した候補部品は引き続き `rng` と `budget`。

## 対象ソース

性能比較の前後6ヘッダと測定コードのSHA-256はビルド・測定条件（`template/benchmarks/archive/results/grid-optimized-metadata.json`）に記録する。

| ファイル | SHA-256 |
| --- | --- |
| [shortest_path.hpp](../../src/shortest_path.hpp) | `cdae89bd9cd24a6071888d2cd306f67e7d2c357efe628d2a59be03941782ab7c` |
| [grid_path.hpp](../../src/grid_path.hpp) | `45ba9bad712d088106111af693eb90cafa2735b2ec15b56b2d08efb4d96ce257` |
| [ahc_grid.hpp](../../single_include/ahc_grid.hpp) | `d807edaa1c4cf34d032714583d820f7530db962392dbefb99fb76541136c9aa0` |
| [shortest_path_test.cpp](../shortest_path_test.cpp) | `016516ec16c9c5861140f9020207be26474b8cf1d51247b921d239ef1f27ed46` |
| [grid_path_test.cpp](../grid_path_test.cpp) | `fe6fb427abc2370f8e01b68f81e9d7bc41d705ab8b10d192e4586789738dae40` |
| [build.py](../../build.py) | `16fc801e180420bb9dbb5524cfa4159be1a2dfc9d77b9c00e4ce3e1dd9c5fc0a` |
