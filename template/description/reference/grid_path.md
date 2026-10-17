# 盤面の経路探索：詳細仕様

使い始めるときは [盤面探索のガイド](../grid_path.md) を参照。このページはAPI・例外・計算量などの詳細をまとめる。

**[ahc_grid.hpp](../../single_include/ahc_grid.hpp) を1ファイル取り込み、設定引数で探索を切り替える。** C++17・標準ライブラリのみ。盤面操作・集計・状態を増やした探索も同じファイルに含む。

## まず使う

```cpp
#include "ahc_grid.hpp"

auto moves = ahc::GridMoves4::from_strings({".....", "..#..", "....."});
ahc::GridSearch<double> search(moves.shape());
ahc::GridSearchOptions<double> options; // 既定は BFS。
const ahc::Cell start{0, 0}, goal{0, 4};

search.run_to(start, goal, moves, options);
auto distance = search.distance(goal);   // 4。到達不能なら -1。
auto route = search.directions_to(goal); // "RRRR"。
auto cells = search.cell_path_to(goal);  // 始点・終点を含む座標列。
```

`run_to` は目標の最短距離が確定すると止まる。全セルを調べるなら `search.run(start, moves, options)`。到達不能な目標の経路は空。始点と目標が同じなら距離0・座標列1要素・方向列は空になる。

`double` なら小数費用やノイズも同じ探索器で扱える。大きい整数費用を厳密に扱うときは `GridSearch<>` と `GridSearchOptions<>` を使う。既定の距離型は `int64_t` で、整数型では費用ノイズは使わない。

座標は `ahc::Cell{row, col}`、セルIDは `row * width + col`。裸の `{0, 1}` は「ID 0と1の2始点」なので、座標には必ず `Cell` を付ける。

## 引数でパターンを切り替える

呼び方は共通で、**始点・目標・通行条件・設定・費用**の順に渡す。費用を省略すると各辺1になる。

```cpp
// 通常の BFS。
options.algorithm = ahc::SearchAlgorithm::Bfs;
search.run_to(start, goal, moves, options);

// 0/1 BFS：移動数によらず通過料の合計を最小化。
ahc::Grid<int> toll(moves.shape(), 0);
toll(0, 2) = 1;
options.algorithm = ahc::SearchAlgorithm::ZeroOneBfs;
search.run_to(start, goal, moves, options, ahc::enter_cost(toll)); // 費用0。

// Dijkstra：一般の非負費用。
ahc::Grid<int> costs(moves.shape(), 1);
costs(0, 2) = 9;
options.algorithm = ahc::SearchAlgorithm::Dijkstra;
search.run_to(start, goal, moves, options, ahc::enter_cost(costs)); // 費用8。

// Dijkstra + 固定ノイズ：費用へ各辺0〜0.2を加算。
options.noise = ahc::NoiseOptions{0.2, 42}; // 幅、seed。
search.run_to(start, goal, moves, options, ahc::enter_cost(costs));
options.noise.reset(); // 通常の費用へ戻す。
```

`enter_cost(costs)` は到着マスの費用を返す。始点マスの費用は含めない。辺ごとの費用なら `[](int from, int to) { return ...; }` を渡す。通行条件と費用は別々で、通れない辺に大きな費用を置く必要はない。

| 設定 | 意味・前提 |
| --- | --- |
| `algorithm = SearchAlgorithm::Bfs` | 各辺の費用は厳密に1。費用関数を渡した場合も検査する |
| `algorithm = SearchAlgorithm::ZeroOneBfs` | 各辺の費用は厳密に0か1 |
| `algorithm = SearchAlgorithm::Dijkstra` | 各辺の費用は有限の非負値 |
| `noise = NoiseOptions{幅, seed, 対称=false}` | 費用に固定ノイズを加える。Dijkstraと浮動小数の距離型が必要 |
| `tie_seed = seed` | 最短距離を保ち、同点の経路を選ぶ順序を変える |
| `max_distance = 上限` | 上限以下だけ調べる。目標指定と併用可能 |
| `goal = セルID` | `run` でも目標到達で止める。`run_to` の目標が優先 |

設定の型は `GridSearchOptions<Cost>` または `GridSearch<Cost>::RunOptions`。設定を再利用する場合は前回の値も残るので、不要になった `noise`・`tie_seed`・`max_distance`・`goal` は `.reset()` で解除する。

0/1以外の費用を0/1 BFSへ渡すなど、算法と費用が合わないと例外になる。検査は探索で調べる辺が対象で、未訪問の辺まで事前走査しない。整数型への小数費用や距離の桁あふれも拒否する。浮動小数は指定した型で加算・比較し、EPSは設けない。`double` は大きな整数を丸める場合がある。

