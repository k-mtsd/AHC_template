#include "grid_ops.hpp"

#include <climits>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

int checks = 0;

void check(bool ok, const char* expression, int line) {
    ++checks;
    if (!ok) {
        throw std::runtime_error("line " + std::to_string(line) + ": " + expression);
    }
}

#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)

template <class Exception, class Function>
void expect_throw(Function&& function) {
    bool caught = false;
    try {
        function();
    } catch (const Exception&) {
        caught = true;
    }
    CHECK(caught);
}

template <class T>
bool equal(const ahc::Grid<T>& lhs, const ahc::Grid<T>& rhs) {
    if (lhs.height() != rhs.height() || lhs.width() != rhs.width()) return false;
    for (int id = 0; id < lhs.size(); ++id) {
        if (lhs[id] != rhs[id]) return false;
    }
    return true;
}

void check_transforms() {
    using namespace ahc;
    const auto letters = from_strings({"abc", "def"});
    CHECK(to_strings(transpose(letters)) == std::vector<std::string>({"ad", "be", "cf"}));
    CHECK(to_strings(rotate_cw(letters)) == std::vector<std::string>({"da", "eb", "fc"}));
    CHECK(to_strings(rotate_cw(letters, -1)) == std::vector<std::string>({"cf", "be", "ad"}));
    CHECK(to_strings(rotate_cw(letters, 2)) == std::vector<std::string>({"fed", "cba"}));
    CHECK(to_strings(flip_horizontal(letters)) == std::vector<std::string>({"cba", "fed"}));
    CHECK(to_strings(flip_vertical(letters)) == std::vector<std::string>({"def", "abc"}));
    CHECK(to_strings(letters) == std::vector<std::string>({"abc", "def"}));

    for (int height = 0; height <= 6; ++height) {
        for (int width = 0; width <= 6; ++width) {
            Grid<int> grid(height, width);
            for (int id = 0; id < grid.size(); ++id) grid[id] = id;
            CHECK(equal(transpose(transpose(grid)), grid));
            CHECK(equal(flip_horizontal(flip_horizontal(grid)), grid));
            CHECK(equal(flip_vertical(flip_vertical(grid)), grid));
            CHECK(equal(rotate_cw(grid, 2), flip_vertical(flip_horizontal(grid))));
            CHECK(equal(rotate_cw(grid), transpose(flip_vertical(grid))));
            CHECK(equal(rotate_cw(grid, INT_MIN), grid));
            CHECK(equal(rotate_cw(grid, INT_MAX), rotate_cw(grid, -1)));
            for (int turns = -7; turns <= 7; ++turns) {
                CHECK(equal(rotate_cw(rotate_cw(grid, turns), -turns), grid));
            }
        }
    }
    const Grid<int> very_tall(INT_MAX, 0);
    CHECK(transpose(very_tall).width() == INT_MAX);
    CHECK(rotate_cw(very_tall).width() == INT_MAX);
    CHECK(flip_horizontal(very_tall).height() == INT_MAX);
    CHECK(flip_vertical(very_tall).height() == INT_MAX);
}

