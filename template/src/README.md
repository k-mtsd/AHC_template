# 実装の配置

**C++17・ヘッダオンリー・標準ライブラリのみ。コメントは日本語。** 通常の導入は [ahc_grid.hpp](../single_include/ahc_grid.hpp) の1ファイルでよい。本ディレクトリの6ヘッダは保守用の原本で、必要な部品だけの個別導入にも使える。[部品一覧](../README.md) から使い方を参照する。

| ヘッダ | 用途 | 必須のローカル依存 |
| --- | --- | --- |
| `grid.hpp` | 座標・近傍・盤面 | なし |
| `grid_ops.hpp` | 盤面変換・矩形集計 | `grid.hpp` |
| `grid_search.hpp` | 軽量な全距離BFS・連結成分 | `grid.hpp` |
| `shortest_path.hpp` | 状態IDのBFS・0–1 BFS・Dijkstra | なし |
| `grid_path.hpp` | 設定で切り替える盤面探索・壁・セル費用 | `grid.hpp`、`shortest_path.hpp`、`search_noise.hpp` |
| `search_noise.hpp` | 固定辺ノイズ | なし |

原本を変更したら `python3 template/amalgamate.py` で単一ヘッダを更新し、`python3 template/amalgamate.py --check` で同期を確認する。生成物へ直接修正しない。単一ヘッダは標準ライブラリだけに依存し、ローカルincludeを残さない。

部品の追加・変更は [開発手順](../DEVELOPING.md) に従う。

- 一部品を一つの小さな単位として利用できる配置を優先する。拡張子と分割単位は言語の規約に合わせる。
- 問題固有の状態、入力のパーサ、近傍、評価関数を持ち込まない。
- 利用者に必要な型・関数と、内部実装の境界を明記する。
- 外部依存、初期化時とホットループ内の確保、保持する状態を description に記載する。
- 実装と一緒に description、最小使用例、必要なテスト、性能ケースを追加する。
- ローカル調査資料を import、include、パス参照、データ生成元として使用しない。

本ディレクトリには利用可能な実装を置く。未採用のアイデアはローカルの計画に残す。
