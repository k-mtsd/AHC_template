# グリッド初回の正しさ検証

以下は確認当時の構成・コマンドを残した記録です。`template/benchmarks/` は現在ローカル専用でcloneには含まれず、通常テストには不要です。

確認日：2026-10-14。状態：成功。対象はC++17の `grid.hpp`、`grid_ops.hpp`、`grid_search.hpp` と検証入口 `build.py`。

## 環境とコマンド

Ubuntu 22.04.5 / WSL2、g++ 13.1.0、Python 3.10。共通フラグは `-std=c++17 -Wall -Wextra -Wpedantic -Werror`。通常は `-O2`、Releaseは `-O3 -DNDEBUG`。テストの判定はassertを使わない。

```sh
python3 template/build.py test examples --build-dir /tmp/ahc-grid-debug
python3 template/build.py --release test examples bench --build-dir /tmp/ahc-grid-release
ASAN_OPTIONS=detect_leaks=0 python3 template/build.py --sanitize test --build-dir /tmp/ahc-grid-sanitize
```

Sanitizerは `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`。通常・Release・ASan/UBSanの全3テストが成功。LeakSanitizerはptraceを用いる実行環境で起動できなかったため無効化し、リーク検査は未実施とする。

## 結果

| 対象 | 確認した内容 | 結果 |
|---|---|---|
| [基本操作](../grid_test.cpp) | 座標往復、独立に計算した4/8近傍と順序、callback、方向・距離、wrap、ray、空・巨大形状、不正入力、文字盤面、コピー・ムーブ、要素コピー例外時の保持 | 33,527チェック成功 |
| [盤面操作](../grid_ops_test.cpp) | 回転等の既知結果と逆操作、部分自己貼付の全列挙、全矩形の直接和、乱択矩形加算、空・寸法上限、不正操作と例外保証 | 12,263チェック成功 |
| [探索](../grid_search_test.cpp) | 360個の有向格子それぞれの単一／複数始点をFloyd–Warshallへ照合、588成分ケースを全点対到達へ照合。経路・同点・空・重複・不正始点・callback失敗・再実行・alias・copy/move | 全ケース成功 |
| [使用例](../../examples/README.md) | 外部入力なしの3例を実行、説明書の期待出力と照合 | 通常・Releaseで成功 |
| ヘッダの取り込み | 各ヘッダ単独で構文検査、重複include、2翻訳単位をリンクして実行 | 成功 |
| ビルド入口 | 明示したactions、引数省略の既定動作、存在しないactionの拒否 | 成功 |

乱択seedと生成規則は各テスト・descriptionに固定している。盤面操作は矩形和27031、差分加算83457。探索は0x47524944、成分は0x434f4d50。未定義動作を起こすuncheckedへの不正入力は試さず、検査を保証するAPIで範囲外を確認した。

検査で見つけた0行文字盤面の不要確保と、検証入口の引数省略時の失敗を修正してから再確認した。

## 公開側の独立性

ルートの `README.md`・`AGENTS.md`・`.gitignore` と `template/` だけを新しい一時ディレクトリへ明示的にコピーした。既存build出力を除き、研究資料を含めず、元の研究ディレクトリは変更・移動しなかった。このコピーで `python3 template/build.py` を引数なしで実行し、3テスト・3使用例のビルドと実行が成功した。さらに `--release bench` で3つのベンチマークをビルドし、基本走査の小規模実行とBFS・矩形和の実行も成功した。

`git ls-files -- research` は空。`research/` と通常の `template/build/` の除外を確認した。標準のビルド・テスト・例・ベンチの入力は公開側に閉じている。20文書・345個のローカルリンクとアンカーを照合し、エラーはなかった。APIの実装／計画の区別も確認した。

## ソースの記録

記録作成時のSHA-256。性能値は別記録（`template/benchmarks/archive/results/grid-initial.md`）に分離する。

| ファイル | SHA-256 |
|---|---|
| [grid.hpp](../../src/grid.hpp) | `0646346e0075de57306bf7e2e0095e143189b77ab4cbb9340a104609ad45be1d` |
| [grid_ops.hpp](../../src/grid_ops.hpp) | `30bdda4b824bee090e419adc322e24962d73015511db47c7f1851fa1091f4ebc` |
| [grid_search.hpp](../../src/grid_search.hpp) | `1a9d812ad7fc26524a186a4a7db855d5af8d874c1580ea54e294e82daf482704` |

## 未確認範囲

LeakSanitizer、他コンパイラ・OS、実コンテストの得点は未確認。算術の値域は累積和・差分加算の契約どおり利用者が保証する。性能の一般化や未測定部品の速さはこのテスト成功から導かない。
