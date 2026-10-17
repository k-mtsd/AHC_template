#include "grid_ops.hpp"

#include <iostream>
#include <string>

int main() {
    const auto piece = ahc::from_strings({"ab", "cd"});
    auto board = ahc::from_strings({"....", "....", "...."});
    ahc::paste(ahc::rotate_cw(piece), board, {1, 1});
    for (const std::string& row : ahc::to_strings(board)) {
        std::cout << row << '\n';
    }

    ahc::GridDifference2D<> coverage(3, 4);
    coverage.add({0, 0, 2, 3}, 1);
    coverage.add({1, 1, 3, 4}, 2);
    const auto values = coverage.materialize();
    const ahc::PrefixSum2D<> sums(values);
    std::cout << "total: " << sums.sum({0, 0, 3, 4}) << '\n';
    std::cout << "overlap: " << sums.sum({1, 1, 2, 3}) << '\n';
}
