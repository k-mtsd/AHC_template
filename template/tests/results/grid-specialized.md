# 専用実装との差を詰めた探索の検証

以下は確認当時の構成・コマンドを残した記録です。`template/benchmarks/` は現在ローカル専用でcloneには含まれず、通常テストには不要です。

確認日：2026-10-16。状態：成功。BFS・0/1 BFSの条件別ループ、グリッドの既知4近傍、費用省略時のBFS入口を最適化した。公開API・不正入力の検査・距離と経路の選び方は維持する。速度は性能記録（`template/benchmarks/archive/results/grid-specialized.md`）に分ける。

## ビルドと実行

Ubuntu 22.04.5 / WSL2、Intel Core i7-12700、g++ 13.1.0、Python 3.10.12。C++17・標準ライブラリのみ。共通の警告は `-Wall -Wextra -Wpedantic -Werror`。

```sh
python3 template/amalgamate.py --check
python3 template/build.py test examples bench --release --build-dir /tmp/ahc-grid-parity-release
ASAN_OPTIONS=detect_leaks=0 python3 template/build.py test examples --sanitize --build-dir /tmp/ahc-grid-parity-sanitize
```

7テスト・6使用例をRelease（`-O3 -DNDEBUG`）とASan/UBSan（`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`）で実行し、26実行すべて成功。8ベンチをReleaseでビルドした。LeakSanitizerはptrace環境のため無効で、リーク検査は未実施。

## 追加した確認

- [最短路](../shortest_path_test.cpp)：十分大きい距離上限の有無で、確定集合・距離・親・始点・経路が一致する。int64_t・double・floatと、int8_tでVが1・126・127・128・130の場合を比較し、専用処理へ入る境界の両側を扱う。
- 距離上限0.5のBFSでも境界頂点のcallbackを呼び、範囲外IDを拒否する。0/1 BFSでは上限上の0費用辺を展開し、不正な費用を拒否する。目標頂点の確定後は展開しない。狭い整数型のoverflowと、上限外の候補を除外できる場合も検査した。
- [盤面探索](../grid_path_test.cpp)：同形状の `GridMoves4` 専用経路と、通行可否をcallback経由で判定する経路を、縦横0〜5・4算法・4設定の576組で照合した。距離・親・始点・経路に加え、費用callbackの呼出し順も一致する。形状不一致、派生型、即時終了、確定済み行先への不正費用も扱う。
- [統一入口](../grid_unified_test.cpp)：費用省略、明示した単位費用、個別BFSの結果を比較する。既存のFloyd法との照合、壁・逆辺・複数始点・ノイズ・例外後の状態も全実行した。

補助検証では直前版（`template/benchmarks/archive/reference/grid_20261016/`）と最終版に同じ有向グラフを与えた。`mt19937(87142)`、頂点数1〜40・各150試行の計6,000件、出次数0〜14、重複・自己辺あり。算法・複数始点・開始費用・目標・上限・同点乱択を組み合わせ、距離・親・始点・全経路・確定状態が一致した。独立参照による正しさ検証も別に実行している。

世代周回は一時コピーで印配列と世代番号だけを8bitに狭め、同じ最短路テストをO2・Werrorで実行した。600回の再利用・失敗・コピーの切替が周回後も成功した。配布版は32bitであり、約21億回の実探索を行った検証ではない。

## 単一ファイルと管理境界

新しい一時ディレクトリに [ahc_grid.hpp](../../single_include/ahc_grid.hpp) だけを置き、7テスト・6使用例のincludeを単一ヘッダへ差し替えてReleaseで実行した。研究資料・分割ヘッダ・環境のincludeパスなしで13実行が成功。2翻訳単位のリンクと実行、単一版と分割版の両include順も成功した。

生成器と6原本ヘッダだけのコピーで、同期検査、意図的な不一致の拒否、再生成とbyte一致を確認した。比較用の保存ヘッダは本ライブラリ自身のコードだけで、提供解法を含めない。

`research/` と既存の `past_problems/` の除外を保持し、`git ls-files -- research` は空。公開側のリンク・API・計算量・採用計画の整合性を確認した。ソースと性能測定時のSHA-256は測定メタデータ（`template/benchmarks/results/grid-direct-metadata.json`）に残す。

他のコンパイラ・OS、LeakSanitizer、実コンテストの得点は未確認。次の独立部品の候補は引き続き `rng` と `budget`。
