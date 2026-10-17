#include "grid_path.hpp"
#include "search_noise.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "grid_path_test.cpp:" << line << ": " << expression << '\n';
        std::exit(1);
    }
}

// NDEBUG の有無によらず検証を実行する。
#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)

template <class Exception, class Function>
void expect_throw(Function&& function) {
    bool thrown = false;
    try {
        function();
    } catch (const Exception&) {
        thrown = true;
    }
    CHECK(thrown);
}

using Cost = std::int64_t;
constexpr Cost infinity = 1000000000;
using Matrix = std::vector<std::vector<Cost>>;

bool adjacent(int from, int to, int width) {
    return std::abs(from / width - to / width) + std::abs(from % width - to % width) == 1;
}

// 格子の近傍列挙や探索コアに依存しない、隣接行列からの参照計算。
template <class T>
std::vector<std::vector<T>> floyd(std::vector<std::vector<T>> distances) {
    const auto n = distances.size();
    for (std::size_t i = 0; i < n; ++i) distances[i][i] = T(0);
    for (std::size_t k = 0; k < n; ++k) {
        for (std::size_t from = 0; from < n; ++from) {
            for (std::size_t to = 0; to < n; ++to) {
                distances[from][to] = std::min(distances[from][to],
                                               distances[from][k] + distances[k][to]);
            }
        }
    }
    return distances;
}

void verify_full_result(const ahc::GridSearch<Cost>& search, const Matrix& edge,
                        const Matrix& reference, const std::vector<ahc::SearchStart<Cost>>& starts,
                        Cost limit = infinity) {
    CHECK(search.ready());
    CHECK(search.exhausted());
    int reached = 0;
    for (int goal = 0; goal < search.shape().size(); ++goal) {
        Cost expected = infinity;
        for (const auto& start : starts) {
            expected = std::min(expected, start.cost + reference[start.vertex][goal]);
        }
        const auto cell = search.shape().coord(goal);
        CHECK(search.distance(cell) == search.distance(goal));
        CHECK(search.parent(cell) == search.parent(goal));
        CHECK(search.root(cell) == search.root(goal));
        CHECK(search.settled(cell) == search.settled(goal));
        CHECK(search.reached(cell) == search.reached(goal));
        CHECK(search.path_to(cell) == search.path_to(goal));
        CHECK(search.cell_path_to(cell) == search.cell_path_to(goal));
        CHECK(search.directions_to(cell) == search.directions_to(goal));
        if (expected >= infinity || expected > limit) {
            CHECK(!search.reached(goal));
            CHECK(search.distance(goal) == -1);
            CHECK(search.parent(goal) == -1);
            CHECK(search.root(goal) == -1);
            CHECK(search.path_to(goal).empty());
            CHECK(search.cell_path_to(goal).empty());
            CHECK(search.directions_to(goal).empty());
            continue;
        }
        ++reached;
        CHECK(search.reached(goal));
        CHECK(search.distance(goal) == expected);
        const auto path = search.path_to(goal);
        const auto cells = search.cell_path_to(goal);
        const auto directions = search.directions_to(goal);
        CHECK(!path.empty());
        CHECK(path.size() <= static_cast<std::size_t>(search.shape().size()));
        CHECK(path.front() == search.root(goal));
        CHECK(path.back() == goal);
        CHECK(search.parent(path.front()) == -1);
        CHECK(cells.size() == path.size());
        CHECK(directions.size() + 1 == path.size());
        Cost cost = infinity;
        for (const auto& start : starts) {
            if (start.vertex == path.front()) cost = std::min(cost, start.cost);
        }
        CHECK(cost < infinity);
        for (std::size_t i = 0; i < path.size(); ++i) {
            CHECK(cells[i] == search.shape().coord(path[i]));
            if (i == 0) continue;
            CHECK(adjacent(path[i - 1], path[i], search.shape().width()));
            CHECK(edge[path[i - 1]][path[i]] < infinity);
            CHECK(search.parent(path[i]) == path[i - 1]);
            cost += edge[path[i - 1]][path[i]];
            CHECK(search.distance(path[i]) == cost);
            const int dr = cells[i].row - cells[i - 1].row;
            const int dc = cells[i].col - cells[i - 1].col;
            const char expected_direction = dr == -1 ? 'U' : dc == 1 ? 'R' : dr == 1 ? 'D' : 'L';
            CHECK(directions[i - 1] == expected_direction);
        }
        CHECK(cost == expected);
    }
    CHECK(search.settled_count() == reached);
}

