# AHC Template

AHC向けのグリッド操作・経路探索ライブラリです。**C++17・標準ライブラリのみ。コメントと説明は日本語。**

**[短期AHCの作戦ガイド](template/short_contest/README.md)**　問題の特徴から解法を選び、候補が競合したときの比較方法を調べられます。[HTML 版](template/short_contest/index.html) を手元のブラウザで開くと、質問に答えながら方針を絞れます。

## 使い方

**[ahc_grid.hpp](template/single_include/ahc_grid.hpp) を1ファイルコピー**して、`#include "ahc_grid.hpp"` で使います。提出コードの先頭へ中身を貼り付けても使えます。

まずは [壁ありBFSの最小例](template/README.md#まず壁ありbfsを動かす) へ。各ガイドには、使用例と操作ごとの計算量を載せています。

## できること

| ガイド | 主な機能 |
| --- | --- |
| [盤面の経路探索](template/description/grid_path.md) | 壁ありBFS・0/1 BFS・Dijkstra、複数始点、同点乱択・ノイズ、LRUD出力 |
| [グリッドの基本操作](template/description/grid.md) | 盤面管理、座標とIDの変換、4/8近傍、方向操作 |
| [盤面操作と集計](template/description/grid_ops.md) | 回転・反転・切り出し・貼付け、累積和、矩形への加算 |
| [連結成分と軽量BFS](template/description/grid_search.md) | 4近傍の連結成分、結果配列を直接使うBFS |
| [状態IDの最短路](template/description/shortest_path.md) | 向き・時刻を含む状態や、一般グラフの探索 |
| [辺ノイズ](template/description/search_noise.md) | 自作の探索へseed固定の費用ノイズを追加 |

[使用例一覧](template/examples/README.md) · [API詳細](template/description/reference/README.md)

## 構成

```text
.
├── template/
│   ├── short_contest/             # 短期AHCの解法選び（Markdown・HTML）
│   ├── single_include/ahc_grid.hpp  # コピーして使う単一ヘッダ
│   ├── src/                       # 保守・個別導入用の原本
│   ├── description/               # 使い方・計算量
│   │   └── reference/             # APIの詳細仕様
│   ├── examples/                  # そのまま動く使用例
│   ├── tests/                     # 正しさの検証
│   ├── build.py                   # テスト・使用例のビルドと実行
│   ├── amalgamate.py              # 単一ヘッダの生成
│   ├── DEVELOPING.md              # 開発手順
│   └── benchmarks/                # 性能測定（ローカル専用）
├── research/                      # 問題・解法の調査（ローカル専用）
└── AGENTS.md                      # 作業ルール
```

## テスト・開発

C++17のコンパイラとPython 3を用意し、リポジトリのルートで実行します。

```sh
python3 template/build.py test examples
```

変更手順は [DEVELOPING.md](template/DEVELOPING.md)、作業ルールは [AGENTS.md](AGENTS.md) を参照してください。
作戦ガイドは `template/short_contest/README.md` を編集し、`python3 template/short_contest/build.py` で HTML を更新します。`--check` を付けると生成結果の一致を確認できます。
調査資料（`research/`）・作業計画・ベンチマーク（`template/benchmarks/`）はローカル専用で、Git管理外です。
