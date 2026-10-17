# AHC Template

AHC の問題と人間が選定した解法から、コンテスト中に使いやすく、十分に高速な小さな部品を設計するためのリポジトリです。

グリッドの操作・集計・経路探索を **[ahc_grid.hpp](template/single_include/ahc_grid.hpp) の1ファイル**で使えます。**C++17・標準ライブラリのみ、コメントは日本語。** `GridSearch::run` / `run_to` に設定を渡して、BFS・0–1 BFS・Dijkstra・ノイズ付き探索を切り替えます。同点乱択、複数始点、目標や距離上限での打切りにも対応します。[盤面探索の使い方](template/description/grid_path.md) と [利用可能な部品](template/README.md) から始めてください。向き・時刻を含む状態の探索も使え、その他の部品は設計段階です。

性能測定コードと結果は、Git管理外の `template/benchmarks/` に保存します。手元にある場合は `template/benchmarks/README.md` から確認できます。

## 構成と入口

```text
.
├── README.md
├── AGENTS.md
├── .gitignore
├── research/                 # ローカルのみ。Git 管理外
│   ├── README.md             # 調査手順・問題追加手順
│   ├── inventory.md          # 提供一覧と確認状況
│   ├── summary.md            # 問題横断の比較
│   ├── operations.md         # 操作候補と分析上の根拠
│   ├── _formats/             # problem / solution / sources の雛形
│   ├── inbox/                # 提供資料の原本
│   └── <problem_id>/
│       ├── best_solution/    # 人間が置くコード原本
│       ├── problem.md
│       ├── solution.md
│       └── sources.md
└── template/                 # 実装・仕様・検証をGit管理。計画はローカルのみ
    ├── README.md
    ├── DEVELOPING.md         # 共有する設計方針と開発手順
    ├── single_include/       # コピーして使う ahc_grid.hpp
    ├── src/                  # 保守・個別導入用の原本
    ├── description/
    ├── examples/
    ├── tests/
    └── benchmarks/           # ローカルのみ。測定コード・結果・旧版比較
```

使い方は [template/README.md](template/README.md)、設計方針と変更手順は [template/DEVELOPING.md](template/DEVELOPING.md)、共通の作業規約は [AGENTS.md](AGENTS.md) を参照してください。

ローカル調査資料がある環境では `research/README.md` から開始します。Git の clone には `research/` が含まれません。ルート文書や template の利用に調査資料は必要ありません。既存の空の `past_problems/` とその除外規則は維持しています。

## 役割と作業の流れ

1. 人間が分析対象を選び、取得したコードを `research/<problem_id>/best_solution/` に配置します。標準名はコンテスト中版が `best_in_contest.<ext>`、延長戦版が `best_after_contest.<ext>` で、既存の名前・配置はそのまま使います。提出 URL・ID・作者・版が分かれば併記します。ここでの best solution は人間の選定対象を指し、順位を保証する呼び名ではありません。
2. Codex が公式仕様を整理し、提供コードを変更せずに読み、状態、操作、評価、探索、高速化を説明します。未提供なら「解法未提供」として仕様整理まで進めます。
3. 問題横断で「何を変え、何を更新し、どう評価するか」を比較し、共通化する範囲と問題側に残す責任を整理します。
4. 部品候補と採否はローカルの計画に記録します。実装する部品を選んだ後、ソース、仕様、使用例、正しさ・性能の検証を揃え、共有する設計方針を開発手順へ反映します。

両版があれば別々に分析します。延長戦版がない、または空ならそのままにし、取得・補完・催促はせず、コンテスト中版で進めます。

分析範囲とコードの受領状況はローカルの `research/inventory.md` に記録します。候補の再利用性や性能は実装・測定した範囲で判断し、未実装の計画を利用可能なAPIとは扱いません。

## Git と配布の境界

| コミットするもの | ローカルに残すもの |
| --- | --- |
| ソース・単一ヘッダ・ビルドスクリプト | ビルド成果物・キャッシュ |
| 使い方・実装済みAPIの仕様・開発方針 | 作業計画・部品候補・未実装の仕様案 |
| 使用例・テスト・正しさの検証記録 | ベンチマーク一式・性能測定結果 |
| ルートの管理文書 | 提供解法・問題固有の入力・調査記録 |

`template/PLAN.md`、`template/design/plan_details.md`、`template/COMPONENT_CANDIDATES.md`、未実装の `template/description/rng.md`・`budget.md` は `.gitignore` で除外します。既存ファイルはそのまま残し、clone に含まれなくても利用・開発できる構成にします。

`template/benchmarks/` もディレクトリごと除外します。ローカルの測定コード・保存結果は保持し、公開文書からのリンクや通常ビルドの依存先にはしません。

`/research/` は `.gitignore` で除外します。研究資料、提供コード、問題固有入力を公開側に転載せず、CI・配布物にも含めません。`git add -f research` や作業ディレクトリ全体の梱包は行わないでください。

```sh
git check-ignore -v -- research/README.md research/ahc001/best_solution/example.cpp template/benchmarks/README.md
git ls-files -- research
git status --short --ignored
```

2 番目のコマンドが何か出力した場合は、既に追跡されている調査資料です。内容を報告して対処を検討し、勝手に削除・追跡解除・履歴改変しません。`.gitignore` だけでは既追跡ファイルは除外できません。

`template/` の文書・通常ビルド・テスト・使用例は、ローカル計画・調査資料・ベンチマークがなくても使えます。ローカルの性能測定にも独立した人工データを使い、問題固有のスコア再現は research 側に分離します。コンパイラとPython 3があれば、次のコマンドでテストと使用例を実行できます。ライブラリを取り込むだけならPythonは不要です。

```sh
python3 template/build.py test examples
```
