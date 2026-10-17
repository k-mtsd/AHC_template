#include "grid_path.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "grid_unified_test.cpp:" << line << ": " << expression << '\n';
        std::exit(1);
    }
}
#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)

template <class Exception, class Action>
void expect_throw(Action&& action) {
    bool caught = false;
    try { action(); } catch (const Exception&) { caught = true; }
    CHECK(caught);
}

using Algorithm = ahc::SearchAlgorithm;
using Matrix = std::vector<std::vector<double>>;
constexpr double infinity = 1000000.0;

// 近傍列挙も探索器も使わず、隣接行列から全点対の参照値を求める。
Matrix floyd(Matrix distances) {
    const int n = static_cast<int>(distances.size());
    for (int i = 0; i < n; ++i) distances[i][i] = 0;
    for (int k = 0; k < n; ++k) {
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                distances[i][j] = std::min(distances[i][j], distances[i][k] + distances[k][j]);
            }
        }
    }
    return distances;
}

template <class Cost>
void verify(const ahc::GridSearch<Cost>& search, const Matrix& edge,
            const std::vector<int>& starts, double limit = infinity) {
    const Matrix reference = floyd(edge);
    CHECK(search.ready());
    for (int goal = 0; goal < search.shape().size(); ++goal) {
        double expected = infinity;
        for (int start : starts) expected = std::min(expected, reference[start][goal]);
        if (!search.settled(goal)) {
            if (search.exhausted()) {
                CHECK(expected >= infinity || expected > limit);
                CHECK(search.distance(goal) == Cost(-1));
            } else {
                expect_throw<std::logic_error>([&] { (void)search.distance(goal); });
            }
            continue;
        }
        CHECK(expected < infinity && expected <= limit);
        CHECK(std::abs(static_cast<double>(search.distance(goal)) - expected) < 1e-10);
        const auto path = search.path_to(goal);
        CHECK(!path.empty() && path.back() == goal);
        CHECK(path.size() <= static_cast<std::size_t>(search.shape().size()));
        CHECK(std::find(starts.begin(), starts.end(), path.front()) != starts.end());
        double cost = 0;
        for (std::size_t i = 1; i < path.size(); ++i) {
            CHECK(edge[path[i - 1]][path[i]] < infinity);
            cost += edge[path[i - 1]][path[i]];
        }
        CHECK(std::abs(cost - expected) < 1e-10);
    }
}

void test_dispatch_reference() {
    std::mt19937 random(0x554e4946u);
    ahc::GridSearch<> search(3, 3);
    for (int trial = 0; trial < 30; ++trial) {
        Matrix raw(9, std::vector<double>(9, infinity));
        for (int from = 0; from < 9; ++from) {
            for (int to = 0; to < 9; ++to) {
                if (std::abs(from / 3 - to / 3) + std::abs(from % 3 - to % 3) == 1 &&
                    random() % 4 != 0) raw[from][to] = random() % 8;
            }
        }
        const std::vector<int> starts = trial % 4 == 0 ? std::vector<int>{} :
            std::vector<int>{static_cast<int>(random() % 9), static_cast<int>(random() % 9)};
        for (Algorithm algorithm : {Algorithm::Bfs, Algorithm::ZeroOneBfs, Algorithm::Dijkstra}) {
            Matrix edge = raw;
            for (auto& row : edge) {
                for (double& cost : row) {
                    if (cost == infinity) continue;
                    if (algorithm == Algorithm::Bfs) cost = 1;
                    if (algorithm == Algorithm::ZeroOneBfs) cost = static_cast<int>(cost) % 2;
                }
            }
            auto can_step = [&](int from, int to) { return edge[from][to] < infinity; };
            auto edge_cost = [&](int from, int to) { return edge[from][to]; };
            for (int configuration = 0; configuration < 3; ++configuration) {
                ahc::GridSearch<>::RunOptions options;
                options.algorithm = algorithm;
                if (configuration == 1) options.tie_seed = 42;
                if (configuration == 2) options.max_distance = 2;
                search.run(starts, can_step, options, edge_cost);
                CHECK(search.exhausted());
                verify(search, edge, starts, options.max_distance.value_or(1000000));
            }
            ahc::GridSearchOptions<> options;
            options.algorithm = algorithm;
            const int goal = static_cast<int>(random() % 9);
            search.run_to(starts, goal, can_step, options, edge_cost);
            verify(search, edge, starts);
            const Matrix reference = floyd(edge);
            bool reachable = false;
            for (int start : starts) reachable |= reference[start][goal] < infinity;
            CHECK(search.reached(goal) == reachable);
            CHECK(search.exhausted() != reachable);
        }
    }
}

