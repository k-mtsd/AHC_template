# 探索拡張後の正しさ検証

以下は確認当時の構成・コマンドを残した記録です。`template/benchmarks/` は現在ローカル専用でcloneには含まれず、通常テストには不要です。

確認日：2026-10-14。状態：成功。既存の盤面操作・BFSを含む6テストと、向き・時刻の状態拡張を含む5使用例を、通常・Release・ASan/UBSanの3構成でビルドして実行した。合計33実行すべて終了コード0。3構成のテスト・使用例の標準出力も一致した。

## 環境と再実行

Ubuntu 22.04.5 LTS / WSL2、Linux 5.15.153.1-microsoft-standard-WSL2、Intel Core i7-12700、g++ 13.1.0、Python 3.10.12。共通フラグは `-std=c++17 -Wall -Wextra -Wpedantic -Werror`。通常は `-O2`、Releaseは `-O3 -DNDEBUG`。

```sh
python3 template/build.py test examples --build-dir /tmp/ahc-search-normal
python3 template/build.py test examples --release --build-dir /tmp/ahc-search-release
ASAN_OPTIONS=detect_leaks=0 python3 template/build.py test examples --sanitize --build-dir /tmp/ahc-search-sanitize
python3 template/build.py bench --release --build-dir /tmp/ahc-search-benchmark
```

Sanitizerのフラグは `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`。LeakSanitizerはptraceを使う実行環境で起動できないため無効化した。リーク検査は未実施。Releaseでもテストの判定は省略されない。

## 確認した内容

| 対象 | 検証内容 | 通常・Release・ASan/UBSan |
|---|---|---|
| [基本操作](../grid_test.cpp) | 座標・近傍・方向・周期境界・走査・形状検査・所有権と例外保証 | 各33,527チェック成功 |
| [盤面操作](../grid_ops_test.cpp) | 回転・反転・切り出し・自己貼付・矩形和・矩形加算・境界と不正入力 | 各12,263チェック成功 |
| [従来のBFS](../grid_search_test.cpp) | 独立したFloyd–Warshallとの距離比較、復元・多始点・連結成分・例外後の再使用 | 成功 |
| [最短路コア](../shortest_path_test.cpp) | 1〜18頂点の有向グラフを各算法540件生成。BFS・0/1 BFS・Dijkstraを全点対参照と比較し、Dijkstraでは始点費用と実数費用を追加照合。goal・距離上限・同点乱択・空／重複始点・0費用循環・大量再登録・型変換・桁あふれ・例外後の再使用・copy/move/reset | 成功 |
| [固定ノイズ](../search_noise_test.cpp) | 値域、seed再現性、呼出順不変性、有向／対称、幅0、極端な幅、非有限値拒否、加算overflow、コールバックのコピーとムーブ所有 | 成功 |
| [盤面探索の統合](../grid_path_test.cpp) | 1〜4行・1〜4列の96盤面について、3算法×通常／同点乱択／距離上限の864探索と288目標探索を独立参照と比較。辺壁・セル壁・座標／ID API・経路／方向列・到着費用・逆辺・固定ノイズ込み費用・例外保証も検査 | 成功 |
| [使用例](../../examples/README.md) | 外部入力なしの5例を実行。方向変更費用は5、時刻1に中央セルが予約された通路の到着時刻は3 | 成功・3構成の出力一致 |

最短路コアの乱択seedは `0x50544853`、盤面統合は `0x47504154`。参照計算は隣接行列から行い、探索コアを呼び出さない。復元経路の辺と費用、最寄り始点、親、確定数も照合した。固定ノイズを使う浮動小数の参照比較は許容誤差 `1e-10`、コアの実数試験は2進で正確に表せる1/4刻みを使用した。

探索で見つけた境界の修正も検査している。0/1以外の実数を小さい型へ変換すると丸めで0/1になる場合でも拒否する。距離上限がある場合は、その外にある候補の加算が桁あふれするケースも除外する。上限なしの桁あふれは例外となり、結果は利用不可となる。

全4ベンチマークのReleaseビルドも成功。探索コアだけの性能計測は別記録（`template/benchmarks/archive/results/search-expanded.md`）に分離した。既存の初回記録は変更していない。

## 検証したソース

ビルド開始前と全検証・計測後で、以下6ヘッダのSHA-256が一致した。

