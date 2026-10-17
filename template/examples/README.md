# 最小使用例

どの例も小さい自作盤面で動き、入力は不要です。
最初は [grid_unified_minimal.cpp](grid_unified_minimal.cpp) を実行すると、壁ありBFS・費用付き・ノイズ付きの切替を確認できます。

| 使用例 | 内容 |
|---|---|
| [grid_unified_minimal.cpp](grid_unified_minimal.cpp) | 単一ヘッダだけを取り込み、設定引数でBFS・0/1 BFS・Dijkstra・ノイズを切り替える |
| [grid_minimal.cpp](grid_minimal.cpp) | 文字盤面、障害物を除く近傍、直線走査、周期境界 |
| [grid_ops_minimal.cpp](grid_ops_minimal.cpp) | 回転と貼付け、矩形加算、累積和 |
| [grid_search_minimal.cpp](grid_search_minimal.cpp) | 単一／複数始点BFS、経路、最寄り始点、連結成分 |
| [grid_path_minimal.cpp](grid_path_minimal.cpp) | 0/1・Dijkstra、到着セル費用、同点乱択・固定ノイズ、距離上限、始点別初期費用 |
| [grid_state_minimal.cpp](grid_state_minimal.cpp) | 位置×向きの曲がり費用、位置×時刻の予約回避・待機 |

```sh
python3 template/build.py examples
# 単一ヘッダだけで直接ビルドする例。
g++ -std=c++17 -O2 -Itemplate/single_include template/examples/grid_unified_minimal.cpp -o /tmp/grid_unified_minimal
```

最初は [grid_unified_minimal.cpp](grid_unified_minimal.cpp) を使う。その他の例は個別ヘッダの使い方も示す。単一ヘッダには同じAPIが含まれるため、includeを `ahc_grid.hpp` に置き換えて利用できる。

座標を渡すときは `ahc::Cell{row, col}` と書く。単なる `{a, b}` は2個のセルIDを持つ始点列として扱う。時刻ごとに条件が変わる場合は、セルだけを訪問済みにせず、状態拡張の例を使う。

実装時は `<部品ID>_minimal.<ext>` を基本名とし、以下を満たす小さな例を用意する。

- 必要な部品だけを取り込み、利用者が定義する型・関数・設定を示す。
- 問題固有の解法を持ち込まず、自作の小さい入力を使う。
- 入力と期待する出力、失敗しやすい前提を説明する。
- 乱数を使う場合は seed を固定し、時間モードの結果は完全一致を要求しない。
- ビルド・実行コマンドと対象環境を記載し、description からリンクする。
- ローカル調査資料やネットワークから入力・コードを取得しない。

複数部品の組み合わせは個別の最小例が動作してから追加する。
