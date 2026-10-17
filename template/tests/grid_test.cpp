#include "grid.hpp"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
int checks = 0;

void check(bool condition, const char* expression, int line) {
    ++checks;
    if (!condition) {
        std::cerr << "grid_test.cpp:" << line << ": CHECK(" << expression << ") failed\n";
        std::exit(1);
    }
}
#define CHECK(...) check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

template<class Exception, class Function>
void expect_throw(Function&& function) {
    bool caught = false;
    try {
        function();
    } catch (const Exception&) {
        caught = true;
    } catch (...) {
        CHECK(false && "unexpected exception type");
    }
    CHECK(caught);
}

template<class Range>
std::vector<int> as_vector(const Range& range) {
    return {range.begin(), range.end()};
}

int direction_rank(ahc::Cell delta) {
    if (delta.row < 0) return delta.col == 0 ? 0 : delta.col > 0 ? 1 : 7;
    if (delta.row == 0) return delta.col > 0 ? 2 : 6;
    return delta.col > 0 ? 3 : delta.col == 0 ? 4 : 5;
}

// 全セルから幾何学的に抽出する参照。実装の境界分岐やID差分を使わない。
std::vector<int> reference_neighbors(int h, int w, ahc::Cell source, bool diagonal) {
    std::vector<std::pair<int, int>> ranked;
    for (int r = 0; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            const int dr = r - source.row;
            const int dc = c - source.col;
            const int ar = std::abs(dr);
            const int ac = std::abs(dc);
            if (diagonal ? std::max(ar, ac) == 1 : ar + ac == 1) {
                ranked.emplace_back(direction_rank({dr, dc}), r * w + c);
            }
        }
    }
    std::sort(ranked.begin(), ranked.end());
    std::vector<int> result;
    for (auto item : ranked) result.push_back(item.second);
    return result;
}

void test_coordinates_and_directions() {
    using ahc::Cell;
    using ahc::Dir4;
    CHECK(Cell{} == Cell{0, 0});
    CHECK(Cell{2, 1} != Cell{1, 2});
    CHECK(Cell{1, INT_MAX} < Cell{2, INT_MIN});
    CHECK(Cell{2, 3} < Cell{2, 4});
    CHECK(!(Cell{2, 3} < Cell{2, 3}));
    CHECK(ahc::manhattan({INT_MIN, INT_MIN}, {INT_MAX, INT_MAX}) == 8589934590LL);
    CHECK(ahc::chebyshev({INT_MIN, INT_MAX}, {INT_MAX, INT_MIN}) == 4294967295LL);
    CHECK(ahc::manhattan({-4, 3}, {2, -5}) == 14);
    CHECK(ahc::chebyshev({-4, 3}, {2, -5}) == 8);
    const Cell displacements[] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    const std::string letters = "URDL";
    for (int i = 0; i < 4; ++i) {
        const auto dir = static_cast<Dir4>(i);
        CHECK(ahc::delta(dir) == displacements[i]);
        CHECK(ahc::direction_char(dir) == letters[i]);
        CHECK(ahc::parse_direction(letters[i]) == dir);
        CHECK(ahc::opposite(ahc::opposite(dir)) == dir);
        CHECK(ahc::turn_left(ahc::turn_right(dir)) == dir);
        CHECK(ahc::turn_right(ahc::turn_left(dir)) == dir);
        CHECK(ahc::turn_right(ahc::turn_right(dir)) == ahc::opposite(dir));
        CHECK(ahc::turn_right(dir) == static_cast<Dir4>((i + 1) % 4));
        CHECK(ahc::turn_left(dir) == static_cast<Dir4>((i + 3) % 4));
    }
    for (char c : std::string("urdl?012 ")) CHECK(!ahc::parse_direction(c));
    CHECK(!ahc::parse_direction('\0'));
    const auto invalid = static_cast<Dir4>(4);
    expect_throw<std::invalid_argument>([&] { (void)ahc::delta(invalid); });
    expect_throw<std::invalid_argument>([&] { (void)ahc::opposite(invalid); });
    expect_throw<std::invalid_argument>([&] { (void)ahc::turn_left(invalid); });
    expect_throw<std::invalid_argument>([&] { (void)ahc::turn_right(invalid); });
    expect_throw<std::invalid_argument>([&] { (void)ahc::direction_char(invalid); });
}