void test_moves() {
    auto moves = ahc::GridMoves4::from_strings({"...", ".#.", "..."});
    CHECK(moves.shape().height() == 3);
    CHECK(moves.shape().width() == 3);
    CHECK(moves.blocked(4));
    CHECK(moves.blocked(ahc::Cell{1, 1}));
    CHECK(!moves(1, 4));
    CHECK(!moves(4, 1));
    CHECK(moves(0, 1));
    CHECK(!moves(0, 0));
    CHECK(!moves(0, 4));
    CHECK(!moves(2, 3));
    moves.set_blocked(ahc::Cell{1, 1}, false);
    CHECK(moves(1, 4));
    moves.set_blocked(4);
    CHECK(!moves(4, 5));
    moves.set_wall(ahc::Cell{0, 0}, ahc::Dir4::Right);
    CHECK(!moves(0, 1));
    CHECK(!moves(1, 0));
    moves.set_directed_wall(0, ahc::Dir4::Right, false);
    CHECK(moves(0, 1));
    CHECK(!moves(1, 0));
    moves.set_wall(0, ahc::Dir4::Right, false);
    CHECK(moves(1, 0));
    moves.set_directed_wall(ahc::Cell{0, 0}, ahc::Dir4::Down);
    CHECK(!moves(0, 3));
    CHECK(moves(3, 0));
    moves.set_directed_wall(0, ahc::Dir4::Down, false);
    CHECK(moves(0, 3));

    // 無効な設定が、既存の通行条件を部分的に変更しないことを調べる。
    const auto saved = moves;
    expect_throw<std::out_of_range>([&] { moves.set_wall(0, ahc::Dir4::Up); });
    expect_throw<std::out_of_range>([&] { moves.set_directed_wall(0, ahc::Dir4::Left); });
    expect_throw<std::invalid_argument>([&] { moves.set_wall(0, static_cast<ahc::Dir4>(4)); });
    expect_throw<std::out_of_range>([&] { moves.set_blocked(9); });
    expect_throw<std::out_of_range>([&] { (void)moves.blocked(-1); });
    expect_throw<std::out_of_range>([&] { (void)moves(0, 9); });
    for (int a = 0; a < 9; ++a) {
        for (int b = 0; b < 9; ++b) CHECK(moves(a, b) == saved(a, b));
    }
    auto copied = moves;
    copied.set_blocked(0);
    CHECK(!moves.blocked(0));
    auto moved = std::move(copied);
    CHECK(moved.blocked(0));
    CHECK(copied.shape().empty());
    copied = saved;
    CHECK(copied(0, 1));
    ahc::GridMoves4 empty;
    swap(empty, copied);
    CHECK(empty.shape().size() == 9);
    CHECK(copied.shape().empty());
    auto custom = ahc::GridMoves4::from_strings({"x."}, 'x');
    CHECK(custom.blocked(0));
    CHECK(!custom.blocked(1));
    expect_throw<std::invalid_argument>([] {
        (void)ahc::GridMoves4::from_strings({"..", "."});
    });
}

