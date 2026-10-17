#include "grid_search.hpp"

#include <iostream>
#include <vector>

int main() {
    const auto board = ahc::from_strings({
        "S...#G",
        ".##...",
        "......",
    });
    const auto& shape = board.shape();
    const int start = shape.id(0, 0);
    const int goal = shape.id(0, 5);
    const auto can_step = [&](int from, int to) {
        return board[from] != '#' && board[to] != '#';
    };

    ahc::Bfs4 bfs(shape);
    bfs.run(start, can_step);
    std::cout << "distance: " << bfs.distance(goal) << '\n';
    std::cout << "path:";
    for (int id : bfs.path_to(goal)) {
        const auto cell = shape.coord(id);
        std::cout << " (" << cell.row << ',' << cell.col << ')';
    }
    std::cout << '\n';

    // 同じ配列で次の探索を行う。最寄り始点の ID も取得できる。
    bfs.run({start, goal}, can_step);
    const int target = shape.id(2, 3);
    const auto nearest = shape.coord(bfs.root(target));
    std::cout << "nearest source to (2,3): (" << nearest.row << ',' << nearest.col
              << "), distance: " << bfs.distance(target) << '\n';

    const auto components = ahc::connected_components4(shape, [&](int id) {
        return board[id] != '#';
    });
    std::cout << "components: " << components.count()
              << ", size: " << components.sizes.front() << '\n';
}