void test_shapes_and_neighbors() {
    using ahc::Cell;
    for (int h = 0; h <= 8; ++h) {
        for (int w = 0; w <= 8; ++w) {
            const ahc::GridShape shape(h, w);
            CHECK(shape.height() == h && shape.width() == w && shape.size() == h * w);
            CHECK(shape.empty() == (h * w == 0));
            CHECK(!shape.contains(-1, 0) && !shape.contains(0, -1));
            CHECK(!shape.contains(h, 0) && !shape.contains(0, w));
            CHECK(!shape.contains_id(-1) && !shape.contains_id(h * w));
            for (int id = 0; id < h * w; ++id) {
                const Cell expected = {id / w, id % w};
                CHECK(shape.contains(expected) && shape.contains_id(id));
                CHECK(shape.coord(id) == expected);
                CHECK(shape.coord_unchecked(id) == expected);
                CHECK(shape.id(expected) == id && shape.id(expected.row, expected.col) == id);
                CHECK(shape.id_unchecked(expected) == id);
                CHECK(shape.id_unchecked(expected.row, expected.col) == id);
                const auto four = reference_neighbors(h, w, expected, false);
                const auto eight = reference_neighbors(h, w, expected, true);
                CHECK(as_vector(shape.neighbors4(id)) == four);
                CHECK(as_vector(shape.neighbors8(id)) == eight);
                CHECK(as_vector(shape.neighbors4_unchecked(id)) == four);
                CHECK(as_vector(shape.neighbors8_unchecked(id)) == eight);
                CHECK(shape.neighbors4(id).size() == four.size());
                CHECK(shape.neighbors8(id).size() == eight.size());
                std::vector<int> callback_checked, callback_unchecked;
                shape.for_each_neighbor4(id, [&](int next) { callback_checked.push_back(next); });
                shape.for_each_neighbor4_unchecked(id, [&](int next) { callback_unchecked.push_back(next); });
                CHECK(callback_checked == four);
                CHECK(callback_unchecked == four);
                const auto owned = shape.neighbors4(id);
                (void)shape.neighbors4(0); // 戻り値同士で作業配列を共有しない。
                for (std::size_t i = 0; i < four.size(); ++i) CHECK(owned[i] == four[i]);
                for (int direction = 0; direction < 4; ++direction) {
                    const auto dir = static_cast<ahc::Dir4>(direction);
                    const Cell delta = ahc::delta(dir);
                    const Cell target = {expected.row + delta.row, expected.col + delta.col};
                    const auto next = shape.step(id, dir);
                    if (target.row >= 0 && target.row < h && target.col >= 0 && target.col < w) {
                        CHECK(next && *next == target.row * w + target.col);
                        CHECK(shape.step(*next, ahc::opposite(dir)) == id);
                    } else {
                        CHECK(!next);
                    }
                }
            }
            expect_throw<std::out_of_range>([&] { (void)shape.coord(-1); });
            expect_throw<std::out_of_range>([&] { (void)shape.coord(shape.size()); });
            expect_throw<std::out_of_range>([&] { (void)shape.id(-1, 0); });
            expect_throw<std::out_of_range>([&] { (void)shape.id(h, w); });
            expect_throw<std::out_of_range>([&] { (void)shape.neighbors4(-1); });
            expect_throw<std::out_of_range>([&] { (void)shape.neighbors8(shape.size()); });
            expect_throw<std::out_of_range>([&] { (void)shape.step(shape.size(), ahc::Dir4::Up); });
            int invalid_visits = 0;
            expect_throw<std::out_of_range>([&] {
                shape.for_each_neighbor4(-1, [&](int) { ++invalid_visits; });
            });
            expect_throw<std::out_of_range>([&] {
                shape.for_each_neighbor4(shape.size(), [&](int) { ++invalid_visits; });
            });
            CHECK(invalid_visits == 0);
        }
    }
    expect_throw<std::invalid_argument>([] { (void)ahc::GridShape(-1, 0); });
    expect_throw<std::invalid_argument>([] { (void)ahc::GridShape(1, -1); });
    expect_throw<std::length_error>([] { (void)ahc::GridShape(INT_MAX, 2); });
    expect_throw<std::length_error>([] { (void)ahc::GridShape(46341, 46341); });
    const ahc::GridShape tall(INT_MAX, 1);
    const ahc::GridShape wide(1, INT_MAX);
    CHECK(tall.size() == INT_MAX && wide.size() == INT_MAX);
    CHECK(tall.coord(INT_MAX - 1) == Cell{INT_MAX - 1, 0});
    CHECK(wide.coord(INT_MAX - 1) == Cell{0, INT_MAX - 1});
    CHECK(as_vector(tall.neighbors8(INT_MAX - 1)) == std::vector<int>{INT_MAX - 2});
    CHECK(as_vector(wide.neighbors4(INT_MAX - 1)) == std::vector<int>{INT_MAX - 2});
    CHECK(ahc::GridShape(0, INT_MAX).empty());
    CHECK(ahc::GridShape(INT_MAX, 0).empty());
    expect_throw<std::invalid_argument>([] {
        (void)ahc::GridShape(1, 1).step(0, static_cast<ahc::Dir4>(-1));
    });
    const ahc::GridShape shape(3, 3);
    int visits = 0;
    const auto throw_on_second = [&](int next) {
        ++visits;
        CHECK(next == (visits == 1 ? 1 : 5));
        if (visits == 2) throw std::runtime_error("controlled callback failure");
    };
    expect_throw<std::runtime_error>([&] { shape.for_each_neighbor4(4, throw_on_second); });
    CHECK(visits == 2);
    visits = 0;
    expect_throw<std::runtime_error>([&] { shape.for_each_neighbor4_unchecked(4, throw_on_second); });
    CHECK(visits == 2);
}