void test_moves_geometry() {
    std::mt19937 random(0x4d4f5645u);
    constexpr int dr[] = {-1, 0, 1, 0};
    constexpr int dc[] = {0, 1, 0, -1};
    for (int height = 0; height <= 4; ++height) {
        for (int width = 0; width <= 4; ++width) {
            const int n = height * width;
            ahc::GridMoves4 moves(ahc::GridShape(height, width));
            std::vector<bool> blocked(n, false);
            std::vector<std::vector<bool>> walls(n, std::vector<bool>(n, false));
            for (int trial = 0; trial < 64 && n != 0; ++trial) {
                const int from = static_cast<int>(random() % static_cast<unsigned>(n));
                const int operation = static_cast<int>(random() % 3);
                const bool present = random() % 2 != 0;
                if (operation == 0) {
                    moves.set_blocked(from, present);
                    blocked[from] = present;
                } else {
                    const int direction = static_cast<int>(random() % 4);
                    const int row = from / width + dr[direction];
                    const int col = from % width + dc[direction];
                    const auto apply = [&] {
                        const auto dir = static_cast<ahc::Dir4>(direction);
                        if (operation == 1) moves.set_directed_wall(from, dir, present);
                        else moves.set_wall(from, dir, present);
                    };
                    if (row < 0 || height <= row || col < 0 || width <= col) {
                        expect_throw<std::out_of_range>(apply);
                    } else {
                        apply();
                        const int to = row * width + col;
                        walls[from][to] = present;
                        if (operation == 2) walls[to][from] = present;
                    }
                }
                // 座標のマンハッタン距離で独立に照合する。幅1・2と行またぎも含む。
                for (int a = 0; a < n; ++a) {
                    for (int b = 0; b < n; ++b) {
                        const bool expected = adjacent(a, b, width)
                            && !blocked[a] && !blocked[b] && !walls[a][b];
                        CHECK(moves(a, b) == expected);
                    }
                }
            }
            // 空盤面や遮断済みセルでも、無効IDを通行不可として黙って受理しない。
            for (int invalid : {-1, n, std::numeric_limits<int>::min(),
                                std::numeric_limits<int>::max()}) {
                expect_throw<std::out_of_range>([&] { (void)moves(invalid, 0); });
                expect_throw<std::out_of_range>([&] { (void)moves(0, invalid); });
            }
            ahc::GridMoves4 copied(ahc::GridShape(3, 2));
            copied = moves;
            ahc::GridMoves4 moved(std::move(copied));
            CHECK(copied.shape().empty());
            CHECK(moved.shape().height() == height);
            CHECK(moved.shape().width() == width);
            for (int a = 0; a < n; ++a) {
                for (int b = 0; b < n; ++b) CHECK(moved(a, b) == moves(a, b));
            }
        }
    }
}

void test_random_wrappers() {
    std::mt19937 random(0x47504154u);
    for (int height = 1; height <= 4; ++height) {
        for (int width = 1; width <= 4; ++width) {
            const int n = height * width;
            ahc::GridSearch<Cost> search(height, width);
            for (int trial = 0; trial < 6; ++trial) {
                Matrix weighted(n, std::vector<Cost>(n, infinity));
                for (int from = 0; from < n; ++from) {
                    for (int to = 0; to < n; ++to) {
                        if (adjacent(from, to, width) && random() % 4 != 0) {
                            weighted[from][to] = static_cast<Cost>(random() % 9);
                        }
                    }
                }
                std::vector<int> sources;
                for (unsigned left = random() % 5; left != 0; --left) {
                    sources.push_back(static_cast<int>(random() % static_cast<unsigned>(n)));
                }
                std::vector<ahc::SearchStart<Cost>> starts;
                for (int source : sources) starts.push_back({source, 0});
                for (int algorithm = 0; algorithm < 3; ++algorithm) {
                    Matrix edge = weighted;
                    for (auto& row : edge) {
                        for (Cost& cost : row) {
                            if (cost != infinity) cost = algorithm == 0 ? 1 : algorithm == 1 ? cost % 2 : cost;
                        }
                    }
                    const auto reference = floyd(edge);
                    const auto can_step = [&](int from, int to) {
                        CHECK(adjacent(from, to, width));
                        return edge[from][to] < infinity;
                    };
                    const auto cost = [&](int from, int to) { return edge[from][to]; };
                    for (int configuration = 0; configuration < 3; ++configuration) {
                        ahc::SearchOptions<Cost> options;
                        if (configuration == 1) options.tie_seed = 24;
                        if (configuration == 2) options.max_distance = 2;
                        if (algorithm == 0) search.bfs(sources, can_step, options);
                        else if (algorithm == 1) search.zero_one_bfs(sources, can_step, cost, options);
                        else search.dijkstra(sources, can_step, cost, options);
                        verify_full_result(search, edge, reference, starts,
                                           options.max_distance.value_or(infinity));
                    }
                    const int goal = static_cast<int>(random() % static_cast<unsigned>(n));
                    if (algorithm == 0) search.bfs_to(sources, goal, can_step);
                    else if (algorithm == 1) search.zero_one_bfs_to(sources, goal, can_step, cost);
                    else search.dijkstra_to(sources, goal, can_step, cost);
                    Cost expected = infinity;
                    for (int source : sources) expected = std::min(expected, reference[source][goal]);
                    CHECK(search.distance(goal) == (expected < infinity ? expected : -1));
                    CHECK(search.reached(goal) == (expected < infinity));
                    if (expected == infinity) CHECK(search.exhausted());
                }
            }
        }
    }
}

