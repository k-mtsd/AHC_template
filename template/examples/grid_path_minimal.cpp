#include "grid_path.hpp"
#include "search_noise.hpp"

#include <iostream>

int main() {
    auto moves = ahc::GridMoves4::from_strings({".....", "..#..", "....."});
    const auto shape = moves.shape();
    const ahc::Cell start{0, 0}, goal{0, 4};
    ahc::GridSearch<> search(shape);

    // 移動回数が最小の経路。目標が確定したら探索を終える。
    search.bfs_to(start, goal, moves);
    std::cout << "BFS: " << search.distance(goal) << ' ' << search.directions_to(goal) << '\n';

    // 通過料が0か1。下の行を経由すれば通過料を避けられる。
    ahc::Grid<int> toll(shape, 0);
    toll(0, 2) = 1;
    search.zero_one_bfs_to(start, goal, moves, ahc::enter_cost(toll));
    std::cout << "0/1: " << search.distance(goal) << '\n';

    // 到着マスの費用。始点自身の費用は含めない。
    ahc::Grid<int> cost(shape, 1);
    cost(0, 2) = 9;
    search.dijkstra_to(start, goal, moves, ahc::enter_cost(cost));
    std::cout << "Dijkstra: " << search.distance(goal) << '\n';

    // 元の最短距離を変えず、同点の経路だけを変えたい場合。
    ahc::SearchOptions<> options;
    options.tie_seed = 42;
    const ahc::Cell tie_goal{2, 4};
    search.bfs_to(start, tie_goal, moves, options);
    std::cout << "random shortest: " << search.distance(tie_goal) << '\n';

    // 費用そのものを揺らす場合。辺ごとのノイズは探索中ずっと同じ。
    ahc::GridSearch<double> noisy(shape);
    noisy.dijkstra_to(start, goal, moves, ahc::with_edge_noise(ahc::enter_cost(cost), 0.2, 42));
    std::cout << "noisy path: " << noisy.directions_to(goal) << '\n';

    // 半径2以内だけを探索。複数の始点も同じインターフェースで渡せる。
    options = {};
    options.max_distance = 2;
    search.bfs(std::vector<ahc::Cell>{{0, 0}, {2, 4}}, moves, options);
    std::cout << "within radius: " << search.settled_count() << '\n';

    // 接続開始地点ごとに異なる初期費用を持つ多始点探索。
    search.dijkstra_from({{shape.id(start), 10}, {shape.id(2, 4), 0}},
                          moves, ahc::enter_cost(cost));
    std::cout << "initial costs: " << search.distance(goal) << '\n';
}
