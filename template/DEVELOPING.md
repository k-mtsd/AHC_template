# ライブラリを変更するとき

利用先へコピーするファイルは [ahc_grid.hpp](single_include/ahc_grid.hpp) です。
保守する原本は `src/` の6ヘッダで、生成ヘッダを直接編集しません。

## 設計方針

- C++17・標準ライブラリのみのヘッダオンリー構成とし、コメントと説明は日本語で書く。
- 必要な部品だけ導入できる小さな単位にする。問題固有の状態・近傍・評価は利用者が持つ。
- APIには前提条件、不正入力時・失敗時の状態、所有権と参照の寿命、数値範囲、計算量を明記する。
- 固定容量と整数幅は扱う入力の上限から決め、書込み前の容量検査と桁あふれの扱いを定める。
- 反復処理内の不要な確保・コピー・間接呼び出しを避ける。再利用する作業領域と初期化の費用を説明する。
- 正しさは独立した参照計算か不変条件で確認する。性能は同じ仕事をする直接実装と比較し、測定条件・seed・環境・未確認の範囲を残す。
- API、経路の選び方、固定seedでの再現性に影響する変更は、該当する仕様と検証に反映する。

## 編集から確認まで

リポジトリのルートで実行します。C++17のコンパイラとPython 3が必要です。

```sh
python3 template/amalgamate.py         # 原本から単一ヘッダを生成
python3 template/amalgamate.py --check # 生成元との一致を確認
python3 template/build.py test examples
```

`build.py` は生成ヘッダの同期も確認します。出力先は `template/build/`、`--build-dir` で変更できます。
コンパイラは `--cxx` または環境変数 `CXX` で指定します。

```sh
python3 template/build.py test examples --release  # -O3 -DNDEBUG
python3 template/build.py test --sanitize         # ASan / UBSan
```

単一ヘッダだけのビルドも確認します。

```sh
g++ -std=c++17 -O2 -Itemplate/single_include template/examples/grid_unified_minimal.cpp -o /tmp/grid_unified_minimal
/tmp/grid_unified_minimal
```

## 性能測定（ローカル専用）

`benchmarks/` 全体をGit管理外にしています。測定コードが手元にある場合だけ、次を使います。

```sh
python3 template/build.py bench --release # 標準のgrid_directだけビルド
```

追加の測定は `--bench grid_ops` などで選びます。`--bench all` は標準と追加の計6本をビルドし、過去の比較・診断用コードは含めません。対象ファイルがない場合はローカル専用であることを表示して終了します。
手順は `benchmarks/README.md`、現行結果は `benchmarks/results/README.md` に保存します。測定は全コンパイルの終了後に行い、研究資料や提供コードに依存させません。

## 文書の置き場所

| 内容 | 置き場所 |
| --- | --- |
| コピーするファイル、最小例、用途別の入口 | [README](README.md) |
| コンテスト中に読む使い方 | `description/<部品>.md` |
| 型・全API・例外・寿命・計算量 | `description/reference/<部品>.md` |
| 正しさの実行記録 | `tests/results/` |
| 性能測定コード・条件・結果・旧版比較 | `benchmarks/`（ローカル専用） |
| 共有する設計方針・変更手順 | この文書 |

使い方へ検証履歴や内部最適化の説明を追記し続けないでください。
ガイドは「用途 → 動く例 → よく使う変更 → 必要な注意」の順に書き、詳細はリンク先へ置きます。

作業計画・未採用案・未実装APIの草案はローカルに残します。既存の `PLAN.md`、`design/plan_details.md`、`COMPONENT_CANDIDATES.md`、`description/rng.md`・`budget.md` は `.gitignore` の個別指定で除外しています。公開文書からはリンクしません。
草案の部品を実装するときは、仕様を実APIに合わせて書き直し、対応する除外指定を外します。共有が必要な採用理由や制約は、実装とともにこの文書か詳細仕様へ反映します。

## 部品の追加・仕様の変更

1. 利用要求と対象部品の詳細仕様を確認し、一部品の範囲を決める。ローカルに `PLAN.md` があれば、採否と前提も確認する。
2. ソース、ガイド、詳細仕様、最小例を一緒に更新する。未実装の草案はローカル計画に残す。
3. 独立参照による正しさ検証と、同じ仕事をする直接実装との性能比較を用意する。
4. 実行条件と未確認の範囲を記録し、入口・リンク・生成ヘッダを確認する。

公開対象だけをコピーした環境で、文書のリンク・ビルド・通常テスト・使用例を確認します。ベンチマーク・研究資料・ローカル計画は含めません。
提供解法・特定問題の入力は公開側へ混ぜず、`research/` と `past_problems/` の除外を保持します。