void check_rectangles() {
    using namespace ahc;
    const auto original = from_strings({"abcd", "efgh", "ijkl"});
    CHECK(to_strings(crop(original, {0, 1, 3, 3})) ==
          std::vector<std::string>({"bc", "fg", "jk"}));
    CHECK(crop(original, {3, 1, 3, 3}).height() == 0);
    CHECK(crop(original, {3, 1, 3, 3}).width() == 2);
    CHECK(crop(original, {1, 4, 3, 4}).height() == 2);
    CHECK(crop(original, {1, 4, 3, 4}).width() == 0);

    auto changed = original;
    fill_rect(changed, {1, 1, 3, 3}, '#');
    CHECK(to_strings(changed) == std::vector<std::string>({"abcd", "e##h", "i##l"}));
    fill_rect(changed, {3, 4, 3, 4}, '?');
    CHECK(to_strings(changed) == std::vector<std::string>({"abcd", "e##h", "i##l"}));

    const std::vector<Rect> invalid = {
        {-1, 0, 0, 0}, {0, -1, 0, 0}, {2, 0, 1, 0}, {0, 2, 0, 1},
        {0, 0, 4, 0}, {0, 0, 0, 5}, {INT_MIN, 0, INT_MAX, 0}};
    for (Rect rect : invalid) {
        expect_throw<std::out_of_range>([&] { crop(changed, rect); });
        const auto before = changed;
        expect_throw<std::out_of_range>([&] { fill_rect(changed, rect, '!'); });
        CHECK(equal(changed, before));
    }

    // 自己貼り付けを全列挙する。参照計算は変更前のコピーから読み取る。
    for (int top = 0; top <= original.height(); ++top) {
        for (int bottom = top; bottom <= original.height(); ++bottom) {
            for (int left = 0; left <= original.width(); ++left) {
                for (int right = left; right <= original.width(); ++right) {
                    const Rect rect{top, left, bottom, right};
                    for (int row = 0; row + bottom - top <= original.height(); ++row) {
                        for (int col = 0; col + right - left <= original.width(); ++col) {
                            auto actual = original;
                            auto expected = to_strings(original);
                            const auto snapshot = expected;
                            for (int r = top; r < bottom; ++r) {
                                for (int c = left; c < right; ++c) {
                                    expected[row + r - top][col + c - left] = snapshot[r][c];
                                }
                            }
                            paste(actual, rect, actual, {row, col});
                            CHECK(to_strings(actual) == expected);
                        }
                    }
                }
            }
        }
    }

    auto destination = original;
    const auto patch = from_strings({"XY", "ZW"});
    paste(patch, destination, {1, 2});
    CHECK(to_strings(destination) == std::vector<std::string>({"abcd", "efXY", "ijZW"}));
    const auto before = destination;
    for (Cell origin : std::vector<Cell>{{-1, 0}, {0, -1}, {2, 0}, {0, 3}, {INT_MAX, INT_MAX}}) {
        expect_throw<std::out_of_range>([&] { paste(patch, destination, origin); });
        CHECK(equal(destination, before));
    }
    expect_throw<std::out_of_range>([&] { paste(destination, {0, 0, 99, 99}, destination, {0, 0}); });
    CHECK(equal(destination, before));
    paste(Grid<char>(0, 0), destination, {3, 4});
    CHECK(equal(destination, before));
    expect_throw<std::out_of_range>([&] { paste(Grid<char>(0, 2), destination, {3, 4}); });

    Grid<int> very_tall(INT_MAX, 0);
    CHECK(crop(very_tall, full_rect(very_tall.shape())).height() == INT_MAX);
    fill_rect(very_tall, full_rect(very_tall.shape()), 1);
}

void check_prefix_sums() {
    using namespace ahc;
    std::mt19937 random(27031);
    for (int height = 0; height <= 6; ++height) {
        for (int width = 0; width <= 6; ++width) {
            Grid<int> grid(height, width);
            for (int& value : grid) value = static_cast<int>(random() % 101) - 50;
            const PrefixSum2D<> sums(grid);
            for (int top = 0; top <= height; ++top) {
                for (int bottom = top; bottom <= height; ++bottom) {
                    for (int left = 0; left <= width; ++left) {
                        for (int right = left; right <= width; ++right) {
                            std::int64_t expected = 0;
                            for (int r = top; r < bottom; ++r) {
                                for (int c = left; c < right; ++c) expected += grid(r, c);
                            }
                            CHECK(sums.sum({top, left, bottom, right}) == expected);
                        }
                    }
                }
            }
            expect_throw<std::out_of_range>([&] { sums.sum({0, 0, height + 1, width}); });
            const auto total = sums.sum(full_rect(grid.shape()));
            grid.fill(777);
            CHECK(sums.sum(full_rect(grid.shape())) == total);
        }
    }
    const Grid<std::int64_t> large(3, 4, 1000000000LL);
    PrefixSum2D<> sums(large);
    CHECK(sums.sum({0, 0, 3, 4}) == 12000000000LL);
    PrefixSum2D<> copied;
    copied = sums;
    PrefixSum2D<> moved(std::move(sums));
    CHECK(sums.shape().height() == 0 && sums.shape().width() == 0);
    CHECK(sums.sum({0, 0, 0, 0}) == 0);
    CHECK(moved.sum({0, 0, 3, 4}) == copied.sum({0, 0, 3, 4}));
    sums = std::move(moved);
    CHECK(moved.sum({0, 0, 0, 0}) == 0);
    sums = sums;
    CHECK(sums.sum({0, 0, 3, 4}) == 12000000000LL);
    expect_throw<std::length_error>([] { PrefixSum2D<> rejected(Grid<int>(INT_MAX, 0)); });
    expect_throw<std::length_error>([] { PrefixSum2D<> rejected(Grid<int>(0, INT_MAX)); });
    PrefixSum2D<double> real(Grid<double>(2, 2, 0.25));
    CHECK(real.sum({0, 0, 2, 2}) == 1.0);
}

