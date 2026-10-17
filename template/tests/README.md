# 正しさの検証

7種類のテストで、独立参照との一致と境界条件を確認します。
最新の結果は [条件別ループとグリッド展開の検証](results/grid-specialized.md) を参照してください。

## 実行する

ビルド開始時に生成ヘッダと原本の一致を検査します。Releaseでもテストのチェックは省略しません。

```sh
python3 template/build.py test
python3 template/build.py --release test --build-dir /tmp/ahc-grid-release
python3 template/build.py --sanitize test --build-dir /tmp/ahc-grid-sanitize
```

`--sanitize` はAddressSanitizerとUndefinedBehaviorSanitizerを使用する。ptrace環境などでLeakSanitizerが起動できない場合のみ、`ASAN_OPTIONS=detect_leaks=0` を指定する。その実行ではリーク検査を行ったとは扱わない。

| 実装済みテスト | 主な参照 |
|---|---|
| [grid_test.cpp](grid_test.cpp) | 独立した近傍集合・順序、方向の逆操作、所有権・例外時保持 |
| [grid_ops_test.cpp](grid_ops_test.cpp) | 元盤面の直接参照、全矩形の直接和、直接の矩形加算 |
| [grid_search_test.cpp](grid_search_test.cpp) | 小格子の全点対最短路・到達性、復元経路の合法性 |
| [shortest_path_test.cpp](shortest_path_test.cpp) | 独立最短路、0費用循環、始点費用、打切り、再現性、数値と例外の境界 |
| [grid_path_test.cpp](grid_path_test.cpp) | 有向格子の全点対参照、壁・逆辺・Cell／方向列、ノイズ込みの経路 |
| [search_noise_test.cpp](search_noise_test.cpp) | 呼出し順に依存しない再現性、対称設定、値域、費用変換と桁あふれ |
| [grid_unified_test.cpp](grid_unified_test.cpp) | 設定引数による方式切替と独立Floyd照合、不正な組合せ、費用の検査、結果保持 |

## 作り方

公開 API とその不変条件を検証する。実装と同じ手順をなぞるだけのテストを増やさず、小さい独立した参照計算か、結果の満たす条件と比較する。

| 対象 | 主要な確認 |
| --- | --- |
| 盤面・座標・集計 | 直接列挙・全体再計算との一致、端点、空領域 |
| 最短路・連結成分 | 小規模参照との一致、到達不能、経路の合法性、停止条件 |
| 乱択・固定ノイズ | 同じseedと条件での再現性、値域、呼出し順の影響 |
| 状態を再利用する処理 | リセット後の一致、失敗時の保持、前回結果の寿命 |

部品ごとの契約は [詳細仕様](../description/reference/README.md)、追加・変更の進め方は [開発手順](../DEVELOPING.md) を参照する。

境界では空・単一要素・最大許容値付近を確認する。不正入力については、API が検出を約束する範囲だけを試す。未定義動作を起こして失敗しないことを期待するテストは作らない。繰り返し利用する部品はリセット漏れと前回結果の寿命も確認する。

整数の厳密一致と浮動小数の許容誤差を区別する。許容誤差には理由を付け、NaN や無限値を誤って一致としない。乱択テストは固定 seed と生成条件を残し、失敗例を最小化して再現用ケースへ追加する。

## 実行記録の形式

結果を残す必要がある変更では、PR または `tests/results/<部品ID>-<記録名>.md` に以下を記録する。存在しない成功記録や空の結果ファイルを先に作らない。

```text
対象部品・ソース版：
確認日：
状態：未実行 / 成功 / 失敗 / 一部未確認
実行環境・言語／コンパイラ・ビルド条件：
実行コマンド（作業ディレクトリを含む）：
ケース：通常 / 境界 / 不正入力 / 反復利用
参照実装または検証する不変条件：
乱択なら seed・生成規則・件数：
結果：件数と失敗内容、期待値と実際値
未確認の範囲と理由：
```

速度の主張はここでの成功と分けて、ローカル専用の `template/benchmarks/` に記録する。説明だけの変更で、意味のない実装テストを作らない。

## 独立性の確認

通常テストは自作入力と `template/` 内の実装だけで成立させる。`template/benchmarks/` はcloneに含まれず、テストにも不要。実装時には、ローカル調査資料を含まない新しい作業コピーでビルド・テスト・使用例を実行して確認する。元の調査ディレクトリを削除して確認しない。問題の入力・提供コード・得点再現に依存する検証は通常テストへ混ぜない。

## 過去の記録

| 変更 | 記録 |
| --- | --- |
| 最初のグリッド実装 | [初回](results/grid-initial.md) |
| 探索・ノイズの追加 | [探索拡張](results/search-expanded.md) |
| 1ファイル化と設定引数 | [単一ヘッダと統一API](results/grid-unified.md) |
| 世代管理と反復探索 | [最適化と反復利用](results/grid-optimized.md) |
