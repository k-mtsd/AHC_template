# グリッドの最短路と連結成分：詳細仕様

使い始める場合は [短いガイド](../grid_search.md) を参照。

**実装済み。C++17、標準ライブラリのみ。** [grid_search.hpp](../../src/grid_search.hpp) と [grid.hpp](../../src/grid.hpp) を使う。`Bfs4` は単位重みの4近傍最短路、`connected_components4` は通行可能なセルの無向連結成分を求める。

0/1・費用付き・ノイズ・目標打切りなども使う場合は [GridSearchの使い方](../grid_path.md) を参照。ここでは全到達領域を調べる軽量な基本BFSと連結成分を扱う。

## 使い始める

```cpp
#include "grid_search.hpp"

auto board = ahc::from_strings({"...", ".#.", "..."});
ahc::Bfs4 bfs(board.shape());
int start = board.shape().id(0, 0);
int goal = board.shape().id(2, 2);
bfs.run(start, [&](int from, int to) {
    return board[from] != '#' && board[to] != '#';
});
int distance = bfs.distance(goal);  // 4。到達不能なら -1。
auto path = bfs.path_to(goal);     // 始点・終点を含む ID 列。

bfs.run({start, goal}, [&](int from, int to) {
    return board[from] != '#' && board[to] != '#';
});
int nearest_source = bfs.root(board.shape().id(0, 2));
```

座標とセル ID の変換は `GridShape` が担当する。セル ID は行優先で `row * width + col`。壁が辺にある問題なら、`can_step(from, to)` にその辺の通行条件を書く。有向の条件にも対応する。全セルを通れる場合は `bfs.run(start)` だけでよい。

[実行可能な使用例](../../examples/grid_search_minimal.cpp) は単一始点の経路、複数始点からの最短距離、成分の大きさを示す。リポジトリルートで実行する。

```sh
g++ -std=c++17 -O2 -I template/src template/examples/grid_search_minimal.cpp -o /tmp/grid_search_minimal
/tmp/grid_search_minimal
```

期待する出力：

```text
distance: 7
path: (0,0) (0,1) (0,2) (0,3) (1,3) (1,4) (1,5) (0,5)
nearest source to (2,3): (0,5), distance: 4
components: 1, size: 15
```

## 最短路 API

`ahc::Bfs4` は形状と作業配列を所有する。生成直後と `reset` 直後は結果がなく、`ready()` は `false`。

| API | 意味・戻り値 |
| --- | --- |
| `Bfs4(GridShape shape = {})` | 指定形状の作業領域を確保する |
| `shape()` | 所有する `GridShape` への const 参照 |
| `reset(shape)` | 新しい形状で作業領域を作り直す。確保に失敗したら旧状態を保持 |
| `run(int source, can_step)` | 単一始点から全到達領域を探索 |
| `run(const std::vector<int>& sources, can_step)` | 複数始点から同時に探索 |
| `run(std::initializer_list<int> sources, can_step)` | `{start, goal}` の形で複数始点を指定 |
| 上記 `run` の第2引数省略 | 盤内の4近傍をすべて通行可能とする |
| `ready()` | 完了した結果を読めるか。例外を投げない |
| `distance(id)` | 最寄り始点からの辺数。到達不能は `-1` |
| `parent(id)` | 復元用の1つ前のセル。始点と到達不能は `-1` |
| `root(id)` | 選ばれた最寄り始点の ID。到達不能は `-1` |
| `reached(id)` | `distance(id) != -1` |
| `visited_count()` | 到達したセル数。始点を含み、重複は数えない |
| `distances()` / `parents()` / `roots()` | 各結果配列への `const std::vector<int>&` |
| `path_to(goal)` | 始点から終点までの ID 列を値で返す。到達不能は空、始点自身は1要素 |
| `swap(other)` / `ahc::swap(a, b)` | 形状・作業領域・結果をまとめて交換 |

重複する始点は1回だけ登録する。空の始点列は正常に完了し、全セルの結果が `-1`、到達数が0になる。空格子でも空の始点列を渡せる。同距離の最寄り始点は**始点の入力順**で選び、同じ始点からの経路の同点は**上・右・下・左**の展開順で決まる。

`can_step` は `bool(int from, int to)` として呼べる関数オブジェクト。テンプレート引数なので `std::function` は不要で、コピー不能な関数オブジェクトも使える。未訪問の隣接先に対してだけ呼ぶため、全辺に対する呼出し回数を前提にしてはいけない。探索中の通行条件と始点列は変化させず、同じ workspace を callback 内から再実行・リセット・代入しない。探索中は結果も読めない。

**始点自体の通行可否は利用者が決める。** 始点は無条件に距離0として登録する。壁セルを始点にしたくない場合は呼出し前に検査する。セル壁の例で `from` と `to` の両方を調べるのは、壁の始点から周囲へ出ることも禁じるため。目的地から逆算するとき、有向の条件なら逆辺の `can_step` を渡す。

## 失敗時の状態と結果の寿命