## ランダムな経路を作る

**最短距離を変えたくない場合**は `tie_seed` を使う。

```cpp
ahc::GridSearchOptions<double> random_ties;
random_ties.tie_seed = 42;
search.run_to(start, goal, moves, random_ties);
// algorithm を変えれば、0/1 BFS・Dijkstraでも使える。
```

**多少遠回りしても別の候補が欲しい場合**は上の `noise` を使う。`NoiseOptions{0.2, 42, true}` とすると両方向に同じノイズを付けるが、元の費用を対称にするわけではない。

同じseed・入力なら再現できる。探索中の辺ノイズは固定し、候補を作り直すときにseedを変える。seedを変えても必ず違う経路になるわけではなく、経路の一様サンプリングでもない。ノイズ付きの距離は元の費用とは別なので、元の評価が必要なら復元した経路から計算する。ノイズ幅を0にしても `noise` を設定している間はDijkstra・浮動小数型の制約がある。

自作の探索へ固定ノイズだけを組み込みたい場合は、同じヘッダ内の `EdgeNoise` / `with_edge_noise` を使える。[詳しい仕様](../search_noise.md) を参照。

## 壁・複数始点・逆向き探索

`GridMoves4` は通れないセルと辺の壁を持つ。毎回の探索では参照で渡され、盤面をコピーしない。

```cpp
moves.set_blocked(ahc::Cell{1, 1});              // 通れないセル。
moves.set_wall(ahc::Cell{0, 1}, ahc::Dir4::Right); // 両向きの壁。
moves.set_directed_wall(ahc::Cell{2, 1}, ahc::Dir4::Right); // 右向きだけ禁止。
moves.set_wall(ahc::Cell{0, 1}, ahc::Dir4::Right, false); // 壁を消す。

search.run(std::vector<ahc::Cell>{{0, 0}, {2, 4}}, moves);
int nearest = search.root(ahc::Cell{0, 3}); // 選ばれた始点のID。

const auto& shape = moves.shape();
search.dijkstra_from({{shape.id(0, 0), 10}, {shape.id(2, 4), 0}},
                     moves, ahc::enter_cost(costs));
// 各始点の「開始費用＋移動費用」が最小になる経路。

ahc::GridSearchOptions<double> reverse_options;
reverse_options.algorithm = ahc::SearchAlgorithm::Dijkstra;
search.run(goal, ahc::reverse_edges(moves), reverse_options,
           ahc::reverse_edges(ahc::enter_cost(costs)));
// 各セルから goal へ向かう費用。通行条件と費用を両方反転する。
```

逆向き探索の `path_to(v)` は `goal → v` の列なので、元の向きで使うなら列を反転する。到着マス費用は一般に有向であり、壁が対称でも費用の反転は必要。

Vは全セル数、Hは行数。数値のコピー・取得はO(1)とする。

| 補助API | 契約 | 時間 |
| --- | --- | --- |
| `GridMoves4(shape)` / `from_strings(rows, wall='#')` | 初めは全セル・全辺を通行可能にする／文字からセル壁を作る | O(V)／O(H + V)。保持・作業領域O(V) |
| `shape()` / `blocked(idまたはCell)` | 形状／セル自体が禁止されているか | O(1) |
| `set_blocked(idまたはCell, value=true)` | セルの通行禁止を設定・解除。辺の壁は保持する | O(1) |
| `set_wall(..., direction, present=true)` | その辺の両向きを設定・解除 | O(1) |
| `set_directed_wall(..., direction, present=true)` | 指定向きだけ設定・解除 | O(1) |
| `moves(from, to)` | 両端が通れる隣接セルで、指定向きに壁がなければtrue | O(1) |
| `enter_cost(grid)` | Gridを借用し、到着セルの値を返す。一時Gridは受け付けない | 作成・呼出しともO(1)、追加領域O(1) |
| `reverse_edges(function)` | 関数を値で保持し、引数のfrom/toを逆に呼ぶ | 作成は関数のコピー／move、呼出しは元の関数の費用 + O(1) |

壁の照会・更新の追加領域はO(1)。`reverse_edges` の追加領域は保持する関数次第で、`GridMoves4` をコピーすればO(V)、`std::ref` で借用すればO(1)。

セルID・座標の範囲外は `out_of_range`。盤外へ向かう壁も変更前に拒否する。無効な方向値は `invalid_argument`。`moves(from,to)` は範囲内の非隣接セルならfalse。`GridMoves4` はコピーが独立し、move後の元は空になる。`shape()` の参照は所有物に属するので、代入・move・swap後は取り直す。