void test_sources_and_defaults() {
    const auto moves = ahc::GridMoves4::from_strings({"....", "...."});
    ahc::GridSearch<> search(moves.shape());
    search.run(ahc::Cell{0, 0}, moves);
    CHECK(search.distance(ahc::Cell{1, 3}) == 4);
    search.run({0, 7}, moves);
    CHECK(search.distance(3) == 1);
    search.run(std::vector<ahc::Cell>{{0, 0}, {1, 3}}, moves);
    CHECK(search.distance(3) == 1);
    search.run_to({0, 7}, ahc::Cell{0, 3}, moves);
    CHECK(search.distance(3) == 1 && !search.exhausted());
    search.run_to(ahc::Cell{0, 0}, ahc::Cell{0, 0}, moves);
    CHECK(search.settled_count() == 1);
    CHECK(search.distance(0) == 0);

    for (Algorithm algorithm : {Algorithm::Bfs, Algorithm::ZeroOneBfs, Algorithm::Dijkstra}) {
        ahc::GridSearchOptions<> options;
        options.algorithm = algorithm;
        search.run(0, moves, options);
        CHECK(search.distance(7) == 4);
        options.goal = 7;
        search.run_to(0, 1, moves, options);
        CHECK(search.distance(1) == 1);
        CHECK(!search.settled(7));
    }

    // 一時的な、コピー不能のコールバックも受け取れる。
    ahc::GridSearchOptions<> options;
    options.algorithm = Algorithm::Dijkstra;
    search.run(0, [guard = std::make_unique<int>(1)](int, int) { return *guard != 0; },
               options, [weight = std::make_unique<int>(2)](int, int) { return *weight; });
    CHECK(search.distance(7) == 8);
}