void test_sources_and_paths() {
    ahc::GridSearch<Cost> search(3, 3);
    const std::vector<int> chain{6, 3, 0, 1, 2, 5, 4, 7, 8};
    Matrix edge(9, std::vector<Cost>(9, infinity));
    for (std::size_t i = 1; i < chain.size(); ++i) edge[chain[i - 1]][chain[i]] = 1;
    const auto can_step = [&](int from, int to) { return edge[from][to] < infinity; };
    const auto cost = [](int, int) { return 1; };
    search.bfs(ahc::Cell{2, 0}, can_step);
    CHECK(search.path_to(ahc::Cell{2, 2}) == chain);
    CHECK(search.directions_to(8) == "UURRDLDR");
    verify_full_result(search, edge, floyd(edge), {{6, 0}});

    const std::vector<ahc::Cell> cell_sources{{2, 0}, {1, 1}, {2, 0}};
    search.bfs(cell_sources, can_step);
    verify_full_result(search, edge, floyd(edge), {{6, 0}, {4, 0}, {6, 0}});
    search.zero_one_bfs(cell_sources, can_step, cost);
    verify_full_result(search, edge, floyd(edge), {{6, 0}, {4, 0}, {6, 0}});
    search.dijkstra(cell_sources, can_step, cost);
    verify_full_result(search, edge, floyd(edge), {{6, 0}, {4, 0}, {6, 0}});

    // 波括弧の始点列と、Cell の目標を組み合わせる公開窓口を全て通す。
    search.bfs_to({6, 4}, ahc::Cell{2, 2}, can_step);
    CHECK(search.distance(8) == 2);
    search.zero_one_bfs_to({6, 4}, ahc::Cell{2, 2}, can_step, cost);
    CHECK(search.distance(8) == 2);
    search.dijkstra_to({6, 4}, ahc::Cell{2, 2}, can_step, cost);
    CHECK(search.distance(8) == 2);
    search.bfs({6, 4}, can_step);
    search.zero_one_bfs({6, 4}, can_step, cost);
    search.dijkstra({6, 4}, can_step, cost);
    CHECK(search.distance(8) == 2);

    std::vector<ahc::SearchStart<Cost>> starts{{6, 10}, {4, 3}, {4, 8}};
    search.dijkstra_from(starts, can_step, cost);
    verify_full_result(search, edge, floyd(edge), starts);
    ahc::SearchOptions<Cost> options;
    options.max_distance = 4;
    search.dijkstra_from(starts, can_step, cost, options);
    verify_full_result(search, edge, floyd(edge), starts, 4);
    search.dijkstra_from({}, can_step, cost);
    CHECK(search.settled_count() == 0);
    search.bfs({}, can_step);
    CHECK(search.distance(8) == -1);
    search.zero_one_bfs({}, can_step, cost);
    CHECK(search.distance(8) == -1);
    search.dijkstra({}, can_step, cost);
    CHECK(search.distance(8) == -1);
}