| ファイル | SHA-256 |
|---|---|
| [grid.hpp](../../src/grid.hpp) | `0ca531b0b823409f1cdc75211d5e8e622a6ea2d50d9818f489b2ea1fb2494360` |
| [grid_ops.hpp](../../src/grid_ops.hpp) | `2394152ea0cbc5702e33f142fb4fd7bb5e07d99361177eae192a70df6ddebbf7` |
| [grid_path.hpp](../../src/grid_path.hpp) | `f0d1ad0b322bf2e0e34350ff397e725d04c1bde5a49e12c544003b441154716d` |
| [grid_search.hpp](../../src/grid_search.hpp) | `acfc54f0d91372dc40a462d813ab778d7c5cbfa5dc27a7dadd435cb481943e3f` |
| [search_noise.hpp](../../src/search_noise.hpp) | `85de3fcfce5a249dc1d929c31e43753634358f08deccee78b727918a5ae1e50f` |
| [shortest_path.hpp](../../src/shortest_path.hpp) | `965cbded561ce262557e553cca06bd5fe08c4ecb512ad75fc25b58518d28a5e4` |

| テスト | SHA-256 |
|---|---|
| [grid_test.cpp](../grid_test.cpp) | `270d410fa319236d9d2593a7d0793650cff965a7a2e0070f9f725ae60edd1132` |
| [grid_ops_test.cpp](../grid_ops_test.cpp) | `36b5f948bf7e292d33a1ae0281f7a90ade7b4b6d621ac08732b6a34c2b28d487` |
| [grid_search_test.cpp](../grid_search_test.cpp) | `3d522e96aa470d5787fd3dc1e62e91b7140a9c228de2a216ba04dc7029c295cb` |
| [shortest_path_test.cpp](../shortest_path_test.cpp) | `303a58ca33aedf226faae01994e2e53fec13d0fa0587e2b7e7aef60eca9494ff` |
| [search_noise_test.cpp](../search_noise_test.cpp) | `e20612f0feadc6a83c1a4750cb34e95c2912394f8729a04efe692b07183cb8c1` |
| [grid_path_test.cpp](../grid_path_test.cpp) | `d04c76caf0ff97a16495d91911317f4f0a20b62eafc0c72740f7945c7ef4f7cf` |

先行検証時点の `build.py` のSHA-256：`d5f9cc217a390db361396730fe3b8166ebc575d6adc393404e01facdb56b487d`。この後の変更は下記の5番目のベンチマーク登録のみで、テスト・使用例・コンパイル設定は変えていない。

## 未確認範囲

LeakSanitizer、実際の確保失敗を注入する試験、他コンパイラ・OS、巨大状態数、実コンテストでの得点は未確認。`reset`の確保失敗時に旧結果を保持する構造は実装で確認しているが、確保失敗の実験結果とは区別する。APIの前提を破る探索中のグラフ変更や、同じworkspaceへの再入呼び出しは保証対象外。

## 公開側の独立性と説明書

ルートの `README.md`・`AGENTS.md`・`.gitignore` と `template/` だけを新しい一時ディレクトリへコピーし、ビルド成果物を除いた。`research/` が存在しないことを確認した上で、Releaseの6テスト・5使用例を実行し、当時の4ベンチマークをビルドした。すべて成功した。

6ヘッダをそれぞれ単独includeしたプログラムをビルドし、全ヘッダを2つの翻訳単位にincludeしてリンク・実行した。新しい3ガイド（盤面探索・状態IDの探索・辺ノイズ）のC++コード片もビルド・実行した。APIの説明は実装と別担当者が照合し、初期費用付き多始点の親、関数オブジェクトの所有権、変換用一時領域の説明を修正した。

研究側は引き続きGit除外対象で、`git ls-files -- research` は空。既存の `past_problems` とビルド成果物の除外も維持した。提供解法・問題固有の入力を公開側へコピーしていない。

その後、壁・費用・ノイズを組み合わせたベンチ（`template/benchmarks/extra/grid_path_bench.cpp`）を追加した。最終版の `build.py` と同ベンチを公開側だけのコピーへ反映し、全5ベンチのReleaseビルドと新ベンチの実行・結果照合が成功した。最終 `build.py` のSHA-256は `aad2a9f8739e6973eea88fc9c235d57fd9427235e8537d55e23d524a95b5ee85`。新ベンチの計測値はこの確認実行では採用せず、単独計測した記録（`template/benchmarks/archive/results/grid-path-expanded.md`）へ分離した。

公開文書と今回参照・更新した研究側文書の相対リンク・見出しリンクを照合し、不足はなかった。APIの実装済み／設計案の区分と計画も更新した。