## 距離上限と結果の読み方

```cpp
ahc::GridSearchOptions<double> nearby;
nearby.algorithm = ahc::SearchAlgorithm::Dijkstra;
nearby.max_distance = 10;
search.run(start, moves, nearby, ahc::enter_cost(costs));
// 距離10以下の全セルが確定する。開始費用があればそれも上限に含む。
```

全探索と、目標到達で止めた探索を次のように区別する。

| 結果API | 意味 |
| --- | --- |
| `ready()` | 正常に終わった結果がある。目標到達による終了も含む |
| `exhausted()` | 指定した距離上限の範囲を探索し尽くした。目標到達で止めた場合はfalse |
| `settled(v)` / `reached(v)` | そのセルの最短距離が確定した |
| `distance(v)` / `parent(v)` / `root(v)` | 距離／親ID／始点ID。到達不能・上限外はそれぞれ `-1` |
| `path_to(v)` / `cell_path_to(v)` / `directions_to(v)` | ID列／座標列／URDL方向列を値で返す |
| `settled_count()` | 確定したセル数 |

引数 `v` はIDと `Cell` の両方に対応する。選ばれた経路の出発点の親は `-1`。`dijkstra_from` では指定した始点も、別の始点から安く到達できれば経路の途中になる。

**目標到達で打ち切った場合、未確定セルの距離・親・始点・経路は取得できない。** `settled(v)` がfalseでも到達不能とは限らないため、取得すると `logic_error` にする。指定した目標自体は、到達できたなら確定済み、到達できなければ探索を尽くして `-1` を返せる。

## 呼び出しと費用のまとめ

`GridSearch<Cost>` は `GridShape` または `(height, width)` で構築する。始点は `int`、`Cell`、`vector<int>`、`vector<Cell>`、`initializer_list<int>` に対応する。重複始点は統合し、空の始点列は到達数0で正常終了する。`dijkstra_from` は `vector<SearchStart<Cost>>` を受け取り、各要素は `{vertex, cost}`。同じ頂点の開始費用は最小値を採る。

統一した入口は次の2つ。`sources` は上記のどの始点型でもよく、目標はIDと `Cell` の両方に対応する。

```text
search.run(sources, can_step, options = {}, edge_cost = 単位費用);
search.run_to(sources, goal, can_step, options = {}, edge_cost = 単位費用);
```

上は引数順を示す記法で、実際には必要な末尾引数を省略して呼ぶ。複数始点も同じ `run` / `run_to` で扱う。始点別の開始費用には `dijkstra_from(starts, can_step, edge_cost, options={})` を使う。この専用メソッドの設定は従来の `SearchOptions<Cost>` で、ノイズが必要なら `with_edge_noise` を費用関数へ適用する。

既存の `bfs(sources, can_step, options={})`、`zero_one_bfs / dijkstra(sources, can_step, edge_cost, options={})` と各 `_to` も引き続き利用できる。こちらの設定は `SearchOptions<Cost>` または `GridSearch<Cost>::Options`。統一入口の `RunOptions` と区別する。

盤面・通行条件・費用の**形状を一致させる**。探索中はそれらを変更しない。始点は壁の判定を通さず登録するので、壁セルを始点にしたくなければ事前に確認する。独自の通行条件 `bool(int,int)` も渡せる。盤内4近傍への条件を呼び出す回数や、費用の検査がグラフ全体に及ぶことは保証しない。