void test_early_exit_and_limits() {
    ahc::GridSearch<Cost> search(1, 5);
    auto open = [](int, int) { return true; };
    auto unit = [](int, int) { return 1; };
    for (int algorithm = 0; algorithm < 3; ++algorithm) {
        if (algorithm == 0) search.bfs_to(0, 1, open);
        else if (algorithm == 1) search.zero_one_bfs_to(0, 1, open, unit);
        else search.dijkstra_to(0, 1, open, unit);
        CHECK(search.ready());
        CHECK(!search.exhausted());
        CHECK(search.distance(1) == 1);
        CHECK(!search.settled(4));
        CHECK(!search.reached(4));
        expect_throw<std::logic_error>([&] { (void)search.distance(4); });
        expect_throw<std::logic_error>([&] { (void)search.root(4); });
        expect_throw<std::logic_error>([&] { (void)search.parent(4); });
        expect_throw<std::logic_error>([&] { (void)search.path_to(4); });
        expect_throw<std::logic_error>([&] { (void)search.cell_path_to(4); });
        expect_throw<std::logic_error>([&] { (void)search.directions_to(4); });

        ahc::SearchOptions<Cost> options;
        options.max_distance = 2;
        options.goal = 4;
        if (algorithm == 0) search.bfs(0, open, options);
        else if (algorithm == 1) search.zero_one_bfs(0, open, unit, options);
        else search.dijkstra(0, open, unit, options);
        CHECK(search.exhausted());
        CHECK(search.settled_count() == 3);
        CHECK(search.distance(2) == 2);
        CHECK(search.distance(4) == -1);

        options.max_distance = 0;
        if (algorithm == 0) search.bfs(0, open, options);
        else if (algorithm == 1) search.zero_one_bfs(0, open, unit, options);
        else search.dijkstra(0, open, unit, options);
        CHECK(search.settled_count() == 1);
        CHECK(search.distance(0) == 0);
        CHECK(search.distance(1) == -1);
    }
    int calls = 0;
    search.dijkstra_to(2, 2, [&](int, int) { ++calls; return true; }, unit);
    CHECK(calls == 0);
    CHECK(search.path_to(2) == std::vector<int>{2});
    CHECK(search.directions_to(2).empty());

    // 0費用辺では距離上限0でも到達領域をすべて展開する。
    ahc::SearchOptions<Cost> zero_limit;
    zero_limit.max_distance = 0;
    search.zero_one_bfs(0, open, [](int, int) { return 0; }, zero_limit);
    CHECK(search.settled_count() == 5);
    CHECK(search.distance(4) == 0);
    CHECK(search.path_to(4).size() == 5);
}

void test_cost_helpers_and_reverse() {
    ahc::Grid<Cost> costs(ahc::GridShape(1, 4), 0);
    costs[0] = 7; costs[1] = 2; costs[2] = 9; costs[3] = 4;
    auto cost = ahc::enter_cost(costs);
    CHECK(cost(0, 1) == 2);
    CHECK(cost(1, 0) == 7);
    ahc::GridMoves4 moves(costs.shape());
    for (int from = 1; from < 4; ++from) moves.set_directed_wall(from, ahc::Dir4::Left);
    ahc::GridSearch<Cost> search(costs.shape());
    search.dijkstra(0, moves, cost);
    CHECK(search.distance(3) == 15);
    search.dijkstra(3, moves, cost);
    CHECK(search.distance(0) == -1);
    auto reverse_moves = ahc::reverse_edges(moves);
    auto reverse_cost = ahc::reverse_edges(cost);
    search.dijkstra(3, reverse_moves, reverse_cost);
    CHECK(search.distance(0) == 15);
    CHECK(search.directions_to(0) == "LLL");
    costs[3] = 1;
    search.dijkstra(3, reverse_moves, reverse_cost);
    CHECK(search.distance(0) == 12);

    // move専用の関数オブジェクトも、ラッパーが意図せず複製しない。
    auto move_only_cost = [value = std::make_unique<int>(2)](int, int) { return *value; };
    auto reversed_move_only = ahc::reverse_edges(std::move(move_only_cost));
    auto move_only_steps = [value = std::make_unique<int>(1)](int, int) { return *value != 0; };
    search.dijkstra(0, move_only_steps, reversed_move_only);
    CHECK(search.distance(3) == 6);
    search.bfs(0, move_only_steps);
    CHECK(search.distance(3) == 3);

    // 壁にある始点は登録されるが、そのセルから外へ移動できない。
    moves.set_blocked(0);
    search.bfs(0, moves);
    CHECK(search.distance(0) == 0);
    CHECK(search.distance(1) == -1);
}

