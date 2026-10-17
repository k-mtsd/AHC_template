# グリッドの基本操作：詳細仕様

使い始める場合は [短いガイド](../grid.md) を参照。

**実装済み：C++17、標準ライブラリのみ、ヘッダオンリー。** [grid.hpp](../../src/grid.hpp) を取り込む。座標だけを使う `GridShape` と、値を保持する `Grid<T>` を分けており、既存の配列を置き換えずに近傍操作だけ使える。

盤面の変換・長方形集計は [grid_ops](../grid_ops.md)、各種の最短路は [grid_path](../grid_path.md)、軽量BFS・連結成分は [grid_search](../grid_search.md) に分離した。いずれも問題固有の評価・合法性・入力形式を持たない。

## まず使う

```cpp
#include "grid.hpp"

auto board = ahc::from_strings({"..#", "..."});
const auto& shape = board.shape();
int u = shape.id(1, 1);
for (int v : shape.neighbors4(u)) { // 上・右・下・左の順、盤外を除く
    if (board[v] == '#') continue;
    auto [row, col] = shape.coord(v);
    board(row, col) = '*';
}
```

[実行可能な最小例](../../examples/grid_minimal.cpp) は外部入力不要。

```sh
g++ -std=c++17 -O2 -Itemplate/src template/examples/grid_minimal.cpp -o /tmp/grid_minimal
/tmp/grid_minimal
```

```text
open neighbors: (0,1) (1,2) (1,0)
visible to right: 2
wrapped up: 2,0
visits: 1
```

## 座標・方向

全APIは0始まりの `(row, col)`。座標・IDは32bitの `int` を前提とし、コンパイル時に確認する。上が行番号の減少、右が列番号の増加。IDは `row * width + col`。方向順は **上→右→下→左**。以前使っていた `DRUL` 等の配列と混ぜない。

| API（名前空間 `ahc`） | 結果・契約 |
|---|---|
| `Cell{row, col}` | `int` 2個。`==`, `!=`, 辞書順の `<` が使用可能 |
| `manhattan(a, b)` / `chebyshev(a, b)` | マンハッタン／チェビシェフ距離。`int64_t` を返し、intの両端でも差を安全に計算 |
| `Dir4::Up, Right, Down, Left` | 時計回りの列挙値0,1,2,3 |
| `delta(d)` | 1歩分の `Cell`。例：上は `{-1,0}` |
| `opposite(d)` / `turn_left(d)` / `turn_right(d)` | 反対／90度左／90度右の方向 |
| `direction_char(d)` | `U`, `R`, `D`, `L` |
| `parse_direction(c)` | `std::optional<Dir4>`。上記大文字以外は `nullopt` |

無効な整数からキャストした方向は `invalid_argument`。距離は障害物を無視するため、通行可能な最短路とは区別する。これらの操作はO(1)、動的確保なし。

## 形状だけを使う

`GridShape(height, width)` は値を持たず、既存の `vector`、配列、ビット集合と組み合わせられる。高さ・幅は非負、積は `INT_MAX` 以下。負数は `invalid_argument`、積の超過は `length_error`。0×N、N×0は形状を保持する空盤面で、有効IDはない。

| API | 結果・範囲外の扱い |
|---|---|
| `height()`, `width()`, `size()`, `empty()` | 寸法・セル数（int）・空判定 |
| `contains(Cell)` / `contains(row,col)` / `contains_id(id)` | 範囲内か。負数もfalse |
| `id(Cell)` / `id(row,col)` / `coord(id)` | IDと座標の相互変換。盤外なら `out_of_range` |
| `id_unchecked(...)` / `coord_unchecked(id)` | 有効な座標・IDを呼出側が保証。debug時assert |
| `neighbors4(id)` | `NeighborList<4>`。上・右・下・左の順で盤内だけ返す |
| `neighbors8(id)` | `NeighborList<8>`。上・右上・右・右下・下・左下・左・左上の順 |
| `neighbors4_unchecked(id)` / `neighbors8_unchecked(id)` | 始点の有効性を呼出側が保証。返す近傍は盤内 |
| `for_each_neighbor4(id,visit)` / `for_each_neighbor4_unchecked(id,visit)` | 4近傍を順に `visit(int)` へ渡す。結果配列を作らない。後者は始点の有効性を呼出側が保証 |
| `step(id,d)` | 1歩進んだID。盤外への移動は `nullopt`。始点不正は例外 |
| `wrap(Cell)` | 負数も正の剰余へ直して盤内へ写す。空盤面は `invalid_argument` |
| `wrapped_step(id,d)` | 周期境界で1歩進む。幅や高さ1では自身へ戻ることがある |
| `for_each_ray(id,d,visit)` | 始点の次から盤端まで直進。`visit(int id)` がfalseを返したセルで終了 |

checked版の近傍・直線走査は始点不正なら `out_of_range`。通常の近傍は周期境界を使わず、同じIDを重複して返さない。8近傍には障害物による「角抜け禁止」の判定を含まない。

`NeighborList<N>` は最大N個のIDを値として保持する。`begin/end/size/empty/operator[]` を持ち、動的確保なし。形状や別の列挙結果が変わっても内容は変わらない。反復子の寿命はそのリストまで。`operator[]` は範囲内を前提とする。