作業領域は所有・再利用する。コピーは独立し、`reset(shape)` は結果を消して領域を作り直す。move後の元は空・結果なし。`swap` で形状と結果をまとめて交換できる。始点・目標・上限の不正や、未知の算法・不正なノイズ幅・非対応のノイズ設定は探索前に拒否し、旧結果を保持する。探索中の費用不正・callback例外などでは結果を無効化する。[例外と数値の詳細](shortest_path.md#失敗時の状態と数値) を参照。

`run` / `run_to` は探索開始時に算法を選び、各算法の探索器へ渡す。辺ごとに算法を分岐する構成ではない。ノイズを選ぶと固定ハッシュと費用加算、BFSへ費用関数を渡すと単位費用の検査が加わる。

全セル数をV、始点入力数をK、今回候補に登録した相異なるセル数をRとする。Rは未確定の候補も含み、`settled_count()` とは異なる。通常の再探索開始はO(1)で、4近傍のBFS・0/1 BFSはO(K+R+1)、DijkstraはO(K+(R+1) log(R+2))。実際に確定したセルから各4方向だけを調べるため、近場で打ち切る探索ではV全体を毎回処理しない。各callbackの費用は別に加える。

構築・`reset` はO(V)。探索結果は32bitの世代印で区別し、約2^31回に1回の世代周回時だけ印配列をO(V)で消去する。保持領域はO(V)で、従来の8bit確定フラグから3Vバイト増える。前回触れたセルでも、今回到達していなければ古い距離・経路は返さない。

同点乱択を有効にするとBFS・0/1では最大4辺を並べ替える。各候補のハッシュ計算は1回にし、挿入ソートを使う。行先が確定済みの辺はID・費用を検査した後に除く。Dijkstraではヒープの同点比較が加わる。`GridMoves4` の通行判定は両端を座標へ変換せず、ID差で上下を判定し、左右だけ行またぎを確認する。範囲外・非隣接セル・幅1の盤面に対する契約は変えない。

最初の探索や必要容量の増加時は確保が発生し、その後の探索で容量を再利用する。`vector<Cell>` の始点は毎回ID列へ変換・確保し、別途O(K)の一時領域を使うので、反復が多ければID列を用意する。経路復元は長さLに対してO(L)の時間・追加領域。任意グラフの走査辺数を含む計算量と作業配列の内訳は [探索本体の仕様](shortest_path.md#計算量と確保) を参照。

`enter_cost` のGridは関数より長く生存させる。`reverse_edges` に大きな `GridMoves4` を渡すと1回コピーするため、必要なら `std::ref(moves)` を渡して借用する。状態展開・8近傍・周期境界は [ShortestPathの利用例](shortest_path.md#状態を増やす) を組み合わせる。動的な費用変更後の差分再探索は行わない。

## 動く例と検証

通常BFSで費用を省略した `run` は、個別の `bfs` と同じ処理を使う。費用関数を渡した場合は、各通行可能辺の費用が厳密に1かを引き続き検査する。

通行条件が同じ形状の `GridMoves4` なら、既知の4方向を直接展開してセル壁・辺壁を調べる。辺ごとのID・隣接・方向の再判定を省くが、近傍順と経路の選び方は変えない。任意callback、派生型、異なる形状の通行条件は従来の判定を使う。利用者が呼出し方を切り替える必要はない。

[設定を切り替える例](../../examples/grid_unified_minimal.cpp) が最初の入口。単一ヘッダだけでビルドできる。既存の [個別メソッドの例](../../examples/grid_path_minimal.cpp) と [向き・時刻を含む例](../../examples/grid_state_minimal.cpp) も外部入力不要。

```sh
python3 template/build.py test examples
g++ -std=c++17 -O2 -Itemplate/single_include template/examples/grid_unified_minimal.cpp -o /tmp/grid_unified_minimal
```

[統一入口の検証](../../tests/results/grid-unified.md) は、単一ヘッダ・設定引数の確認範囲を記録する。

[最適化の検証](../../tests/results/grid-optimized.md) は、同じAPIでの反復探索・同点乱択・障害物判定の変更を扱う。幅1・2や行またぎを含む壁の更新は、全セル対の座標に基づく参照判定へ照合する。

[既存の統合テスト](../../tests/grid_path_test.cpp) は有向格子の距離を独立Floyd法へ照合し、経路、壁、逆辺、複数始点、打切り、乱択、例外後の状態も確認する。結果は [検証記録](../../tests/results/search-expanded.md) を参照。

入口の切り替え・旧版・直接実装・壁・進入費用・ノイズを組み合わせた性能比較は、ローカル専用の `template/benchmarks/` に保存している。状態展開の追加費用や、各補助関数を単独で使った場合の速度は未測定。

## 1ファイルの取り込みと更新

利用先へ [ahc_grid.hpp](../../single_include/ahc_grid.hpp) をコピーしてincludeするか、内容を提出コードの先頭へ貼り付ける。追加のローカルヘッダやPythonは不要。`Grid`、盤面変換・集計、`Bfs4`、`ShortestPath`、固定ノイズもこのファイルに含む。

リポジトリで修正する場合は `src/` が原本。単一ヘッダを直接編集せず、生成し直す。

```sh
python3 template/amalgamate.py         # 単一ヘッダを生成。
python3 template/amalgamate.py --check # 原本との同期を確認。
```

個別導入用の [grid_path.hpp](../../src/grid_path.hpp) も維持する。こちらは `grid.hpp`、`shortest_path.hpp`、`search_noise.hpp` と一緒に配置する。

条件別ループ・既知4近傍・BFS入口の共通化は [最新の検証](../../tests/results/grid-specialized.md) に記録する。性能は専用実装・直前版と比較済みだが、壁あり同点乱択の一部には直前版からの退行が残る。