void test_invalid_configuration_and_callbacks() {
    ahc::GridSearch<> search(1, 3);
    int calls = 0;
    auto moves = [&](int, int) { ++calls; return true; };
    search.run(0, moves);
    const auto original_path = search.path_to(2);
    auto unchanged = [&] {
        CHECK(search.ready() && search.exhausted());
        CHECK(search.distance(2) == 2 && search.path_to(2) == original_path);
        CHECK(calls == 0);
    };
    calls = 0;
    ahc::GridSearchOptions<> options;
    options.algorithm = static_cast<Algorithm>(999);
    expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
    unchanged();
    options = {};
    options.noise = ahc::NoiseOptions{0.0, 1, false};
    expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
    unchanged();
    options.algorithm = Algorithm::Dijkstra;
    expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
    unchanged();
    options = {};
    options.goal = 3;
    expect_throw<std::out_of_range>([&] { search.run(0, moves, options); });
    unchanged();
    options = {};
    options.max_distance = -1;
    expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
    unchanged();
    expect_throw<std::out_of_range>([&] { search.run(ahc::Cell{1, 0}, moves); });
    unchanged();

    for (Algorithm algorithm : {Algorithm::Bfs, Algorithm::ZeroOneBfs, Algorithm::Dijkstra}) {
        options = {};
        options.algorithm = algorithm;
        expect_throw<std::runtime_error>([&] {
            search.run(0, [](int, int) -> bool { throw std::runtime_error("move"); }, options);
        });
        CHECK(!search.ready());
        search.run(0, moves, options);
        expect_throw<std::runtime_error>([&] {
            search.run(0, moves, options, [](int, int) -> int { throw std::runtime_error("cost"); });
        });
        CHECK(!search.ready());
        const int invalid_cost = algorithm == Algorithm::Dijkstra ? -1 : 2;
        expect_throw<std::invalid_argument>([&] {
            search.run(0, moves, options, [&](int, int) { return invalid_cost; });
        });
        CHECK(!search.ready());
        search.run(0, moves, options);
        CHECK(search.distance(2) == 2);
    }

    // BFSは渡された費用を無視せず、型変換で1へ丸まる実数も拒否する。
    ahc::GridSearch<float> fractional(1, 2);
    for (double value : {0.0, 1.0000000001, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        expect_throw<std::invalid_argument>([&] {
            fractional.run(0, moves, {}, [&](int, int) { return value; });
        });
        CHECK(!fractional.ready());
    }

    // GridMoves4の専用展開でも、確定済みの行先に対する費用検査を省かない。
    ahc::GridMoves4 owned_moves(ahc::GridShape(1, 2));
    expect_throw<std::invalid_argument>([&] {
        fractional.run(0, owned_moves, {}, [](int from, int) { return from == 0 ? 1 : 2; });
    });
    CHECK(!fractional.ready());
    owned_moves.set_blocked(1);
    int cost_calls = 0;
    fractional.run(0, owned_moves, {}, [&](int, int) { ++cost_calls; return 2; });
    CHECK(cost_calls == 0 && fractional.distance(1) == -1);
}

void test_owned_moves_dispatch() {
    ahc::GridMoves4 moves = ahc::GridMoves4::from_strings({".....", ".#.#.", "....."});
    moves.set_directed_wall(2, ahc::Dir4::Down);
    moves.set_wall(5, ahc::Dir4::Down);
    ahc::GridSearch<> direct(moves.shape()), wrapped(moves.shape()), named(moves.shape());
    auto compare = [](const auto& a, const auto& b) {
        CHECK(a.exhausted() == b.exhausted());
        CHECK(a.settled_count() == b.settled_count());
        for (int id = 0; id < a.shape().size(); ++id) {
            CHECK(a.settled(id) == b.settled(id));
            if (!a.exhausted() && !a.settled(id)) continue;
            CHECK(a.distance(id) == b.distance(id));
            CHECK(a.parent(id) == b.parent(id));
            CHECK(a.root(id) == b.root(id));
            CHECK(a.path_to(id) == b.path_to(id));
        }
    };
    for (int configuration = 0; configuration < 4; ++configuration) {
        ahc::GridSearchOptions<> options;
        if (configuration == 1) options.tie_seed = 813;
        if (configuration == 2) options.max_distance = 2;
        if (configuration == 3) options.goal = 7;
        direct.run({0, 14}, moves, options);
        wrapped.run({0, 14}, [&](int from, int to) { return moves(from, to); }, options);
        ahc::SearchOptions<> named_options;
        named_options.goal = options.goal;
        named_options.max_distance = options.max_distance;
        named_options.tie_seed = options.tie_seed;
        named.bfs({0, 14}, moves, named_options);
        compare(direct, wrapped);
        compare(direct, named);

        for (Algorithm algorithm : {Algorithm::Bfs, Algorithm::ZeroOneBfs, Algorithm::Dijkstra}) {
            options.algorithm = algorithm;
            std::vector<std::pair<int, int>> direct_calls, wrapped_calls;
            auto cost = [&](int from, int to) {
                return algorithm == Algorithm::Bfs ? 1 :
                    (from + to * 3) % (algorithm == Algorithm::ZeroOneBfs ? 2 : 9);
            };
            direct.run({0, 14}, moves, options, [&](int from, int to) {
                direct_calls.emplace_back(from, to);
                return cost(from, to);
            });
            wrapped.run({0, 14}, [&](int from, int to) { return moves(from, to); },
                        options, [&](int from, int to) {
                wrapped_calls.emplace_back(from, to);
                return cost(from, to);
            });
            CHECK(direct_calls == wrapped_calls);
            compare(direct, wrapped);
        }
    }
}

void test_noise_and_ties() {
    ahc::GridSearch<double> search(3, 3);
    auto moves = [](int, int) { return true; };
    ahc::GridSearchOptions<double> options;
    search.run(0, moves);
    for (Algorithm algorithm : {Algorithm::Bfs, Algorithm::ZeroOneBfs}) {
        options.algorithm = algorithm;
        options.noise = ahc::NoiseOptions{0.2, 42, false};
        expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
        CHECK(search.ready() && search.distance(8) == 4);
    }
    options.algorithm = Algorithm::Dijkstra;
    for (double amplitude : {-1.0, std::numeric_limits<double>::infinity(),
                             std::numeric_limits<double>::quiet_NaN()}) {
        options.noise = ahc::NoiseOptions{amplitude, 42, false};
        expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
        CHECK(search.ready() && search.distance(8) == 4);
    }
    options.noise.reset();
    options.max_distance = std::numeric_limits<double>::quiet_NaN();
    expect_throw<std::invalid_argument>([&] { search.run(0, moves, options); });
    CHECK(search.ready() && search.distance(8) == 4);
    options.max_distance.reset();

    for (bool symmetric : {false, true}) {
        options.noise = ahc::NoiseOptions{0.7, 42, symmetric};
        const ahc::EdgeNoise noise(0.7, 42, symmetric);
        Matrix edge(9, std::vector<double>(9, infinity));
        for (int from = 0; from < 9; ++from) {
            for (int to = 0; to < 9; ++to) {
                if (std::abs(from / 3 - to / 3) + std::abs(from % 3 - to % 3) == 1)
                    edge[from][to] = 1.0 + noise(from, to);
            }
        }
        search.run(0, moves, options);
        verify(search, edge, {0});
        const auto path = search.path_to(8);
        const double distance = search.distance(8);
        search.run_to(0, 8, moves, options);
        CHECK(search.path_to(8) == path && search.distance(8) == distance);
        options.noise->amplitude = 0;
        search.run(0, moves, options);
        CHECK(search.distance(8) == 4);
    }

    for (Algorithm algorithm : {Algorithm::Bfs, Algorithm::ZeroOneBfs, Algorithm::Dijkstra}) {
        options = {};
        options.algorithm = algorithm;
        options.tie_seed = 42;
        search.run(0, moves, options);
        const auto path = search.path_to(8);
        search.run(0, moves, options);
        CHECK(search.path_to(8) == path && search.distance(8) == 4);
        for (std::uint64_t seed = 0; seed < 10; ++seed) {
            options.tie_seed = seed;
            search.run(0, moves, options);
            CHECK(search.distance(8) == 4);
        }
    }
}

}  // 名前空間

int main() {
    test_dispatch_reference();
    test_sources_and_defaults();
    test_invalid_configuration_and_callbacks();
    test_owned_moves_dispatch();
    test_noise_and_ties();
    std::cout << "grid_unified: 360 dispatch/Floyd runs and configuration/noise checks passed\n";
}