```cpp
shape.for_each_ray(u, ahc::Dir4::Right, [&](int v) {
    if (board[v] == '#') return false; // 壁を見つけたら停止
    board[v] = '*';
    return true;
});
```

形状・近傍・1歩移動はO(1)、確保なし。直線走査は実際に訪問したセル数に比例し、追加メモリO(1)。callbackの費用は別で、例外や副作用はそのまま呼出側へ伝わる。

近傍callbackの戻り値は使わず、途中停止は行わない。callback中は走査元の形状を変更・破棄せず、参照元Gridのresetも行わない。セル値だけの変更は可能。繰り返しが多い場合は `for_each_neighbor4` を比較候補にする。`neighbors4` の短いrange-forが常に手書きの4分岐と同じ速さになるとは限らない。

## 盤面の値を持つ

`Grid<T>(height, width, value=T{})` / `Grid<T>(shape, value=T{})` は、連続した行優先配列を所有する。`Grid<int>`、`Grid<char>`、自作のセル型などが使える。`Grid<bool>` は非対応で、フラグには `Grid<std::uint8_t>` を使う。

| API | 結果・変更・寿命 |
|---|---|
| `shape()` / `height/width/size/empty/contains` | 形状の参照または照会。形状参照はGrid自身に属する |
| `grid[id]` / `grid[Cell{r,c}]` / `grid(r,c)` | 範囲検査を省く参照。const版あり。debug時assert |
| `at(id)` / `at(Cell)` / `at(r,c)` | 検査付き参照。盤外なら `out_of_range`、盤面不変 |
| `data()` / `begin/end/cbegin/cend` | 連続領域へのポインタ・反復子。const版あり |
| `fill(value)` | 全要素を置換。要素代入が投げた場合は一部更新が残る |
| `reset(h,w,value=T{})` | 新規盤面に置換。寸法不正・確保失敗・要素コピー失敗時は元の盤面を保持 |
| コピー構築・コピー代入 | 独立した深いコピー。コピー代入の失敗時も代入先を保持 |
| ムーブ構築・ムーブ代入 | 内容を移し、移動元は0×0。自分へのムーブ代入は無変更 |
| `swap(other)` / `swap(a,b)` | 形状と配列をまとめてO(1)で交換 |
| `from_strings(vector<string>)` | 文字盤面を作成。行長不一致は `invalid_argument` |
| `to_strings(Grid<char>)` | 文字列の配列へコピー |

添字アクセス・形状照会はO(1)。構築・コピー構築は時間と新規領域がO(HW)、全体fillは時間O(HW)・追加領域O(1)。reset・コピー代入も新しい盤面の構築にO(HW)かかり、さらに代入先の旧要素を破棄する。要素1個のコピー・代入・破棄をO(1)とすると、この破棄は旧セル数に比例する。`int`・`char` など個別の破棄処理を持たない型では不要。

ムーブ構築・swapはO(1)。ムーブ代入の所有権移転はO(1)だが、同様に代入先の旧要素を破棄する費用がかかる。大きなセル型では要素操作の費用を別途加える。文字列変換は行数分も必要なため時間O(H+HW)。新規領域は `from_strings` がO(HW)、`to_strings` がO(H+HW)。空盤面でも定数の処理は残る。0×Nを文字列へ変換すると空配列になり、Nは失われる。

要素参照は通常の代入・fillでは有効。reset・コピー代入で配列を置換すると無効になる。ムーブ・swapでは要素の所有者が変わるため、元のGridの参照として使い続けない。要素型のデストラクタは例外を投げないこと。

## 使い分けと未対応

- 入力や候補から得た座標は `id/coord/at` で検査し、有効性を保証できる内側ループで `operator[]` や `*_unchecked` を使う。`NDEBUG` でassertを無効にしても、checked版の例外検査は残る。
- `GridShape` だけなら盤面のコピー・確保は不要。近傍の列挙に `vector` や実行時の仮想呼出しは使わない。
- 周期境界の長さ1・2では、方向が異なっても同じ行き先になる。`wrapped_step` を複数方向へ呼んで集合を作る場合、重複除去は利用者の責任。
- セル・辺の壁、移動費用を使う探索には [GridSearch](../grid_path.md)、時間・向き・荷物を含む状態には [ShortestPath](../shortest_path.md) を使える。問題固有の遷移・予約・更新の取消は利用者が決める。番兵付き配列、固定長盤面、並行書込みは今回の実装に含まない。

## 検証と変更

[基本テスト](../../tests/grid_test.cpp) は座標往復・独立に求めた近傍集合・順序、方向の逆操作、極端な寸法、空盤面、不正入力、直線の早期停止、コピー・ムーブ・失敗時保持を検査する。盤面の局所操作と経路探索の2用途は各使用例でも確認する。

```sh
python3 template/build.py test examples
```

性能は手書きの4方向判定と比較した。コードと結果・環境・制約はローカル専用の `template/benchmarks/` に保存している。正しさと公開側だけでの実行は [検証記録](../../tests/results/grid-initial.md) を参照。計測前の速度改善は保証せず、採用理由は短い記述・明示した境界・無確保の近傍操作にある。

この実装は一般的なアルゴリズムから新規に記述しており、提供解法を転載していない。ライセンスの選定は未決定。方向順、ID幅、例外規約は互換性に関わるため、変更時は使用例とテストも合わせて更新する。