- 始点 ID が1つでも範囲外なら `std::out_of_range`。すべての始点を先に検査するため、前回の成功結果を保持する。
- `can_step` が例外を投げると、その例外を伝播して `ready() == false` になる。部分結果を成功扱いしない。次の `run` で作業領域を再利用できる。
- 結果がない間の結果取得は `std::logic_error`。有効な結果があるときの範囲外 ID は `std::out_of_range`。この順で検査する。
- 配列参照は workspace が所有する。次の `run` で値が上書きされるため、前回結果を残すならコピーする。取得済みの参照も callback 失敗後の部分結果を読んではいけない。`reset`・代入・move・swap 後は参照を取り直す。
- `path_to` の返す `std::vector<int>` は独立した所有物なので、その後の探索で変化しない。
- workspace のコピーは独立した配列を持つ。move 後の元オブジェクトは0×0・結果なしとなり、再利用できる。代入と `reset` は確保に失敗した場合に旧状態を保持する。
- 自身の `distances()` などを始点列として渡す場合も許可する。この場合だけ始点列を別配列へコピーしてから実行し、確保失敗時は旧結果を保持する。

## 連結成分 API

```cpp
auto components = ahc::connected_components4(board.shape(), [&](int id) {
    return board[id] != '#';
});
int number = components.count();
int label = components.labels[goal];  // 壁なら -1、それ以外は成分 ID。
int area = components.sizes[label];  // label >= 0 を確認してから読む。
```

戻り値 `ahc::GridComponents` は `Grid<int> labels` と `std::vector<int> sizes` を所有する。`count()` は成分数。成分 ID は `0..count()-1` で、成分に属する最小セル ID の昇順に付く。非通行セルのラベルは `-1`。全セルが壁、または空格子なら成分数0になる。

`passable(int id)` は各セルにつきちょうど1回評価する。通行可能なセル同士の無向4近傍が対象で、**有向辺・辺の壁・全色を一度に色ごとに分ける操作**はこの API の対象外。特定の1色に絞る条件は指定できる。辺の壁がある無向成分や全色の同色成分が必要なら、BFS の通行条件と利用者側の始点管理で組み立てる。探索中は盤面の通行条件を変えない。callback や確保が例外を投げた場合は戻り値を返さず、利用者の盤面を変更しない。callback 自身の外部への書込みは取り消さない。

## 費用と適用範囲

セル数を `V = height * width`、始点入力数（重複も含む）を `K`、復元する経路のセル数を `L` とする。空の入力でも定数の処理は残る。

| 処理 | 時間 | 保持・追加メモリ |
| --- | --- | --- |
| `Bfs4` 生成・`reset` | O(V) | 距離・親・root・FIFOの4本で `4 * V * sizeof(int)` と管理領域 |
| `run` | O(V + K)、callback の費用を別途加算 | 既存領域を再利用。通常の実行中は確保しない |
| 距離・親・root・到達数の取得 | O(1) | 追加領域なし |
| `distances` / `parents` / `roots` の参照取得 | O(1) | コピーなし。取得配列をコピーするなら時間・追加領域ともO(V) |
| workspace のコピー | O(V) | 4本の配列を独立して保持するためO(V) |
| move・`swap`・`shape`・`ready` | O(1) | 追加領域O(1) |
| `path_to` | O(L + 1) | 戻り値に O(L)。到達不能は空 |
| `connected_components4` | O(V)、callback の費用を別途加算 | 戻り値のラベル O(V)、成分数 C のサイズ列 O(C)、一時 FIFO O(V) |
| 成分の `count()`・`labels[id]`・`sizes[label]` | O(1) | 追加領域なし |

`run` は毎回3本の結果配列を全初期化する。到達領域が小さくても O(V) で、世代番号による部分初期化はない。親と最寄り始点は常に保持する。成分列挙は呼ぶたびに結果・作業領域を確保する。結果参照を始点列に渡す場合は上記の退避 O(K) が加わる。

`Bfs4` 自体は全探索する単位重みの4近傍専用。費用付き・目標打切り・距離上限は [GridSearch](../grid_path.md)、8近傍・周期境界・向きや時刻を含む状態は [ShortestPath](../shortest_path.md) を使う。動的グラフの変更に追従する差分再探索は行わない。

## 確認と比較測定

[テスト](../../tests/grid_search_test.cpp) は `assert` に依存せず、Release ビルドでも判定を実行する。小格子の有向辺を独立に生成し、Floyd–Warshall と距離を比較する。経路の各辺・長さ・始点、複数始点の同点、空・重複・到達不能・callback 例外・不正入力・再利用・コピー・move・参照の alias を検証する。成分も別途作った全点対到達関係と照合する。固定 seed は探索 `0x47524944`、成分 `0x434f4d50`。2026-10-14 に g++ 13.1.0、C++17 で実行確認。AddressSanitizer・UndefinedBehaviorSanitizer も使用し、LeakSanitizer は実行環境の ptrace 制約により無効化した。

```sh
g++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Werror -I template/src template/tests/grid_search_test.cpp -o /tmp/grid_search_test
/tmp/grid_search_test
```

性能は、直接4方向を分岐する BFS と同じ距離・親・最寄り始点を計算して比較した。両版で workspace を再利用し、最初の確保と予熱を計測から除外、毎回の配列初期化は含めた。各ケース200回を3試行、実行順を交互にし、全配列・到達数と checksum を照合した。盤面の乱数 seed は `0x42465334`。時間制限下の解品質はこの比較の対象外。

比較コード・環境・全試行・集計はローカル専用の `template/benchmarks/` に保存している。短い計測は環境負荷で変動し、常に直接実装より高速になる保証はない。新しい大きさ・通行条件・コンパイラでは、その条件で比較して確認する。