void test_wrap_and_rays() {
    using ahc::Cell;
    const int coordinates[] = {INT_MIN, -101, -1, 0, 1, 99, INT_MAX};
    for (const auto dims : std::vector<Cell>{{1, 1}, {1, 7}, {6, 1}, {3, 5}}) {
        const ahc::GridShape shape(dims.row, dims.col);
        for (int r : coordinates) {
            for (int c : coordinates) {
                const auto modulo = [](int x, int m) {
                    return static_cast<int>((static_cast<std::int64_t>(x) % m + m) % m);
                };
                CHECK(shape.wrap({r, c}) == Cell{modulo(r, dims.row), modulo(c, dims.col)});
            }
        }
        for (int start = 0; start < shape.size(); ++start) {
            for (int direction = 0; direction < 4; ++direction) {
                const auto dir = static_cast<ahc::Dir4>(direction);
                const auto destination = shape.wrapped_step(start, dir);
                CHECK(shape.contains_id(destination));
                CHECK(shape.wrapped_step(destination, ahc::opposite(dir)) == start);
                const Cell original = shape.coord(start);
                const Cell delta = ahc::delta(dir);
                const auto wrapped = shape.wrap({original.row + delta.row, original.col + delta.col});
                CHECK(destination == wrapped.row * dims.col + wrapped.col);
                std::vector<int> expected;
                for (int k = 1; k <= std::max(dims.row, dims.col); ++k) {
                    const Cell cell = {original.row + k * delta.row, original.col + k * delta.col};
                    if (cell.row < 0 || cell.row >= dims.row || cell.col < 0 || cell.col >= dims.col) break;
                    expected.push_back(cell.row * dims.col + cell.col);
                }
                std::vector<int> actual;
                shape.for_each_ray(start, dir, [&](int id) { actual.push_back(id); return true; });
                CHECK(actual == expected);
                std::vector<int> stopped;
                shape.for_each_ray(start, dir, [&](int id) { stopped.push_back(id); return false; });
                if (expected.empty()) CHECK(stopped.empty());
                else CHECK(stopped == std::vector<int>{expected.front()});
            }
        }
    }
    expect_throw<std::invalid_argument>([] { (void)ahc::GridShape(0, 2).wrap({0, 0}); });
    expect_throw<std::invalid_argument>([] { (void)ahc::GridShape(2, 0).wrap({0, 0}); });
    expect_throw<std::out_of_range>([] { (void)ahc::GridShape(2, 2).wrapped_step(4, ahc::Dir4::Up); });
    expect_throw<std::invalid_argument>([] {
        (void)ahc::GridShape(2, 2).wrapped_step(0, static_cast<ahc::Dir4>(4));
    });
    int visits = 0;
    expect_throw<std::out_of_range>([&] {
        ahc::GridShape(0, 2).for_each_ray(0, ahc::Dir4::Down, [&](int) { ++visits; return true; });
    });
    CHECK(visits == 0);
    expect_throw<std::invalid_argument>([&] {
        ahc::GridShape(1, 1).for_each_ray(0, static_cast<ahc::Dir4>(4), [](int) { return true; });
    });
    ahc::GridShape(INT_MAX, 1).for_each_ray(INT_MAX - 1, ahc::Dir4::Up, [&](int id) {
        CHECK(id == INT_MAX - 2);
        ++visits;
        return false;
    });
    CHECK(visits == 1);
    expect_throw<std::runtime_error>([] {
        ahc::GridShape(2, 2).for_each_ray(0, ahc::Dir4::Down, [](int) -> bool {
            throw std::runtime_error("controlled callback failure");
        });
    });
}

