#include "ahc_grid.hpp"

#include <iostream>

int main() {
    auto moves = ahc::GridMoves4::from_strings({".....", "..#..", "....."});
    const ahc::Cell start{0, 0}, goal{0, 4};
    // ノイズも使うため距離をdoubleで持つ。整数費用だけならGridSearch<>でよい。
    ahc::GridSearch<double> search(moves.shape());
    ahc::GridSearch<double>::RunOptions options;

    // 設定を省略した場合はBFS。各移動の費用は1。
    search.run_to(start, goal, moves);
    std::cout << "BFS: " << search.distance(goal) << '\n';

    ahc::Grid<int> cost(moves.shape(), 0);
    cost(0, 2) = 1;
    options.algorithm = ahc::SearchAlgorithm::ZeroOneBfs;
    search.run_to(start, goal, moves, options, ahc::enter_cost(cost));
    std::cout << "0/1: " << search.distance(goal) << '\n';

    cost.fill(1);
    cost(0, 2) = 9;
    options.algorithm = ahc::SearchAlgorithm::Dijkstra;
    search.run_to(start, goal, moves, options, ahc::enter_cost(cost));
    std::cout << "weighted: " << search.distance(goal) << '\n';

    // 費用へ固定ノイズを足す。seedを変えると別の経路候補を作れる。
    options.noise = ahc::NoiseOptions{0.2, 42};
    search.run_to(start, goal, moves, options, ahc::enter_cost(cost));
    std::cout << "noisy: " << search.distance(goal) << ' '
              << search.directions_to(goal) << '\n';

    // 元の最短距離を保ちたい場合はtie_seedを使う。
    options = {};
    options.tie_seed = 42;
    search.run_to(start, goal, moves, options);
    std::cout << "random shortest: " << search.distance(goal) << '\n';
}