void compare_grid_results(const ahc::GridSearch<Cost>& a, const ahc::GridSearch<Cost>& b) {
    CHECK(a.ready() == b.ready());
    CHECK(a.exhausted() == b.exhausted());
    CHECK(a.settled_count() == b.settled_count());
    for (int id = 0; id < a.shape().size(); ++id) {
        CHECK(a.settled(id) == b.settled(id));
        CHECK(a.reached(id) == b.reached(id));
        if (!a.exhausted() && !a.settled(id)) continue;
        CHECK(a.distance(id) == b.distance(id));
        CHECK(a.parent(id) == b.parent(id));
        CHECK(a.root(id) == b.root(id));
        CHECK(a.path_to(id) == b.path_to(id));
    }
}

void test_specialized_moves() {
    // 壁を直接渡す経路と、任意callbackとして渡す経路の展開順・経路を照合する。
    std::mt19937 random(0x53504543u);
    for (int height = 0; height <= 5; ++height) {
        for (int width = 0; width <= 5; ++width) {
            const ahc::GridShape shape(height, width);
            ahc::GridMoves4 moves(shape);
            for (int from = 0; from < shape.size(); ++from) {
                moves.set_blocked(from, random() % 4 == 0);
                for (const auto direction : {ahc::Dir4::Up, ahc::Dir4::Right,
                                             ahc::Dir4::Down, ahc::Dir4::Left}) {
                    if (shape.step(from, direction) && random() % 5 == 0) {
                        moves.set_directed_wall(from, direction);
                    }
                }
            }
            const auto opaque_moves = [&](int from, int to) { return moves(from, to); };
            const std::vector<int> starts = shape.empty() ? std::vector<int>{} :
                std::vector<int>{0, shape.size() - 1, 0};
            ahc::GridSearch<Cost> direct(shape), wrapped(shape);
            for (int configuration = 0; configuration < 4; ++configuration) {
                ahc::SearchOptions<Cost> options;
                if (configuration == 1) options.tie_seed = 1984;
                if (configuration == 2) options.max_distance = 2;
                if (configuration == 3 && !shape.empty()) options.goal = shape.size() / 2;
                direct.bfs(starts, moves, options);
                wrapped.bfs(starts, opaque_moves, options);
                compare_grid_results(direct, wrapped);
                for (int algorithm = 1; algorithm <= 3; ++algorithm) {
                    std::vector<std::pair<int, int>> direct_calls, wrapped_calls;
                    auto direct_cost = [&](int from, int to) {
                        direct_calls.emplace_back(from, to);
                        return (from * 7 + to * 3) % (algorithm == 1 ? 2 : 7);
                    };
                    auto wrapped_cost = [&](int from, int to) {
                        wrapped_calls.emplace_back(from, to);
                        return (from * 7 + to * 3) % (algorithm == 1 ? 2 : 7);
                    };
                    if (algorithm == 1) {
                        direct.zero_one_bfs(starts, moves, direct_cost, options);
                        wrapped.zero_one_bfs(starts, opaque_moves, wrapped_cost, options);
                    } else if (algorithm == 2) {
                        direct.dijkstra(starts, moves, direct_cost, options);
                        wrapped.dijkstra(starts, opaque_moves, wrapped_cost, options);
                    } else {
                        std::vector<ahc::SearchStart<Cost>> weighted;
                        for (int start : starts) weighted.push_back({start, start % 3});
                        direct.dijkstra_from(weighted, moves, direct_cost, options);
                        wrapped.dijkstra_from(weighted, opaque_moves, wrapped_cost, options);
                    }
                    CHECK(direct_calls == wrapped_calls);
                    compare_grid_results(direct, wrapped);
                }
            }
        }
    }

    // 形状の異なる通行条件は以前と同じID判定を使い、開始時に一律拒否しない。
    ahc::GridSearch<Cost> direct(2, 3), wrapped(2, 3);
    ahc::GridMoves4 other_shape(ahc::GridShape(3, 2));
    other_shape.set_directed_wall(0, ahc::Dir4::Down);
    direct.bfs(0, other_shape);
    wrapped.bfs(0, [&](int from, int to) { return other_shape(from, to); });
    compare_grid_results(direct, wrapped);
    ahc::GridMoves4 smaller(ahc::GridShape(1, 2));
    expect_throw<std::out_of_range>([&] { direct.bfs(0, smaller); });
    CHECK(!direct.ready());
    direct.bfs_to(5, 5, smaller);
    CHECK(direct.distance(5) == 0 && direct.settled_count() == 1);
    direct.bfs(std::vector<int>{}, smaller);
    CHECK(direct.exhausted() && direct.settled_count() == 0);

    // 派生型で通行判定を変更した場合、そのcallbackを迂回しない。
    struct CustomMoves : ahc::GridMoves4 {
        using ahc::GridMoves4::GridMoves4;
        int calls = 0;
        bool operator()(int, int) { ++calls; return false; }
    } custom(ahc::GridShape(2, 3));
    direct.bfs(0, custom);
    CHECK(custom.calls == 2);
    CHECK(direct.settled_count() == 1);
}