void check_difference() {
    using namespace ahc;
    std::mt19937 random(83457);
    for (int height = 0; height <= 6; ++height) {
        for (int width = 0; width <= 6; ++width) {
            GridDifference2D<> difference(height, width);
            Grid<std::int64_t> reference(height, width, 0);
            for (int iteration = 0; iteration < 300; ++iteration) {
                int top = static_cast<int>(random() % (height + 1));
                int bottom = static_cast<int>(random() % (height + 1));
                int left = static_cast<int>(random() % (width + 1));
                int right = static_cast<int>(random() % (width + 1));
                if (top > bottom) std::swap(top, bottom);
                if (left > right) std::swap(left, right);
                const auto delta = static_cast<std::int64_t>(random() % 101) - 50;
                difference.add({top, left, bottom, right}, delta);
                for (int r = top; r < bottom; ++r) {
                    for (int c = left; c < right; ++c) reference(r, c) += delta;
                }
                if (iteration % 17 == 0) {
                    CHECK(equal(difference.materialize(), reference));
                    CHECK(equal(difference.materialize(), reference));
                }
            }
            CHECK(equal(difference.materialize(), reference));
            expect_throw<std::out_of_range>([&] { difference.add({0, 0, height + 1, width}, 1); });
            CHECK(equal(difference.materialize(), reference));
            auto copied = difference;
            difference.clear();
            CHECK(equal(difference.materialize(), Grid<std::int64_t>(height, width, 0)));
            CHECK(equal(copied.materialize(), reference));
            GridDifference2D<> assigned(1, 1);
            assigned = copied;
            CHECK(equal(assigned.materialize(), reference));
            auto moved = std::move(copied);
            CHECK(equal(moved.materialize(), reference));
            CHECK(copied.shape().height() == 0 && copied.shape().width() == 0);
            copied.add({0, 0, 0, 0}, 5);
            copied.clear();
            CHECK(copied.materialize().empty());
            copied = std::move(moved);
            CHECK(equal(copied.materialize(), reference));
            CHECK(moved.materialize().empty());
        }
    }
    expect_throw<std::invalid_argument>([] { GridDifference2D<> bad(-1, 3); });
    expect_throw<std::length_error>([] { GridDifference2D<> bad(INT_MAX, 0); });
    expect_throw<std::length_error>([] { GridDifference2D<> bad(0, INT_MAX); });
    expect_throw<std::length_error>([] { GridDifference2D<> bad(46340, 46340); });
    GridDifference2D<double> real(2, 3);
    real.add({0, 0, 2, 3}, 0.5);
    real.add({0, 1, 1, 3}, -0.25);
    CHECK(real.materialize()(0, 1) == 0.25);
    CHECK(real.materialize()(1, 1) == 0.5);
}

struct ThrowingValue {
    int value = 0;
    static int writes_before_throw;
    ThrowingValue() = default;
    explicit ThrowingValue(int n) : value(n) {}
    ThrowingValue(const ThrowingValue&) = default;
    ThrowingValue& operator=(const ThrowingValue& other) {
        if (writes_before_throw == 0) throw std::runtime_error("injected assignment failure");
        if (writes_before_throw > 0) --writes_before_throw;
        value = other.value;
        return *this;
    }
};
int ThrowingValue::writes_before_throw = -1;

void check_throwing_elements() {
    using namespace ahc;
    Grid<ThrowingValue> destination(2, 2, ThrowingValue(1));
    const Grid<ThrowingValue> source(2, 2, ThrowingValue(9));
    ThrowingValue::writes_before_throw = 1;
    expect_throw<std::runtime_error>([&] { paste(source, destination, {0, 0}); });
    CHECK(destination[0].value == 9);
    CHECK(destination[1].value == 1);
    CHECK(destination.height() == 2 && destination.width() == 2);
    ThrowingValue::writes_before_throw = 1;
    expect_throw<std::runtime_error>([&] { fill_rect(destination, {0, 0, 2, 2}, ThrowingValue(3)); });
    CHECK(destination[0].value == 3 && destination[1].value == 1);
    // 自己貼り付け用の退避中に失敗した場合、貼り付け先は変更されない。
    ThrowingValue::writes_before_throw = 0;
    expect_throw<std::runtime_error>([&] { paste(destination, {0, 0, 1, 2}, destination, {1, 0}); });
    CHECK(destination[2].value == 1 && destination[3].value == 1);
    ThrowingValue::writes_before_throw = -1;
}

}  // 無名名前空間

int main() {
    try {
        check_transforms();
        check_rectangles();
        check_prefix_sums();
        check_difference();
        check_throwing_elements();
        std::cout << "grid_ops_test: " << checks << " checks passed\n";
    } catch (const std::exception& error) {
        std::cerr << "grid_ops_test: " << error.what() << '\n';
        return 1;
    }
}
