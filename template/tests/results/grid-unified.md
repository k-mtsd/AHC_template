# 単一ヘッダと設定引数の検証

以下は確認当時の構成・コマンドを残した記録です。`template/benchmarks/` は現在ローカル専用でcloneには含まれず、通常テストには不要です。

確認日：2026-10-14。状態：成功。[ahc_grid.hpp](../../single_include/ahc_grid.hpp) の単独導入と、`GridSearch::run` / `run_to` に渡す設定による方式切替を確認した。既存の6部品と個別メソッドも維持している。

## ビルド・実行

Ubuntu 22.04.5 LTS / WSL2、Intel Core i7-12700、g++ 13.1.0、Python 3.10.12。C++17、標準ライブラリのみ。共通フラグは `-Wall -Wextra -Wpedantic -Werror`。

```sh
python3 template/amalgamate.py --check
python3 template/build.py test examples --build-dir /tmp/ahc-unified-normal
python3 template/build.py test examples --release --build-dir /tmp/ahc-unified-release
ASAN_OPTIONS=detect_leaks=0 python3 template/build.py test examples --sanitize --build-dir /tmp/ahc-unified-sanitize
python3 template/build.py bench --release --build-dir /tmp/ahc-unified-bench
```

通常は `-O2`、Releaseは `-O3 -DNDEBUG`、Sanitizerは `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`。7テスト・6使用例を3構成で実行し、計39実行が成功した。標準出力も3構成で一致した。LeakSanitizerはptrace環境の制約により無効化し、リーク検査は実施していない。全6ベンチのReleaseビルドも成功した。

## 統一入口の検証

[追加テスト](../grid_unified_test.cpp) は30個の小さな有向格子について、BFS・0/1 BFS・Dijkstraを全探索・同点乱択・距離上限・目標終了の4設定で実行する。計360探索を独立したFloyd法と比較し、復元経路も検査した。次の境界も確認している。

- セルID・座標・複数始点・空の始点、重複、到達不能、0費用辺。
- ノイズ付きの距離、固定seedの再現性、ノイズを解除して再実行。
- 不正な算法、BFS/0/1へのノイズ、整数距離型へのノイズ、不正な幅、目標・上限・始点の不正を拒否し、前回結果を保持。
- BFSへ1以外を渡した場合、0/1費用の違反、callback例外で部分結果を無効化し、次の探索で復旧。
- コピー不能なcallbackを含む、関数の借用と寿命。

[新しい使用例](../../examples/grid_unified_minimal.cpp) は単一ヘッダをincludeし、設定を変えて同じ入口で探索する。出力はBFSの距離4、0/1の費用0、Dijkstraの費用8、幅0.2・seed42のノイズ込み費用8.96567。元の最短距離を保つ同点乱択も示す。既存テストも全実行し、旧APIの互換性を確認した。

## 1ファイルだけで成立すること

新しい一時ディレクトリに `ahc_grid.hpp` だけを置いたincludeディレクトリを作り、研究資料・分割ヘッダを配置しなかった。7テストと6使用例のコピーについてローカルincludeを `ahc_grid.hpp` に置換し、そのincludeディレクトリだけを指定して `-O3 -DNDEBUG -Werror` でビルド・実行した。環境の `CPATH`・`CPLUS_INCLUDE_PATH`・`C_INCLUDE_PATH` も外し、13件すべて成功した。

さらに次を確認した。

- 単一ヘッダを2翻訳単位でincludeし、リンク・実行できる。
- 単一版→分割版、分割版→単一版のどちらのinclude順でも重複定義が起きない。
- ガイド内の実行可能なC++例をまとめ、単一ヘッダだけでコンパイル・実行できる。

## 生成の同期と管理境界

[amalgamate.py](../../amalgamate.py) は明示した6ヘッダだけを依存順に結合し、ローカルincludeを除去する。各ヘッダのガードは保持する。生成器とその6ヘッダだけのコピーでも、`--check` 成功→生成物へ一時的なコメント追加→`--check` が終了コード1で拒否→再生成後に成功、という手順を確認した。再生成物は元の生成物とbyte単位で一致した。

`build.py` はビルド開始時に同期を検査する。生成物が古い場合にそのままテストを通さず、再生成するコマンドを表示する。利用先では生成器やPythonは不要。

`git ls-files -- research` は空で、research・既存のpast_problems・ビルド成果物の除外は維持した。生成対象に研究資料・提供解法を含めていない。説明書・計画の実装状態、ローカルリンクを照合した。

## 対象ソースと限界

| ファイル | SHA-256 |
| --- | --- |
| [grid_path.hpp](../../src/grid_path.hpp) | `0c95a74dcfaa88cbd19013df7448bb6132811031ca5e33d3d478bc3cc2e94ef4` |
| [ahc_grid.hpp](../../single_include/ahc_grid.hpp) | `23bbb601ca7aa83b3a516b2d07ba497055b2adb95a270a6d9273f7c325d5df24` |
| [amalgamate.py](../../amalgamate.py) | `07d46c9c606c319df3e5dffbf32928dc147453926f90618aa242172af5306773` |
| [追加テスト](../grid_unified_test.cpp) | `f82eb77c7c4c4754896bc8a5a67698709e33909d61541afdc46b2125a326e720` |
| [使用例](../../examples/grid_unified_minimal.cpp) | `9525f9b44bf147f36c0476af636efb83391a94db3deab1888fc65a0004025eb3` |

最終 `build.py` のSHA-256は `af284b7b0c0c1ae8f126e1b1e8d3e77cb6f698405a3e4a99782a4d860ff2d4c9`。3構成のテスト後に6番目のベンチを登録したが、テスト・使用例・コンパイル設定は変更していない。最終版で全6ベンチをビルドした。

他のコンパイラ・OS、LeakSanitizer、実コンテストでの得点は未確認。性能比較（`template/benchmarks/archive/results/grid-unified.md`）は正しさ検証と分けて記録している。