void test_noise_and_ties() {
    constexpr int height = 4, width = 5, n = height * width;
    ahc::GridSearch<double> search(height, width);
    const auto moves = ahc::GridMoves4::from_strings({".....", ".##..", "...#.", "....."});
    const auto base = [](int from, int to) { return 0.5 + static_cast<double>((from * 3 + to) % 4); };
    auto noisy = ahc::with_edge_noise(base, 0.9, 834);
    const double inf = 1e100;
    std::vector<std::vector<double>> edge(n, std::vector<double>(n, inf));
    for (int from = 0; from < n; ++from) {
        for (int to = 0; to < n; ++to) {
            if (adjacent(from, to, width) && moves(from, to)) edge[from][to] = noisy(from, to);
        }
    }
    const auto reference = floyd(edge);
    search.dijkstra(0, moves, noisy);
    for (int goal = 0; goal < n; ++goal) {
        if (reference[0][goal] >= inf) {
            CHECK(search.distance(goal) == -1.0);
            continue;
        }
        CHECK(std::abs(search.distance(goal) - reference[0][goal]) < 1e-10);
        double sum = 0;
        const auto path = search.path_to(goal);
        for (std::size_t i = 1; i < path.size(); ++i) sum += edge[path[i - 1]][path[i]];
        CHECK(std::abs(sum - search.distance(goal)) < 1e-10);
    }
    const auto saved_path = search.path_to(n - 1);
    const auto saved_distance = search.distance(n - 1);
    for (int from = n - 1; from >= 0; --from) {
        for (int to = n - 1; to >= 0; --to) (void)noisy(from, to);
    }
    search.dijkstra_to(0, n - 1, moves, noisy);
    CHECK(search.path_to(n - 1) == saved_path);
    CHECK(search.distance(n - 1) == saved_distance);

    ahc::GridSearch<Cost> tied(5, 5);
    auto open = [](int, int) { return true; };
    auto unit = [](int, int) { return 1; };
    for (int algorithm = 0; algorithm < 3; ++algorithm) {
        std::vector<std::vector<int>> paths;
        for (std::uint64_t seed = 0; seed < 16; ++seed) {
            ahc::SearchOptions<Cost> options;
            options.tie_seed = seed;
            const auto run = [&] {
                if (algorithm == 0) tied.bfs(0, open, options);
                else if (algorithm == 1) tied.zero_one_bfs(0, open, unit, options);
                else tied.dijkstra(0, open, unit, options);
            };
            run();
            CHECK(tied.distance(24) == 8);
            const auto path = tied.path_to(24);
            run();
            CHECK(tied.path_to(24) == path);
            paths.push_back(path);
        }
        std::sort(paths.begin(), paths.end());
        CHECK(std::unique(paths.begin(), paths.end()) - paths.begin() > 1);
    }
}