struct ThrowOnCopy {
    static int copies_until_throw;
    int value = 0;
    explicit ThrowOnCopy(int v = 0) : value(v) {}
    ThrowOnCopy(const ThrowOnCopy& other) : value(other.value) {
        if (copies_until_throw == 0) throw std::runtime_error("controlled copy failure");
        if (copies_until_throw > 0) --copies_until_throw;
    }
    ThrowOnCopy& operator=(const ThrowOnCopy& other) {
        if (copies_until_throw == 0) throw std::runtime_error("controlled copy failure");
        if (copies_until_throw > 0) --copies_until_throw;
        value = other.value;
        return *this;
    }
};
int ThrowOnCopy::copies_until_throw = -1;

void test_storage_and_strings() {
    static_assert(std::is_same<decltype(std::declval<ahc::Grid<int>&>().data()), int*>::value, "mutable data");
    static_assert(std::is_same<decltype(std::declval<const ahc::Grid<int>&>().data()), const int*>::value, "const data");
    static_assert(std::is_same<decltype(std::declval<const ahc::Grid<int>&>()[0]), const int&>::value, "const access");
    static_assert(noexcept(std::declval<ahc::Grid<int>&>().swap(std::declval<ahc::Grid<int>&>())), "noexcept swap");
    ahc::Grid<int> empty;
    CHECK(empty.empty() && empty.height() == 0 && empty.width() == 0 && empty.size() == 0);
    CHECK(empty.begin() == empty.end());
    ahc::Grid<int> grid(ahc::GridShape(3, 4), 7);
    CHECK(grid.shape().size() == 12 && grid.height() == 3 && grid.width() == 4);
    CHECK(grid.contains({2, 3}) && !grid.contains(3, 0));
    for (int id = 0; id < grid.size(); ++id) grid[id] = id * id;
    CHECK(std::vector<int>(grid.begin(), grid.end()) == std::vector<int>({0, 1, 4, 9, 16, 25, 36, 49, 64, 81, 100, 121}));
    grid[{1, 2}] = 42;
    CHECK(grid(1, 2) == 42 && grid.data()[6] == 42);
    grid.at(1, 2) = 43;
    CHECK(grid.at(6) == 43 && grid.at(ahc::Cell{1, 2}) == 43);
    const auto& const_grid = grid;
    CHECK(const_grid[ahc::Cell{1, 2}] == 43 && const_grid(1, 2) == 43);
    CHECK(const_grid.at(6) == 43 && const_grid.at(1, 2) == 43 && const_grid.at(ahc::Cell{1, 2}) == 43);
    CHECK(std::vector<int>(const_grid.begin(), const_grid.end()).size() == 12);
    expect_throw<std::out_of_range>([&] { (void)grid.at(-1); });
    expect_throw<std::out_of_range>([&] { (void)grid.at(12); });
    expect_throw<std::out_of_range>([&] { (void)grid.at(1, 4); });
    expect_throw<std::out_of_range>([&] { (void)const_grid.at(ahc::Cell{-1, 0}); });
    auto copy = grid;
    copy[0] = -8;
    CHECK(grid[0] == 0 && copy[0] == -8 && copy.data() != grid.data());
    ahc::Grid<int> assigned(1, 1, -1);
    assigned = grid;
    assigned[0] = -9;
    CHECK(grid[0] == 0 && assigned[0] == -9 && assigned.size() == grid.size());
    assigned = assigned;
    CHECK(assigned[0] == -9 && assigned.size() == 12);
    ahc::Grid<int> moved = std::move(copy);
    CHECK(moved[0] == -8 && moved.height() == 3 && moved.width() == 4);
    CHECK(copy.empty() && copy.height() == 0 && copy.width() == 0 && copy.begin() == copy.end());
    ahc::Grid<int> move_assigned(1, 2, 5);
    move_assigned = std::move(moved);
    CHECK(move_assigned[0] == -8 && move_assigned.size() == 12);
    CHECK(moved.empty() && moved.height() == 0 && moved.width() == 0);
    grid.fill(11);
    CHECK(std::all_of(grid.begin(), grid.end(), [](int value) { return value == 11; }));
    grid.swap(empty);
    CHECK(grid.empty() && empty.size() == 12 && empty[11] == 11);
    grid.reset(2, 3, 8);
    CHECK(grid.height() == 2 && grid.width() == 3 && grid[5] == 8);
    expect_throw<std::invalid_argument>([&] { grid.reset(-1, 2, 9); });
    expect_throw<std::length_error>([&] { grid.reset(INT_MAX, 2, 9); });
    CHECK(grid.height() == 2 && grid.width() == 3 && grid[5] == 8);
    grid.reset(3, 0, 9);
    CHECK(grid.empty() && grid.height() == 3 && grid.width() == 0);
    grid.reset(0, 5, 9);
    CHECK(grid.empty() && grid.height() == 0 && grid.width() == 5);

    ahc::Grid<ThrowOnCopy> throwing(2, 3, ThrowOnCopy(7));
    ThrowOnCopy::copies_until_throw = 2;
    expect_throw<std::runtime_error>([&] { throwing.reset(4, 3, ThrowOnCopy(9)); });
    ThrowOnCopy::copies_until_throw = -1;
    CHECK(throwing.height() == 2 && throwing.width() == 3 && throwing.size() == 6);
    for (const auto& value : throwing) CHECK(value.value == 7);
    throwing.reset(1, 1, ThrowOnCopy(4));
    CHECK(throwing[0].value == 4);
    ahc::Grid<ThrowOnCopy> assign_target(2, 3, ThrowOnCopy(7));
    ThrowOnCopy::copies_until_throw = 0;
    expect_throw<std::runtime_error>([&] { assign_target = throwing; });
    ThrowOnCopy::copies_until_throw = -1;
    CHECK(assign_target.height() == 2 && assign_target.width() == 3 && assign_target.size() == 6);
    for (const auto& value : assign_target) CHECK(value.value == 7);

    const std::vector<std::string> rows = {".#S", "G.."};
    auto chars = ahc::from_strings(rows);
    CHECK(chars.height() == 2 && chars.width() == 3 && chars(0, 2) == 'S');
    CHECK(ahc::to_strings(chars) == rows);
    CHECK(ahc::to_strings(ahc::from_strings({})).empty());
    CHECK(ahc::to_strings(ahc::Grid<char>(0, INT_MAX)).empty());
    const std::vector<std::string> blank_rows = {"", "", ""};
    const auto blank = ahc::from_strings(blank_rows);
    CHECK(blank.height() == 3 && blank.width() == 0 && ahc::to_strings(blank) == blank_rows);
    expect_throw<std::invalid_argument>([] { (void)ahc::from_strings({"ab", "a"}); });
    expect_throw<std::invalid_argument>([] { (void)ahc::from_strings({"", "a"}); });
    const std::vector<std::string> binary = {std::string("a\0b", 3)};
    CHECK(ahc::to_strings(ahc::from_strings(binary)) == binary);
}
} // 無名名前空間

int main() {
    test_coordinates_and_directions();
    test_shapes_and_neighbors();
    test_wrap_and_rays();
    test_storage_and_strings();
    std::cout << "grid_test: " << checks << " checks passed\n";
}
