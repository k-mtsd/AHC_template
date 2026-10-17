#include "grid.hpp"

#include <iostream>

int main() {
    // 文字マップと数値状態で、同じ行優先の ID を使う。
    auto board = ahc::from_strings({"..#.", "....", ".#.."});
    const auto& shape = board.shape();
    const int start = shape.id(1, 1);

    std::cout << "open neighbors:";
    for (int next : shape.neighbors4(start)) {
        if (board[next] == '#') continue;
        const auto p = shape.coord(next);
        std::cout << " (" << p.row << ',' << p.col << ')';
    }
    std::cout << '\n';

    int visible = 0;
    shape.for_each_ray(start, ahc::Dir4::Right, [&](int id) {
        if (board[id] == '#') return false;
        ++visible;
        return true;
    });
    std::cout << "visible to right: " << visible << '\n';

    ahc::Grid<int> visits(shape, 0);
    ++visits[start];
    const auto wrapped = shape.coord(shape.wrapped_step(shape.id(0, 0), ahc::Dir4::Up));
    std::cout << "wrapped up: " << wrapped.row << ',' << wrapped.col << '\n';
    std::cout << "visits: " << visits(1, 1) << '\n';
}