void test_lifetime_and_failures() {
    ahc::GridSearch<Cost> search(1, 4);
    auto open = [](int, int) { return true; };
    auto unit = [](int, int) { return 1; };
    CHECK(!search.ready());
    expect_throw<std::logic_error>([&] { (void)search.distance(0); });
    search.bfs(0, open);
    const auto saved_path = search.path_to(3);
    auto copy = search;
    copy.bfs(3, open);
    CHECK(copy.distance(3) == 0);
    CHECK(search.distance(3) == 3);
    auto moved = std::move(copy);
    CHECK(moved.distance(0) == 3);
    CHECK(copy.shape().empty());
    CHECK(!copy.ready());
    copy.reset(ahc::GridShape(2, 2));
    copy.bfs(0, open);
    CHECK(copy.distance(3) == 2);
    copy = search;
    CHECK(copy.distance(3) == 3);
    copy = copy;
    CHECK(copy.distance(3) == 3);
    moved = std::move(copy);
    CHECK(moved.distance(3) == 3);
    CHECK(copy.shape().empty());
    swap(copy, moved);
    CHECK(copy.distance(3) == 3);
    CHECK(!moved.ready());
    CHECK(saved_path == search.path_to(3));

    // 開始前に検出する不正値は前回の結果を保持する。
    expect_throw<std::out_of_range>([&] { search.bfs(4, open); });
    expect_throw<std::out_of_range>([&] { search.bfs(ahc::Cell{1, 0}, open); });
    expect_throw<std::out_of_range>([&] {
        search.bfs(std::vector<ahc::Cell>{{0, 0}, {0, 4}}, open);
    });
    expect_throw<std::out_of_range>([&] { search.bfs_to(0, ahc::Cell{0, 4}, open); });
    ahc::SearchOptions<Cost> bad_options;
    bad_options.goal = 4;
    expect_throw<std::out_of_range>([&] { search.dijkstra(0, open, unit, bad_options); });
    bad_options.goal.reset();
    bad_options.max_distance = -1;
    expect_throw<std::invalid_argument>([&] { search.bfs(0, open, bad_options); });
    expect_throw<std::invalid_argument>([&] { search.dijkstra_from({{0, -1}}, open, unit); });
    CHECK(search.ready());
    CHECK(search.path_to(3) == saved_path);
    expect_throw<std::out_of_range>([&] { (void)search.distance(4); });
    expect_throw<std::out_of_range>([&] { (void)search.cell_path_to(ahc::Cell{2, 0}); });

    // コールバック失敗・辺費用の不正値は部分結果を利用不能にする。
    expect_throw<std::runtime_error>([&] {
        search.bfs(0, [](int, int) -> bool { throw std::runtime_error("test failure"); });
    });
    CHECK(!search.ready());
    expect_throw<std::logic_error>([&] { (void)search.path_to(0); });
    search.bfs(0, open);
    expect_throw<std::invalid_argument>([&] {
        search.zero_one_bfs(0, open, [](int, int) { return 2; });
    });
    CHECK(!search.ready());
    search.bfs(0, open);
    expect_throw<std::invalid_argument>([&] {
        search.dijkstra(0, open, [](int, int) { return -1; });
    });
    CHECK(!search.ready());
    search.bfs(0, open);
    expect_throw<std::invalid_argument>([&] {
        search.dijkstra(0, open, [](int, int) { return 0.5; });
    });
    CHECK(!search.ready());
    search.bfs(0, open);
    expect_throw<std::overflow_error>([&] {
        search.dijkstra(0, [](int from, int to) { return to == from + 1; },
                        [](int, int) { return std::numeric_limits<Cost>::max(); });
    });
    CHECK(!search.ready());
    search.dijkstra(0, open, unit);
    CHECK(search.distance(3) == 3);

    ahc::GridSearch<double> real(1, 2);
    expect_throw<std::invalid_argument>([&] {
        real.dijkstra(0, open, [](int, int) { return std::numeric_limits<double>::infinity(); });
    });
    CHECK(!real.ready());
    real.dijkstra(0, open, [](int, int) { return 0.25; });
    CHECK(real.distance(1) == 0.25);
    search.reset(ahc::GridShape{});
    CHECK(!search.ready());
    search.bfs(std::vector<int>{}, open);
    CHECK(search.ready());
    CHECK(search.exhausted());
    CHECK(search.settled_count() == 0);
    expect_throw<std::out_of_range>([&] { search.bfs(0, open); });
    CHECK(search.ready());
}

}  // 名前空間

int main() {
    test_moves();
    test_moves_geometry();
    test_random_wrappers();
    test_sources_and_paths();
    test_early_exit_and_limits();
    test_cost_helpers_and_reverse();
    test_specialized_moves();
    test_noise_and_ties();
    test_lifetime_and_failures();
    std::cout << "grid_path_test: OK\n";
}
