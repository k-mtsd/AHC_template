#include "shortest_path.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "shortest_path_test.cpp:" << line << ": " << expression << '\n';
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

constexpr int infinity = 1000000;
using Matrix = std::vector<std::vector<int>>;

// 探索実装から独立した参照値。小さな有向グラフの全点対を全列挙する。
Matrix floyd_warshall(Matrix edge) {
    const int n = static_cast<int>(edge.size());
    for (int i = 0; i < n; ++i) edge[i][i] = 0;
    for (int k = 0; k < n; ++k) {
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                edge[i][j] = std::min(edge[i][j], edge[i][k] + edge[k][j]);
            }
        }
    }
    return edge;
}

template <class Cost>
void verify(const ahc::ShortestPath<Cost>& search, const Matrix& edge,
            const std::vector<ahc::SearchStart<Cost>>& starts,
            const ahc::SearchOptions<Cost>& options, Cost scale = Cost(1)) {
    CHECK(search.ready());
    const Matrix reference = floyd_warshall(edge);
    int count = 0;
    for (int to = 0; to < search.vertex_count(); ++to) {
        Cost expected = Cost(-1);
        for (const auto& start : starts) {
            if (reference[start.vertex][to] == infinity) continue;
            const Cost candidate = start.cost + Cost(reference[start.vertex][to]) * scale;
            if ((!options.max_distance || candidate <= *options.max_distance) &&
                (expected == Cost(-1) || candidate < expected)) expected = candidate;
        }
        if (!search.settled(to)) {
            if (search.exhausted()) {
                CHECK(expected == Cost(-1));
                CHECK(search.distance(to) == Cost(-1));
                CHECK(search.parent(to) == -1);
                CHECK(search.root(to) == -1);
                CHECK(search.path_to(to).empty());
            } else {
                expect_throw<std::logic_error>([&] { (void)search.distance(to); });
                expect_throw<std::logic_error>([&] { (void)search.parent(to); });
                expect_throw<std::logic_error>([&] { (void)search.root(to); });
                expect_throw<std::logic_error>([&] { (void)search.path_to(to); });
            }
            continue;
        }
        ++count;
        CHECK(search.reached(to));
        CHECK(expected != Cost(-1));
        CHECK(search.distance(to) == expected);
        const auto path = search.path_to(to);
        CHECK(!path.empty());
        CHECK(path.back() == to);
        CHECK(path.front() == search.root(to));
        CHECK(path.size() <= static_cast<std::size_t>(search.vertex_count()));
        CHECK(search.parent(path.front()) == -1);
        Cost source_cost = Cost(-1);
        for (const auto& start : starts) {
            if (start.vertex == path.front() &&
                (source_cost == Cost(-1) || start.cost < source_cost)) source_cost = start.cost;
        }
        CHECK(source_cost >= Cost(0));
        Cost total = source_cost;
        for (std::size_t i = 1; i < path.size(); ++i) {
            CHECK(edge[path[i - 1]][path[i]] != infinity);
            CHECK(search.parent(path[i]) == path[i - 1]);
            total += Cost(edge[path[i - 1]][path[i]]) * scale;
        }
        CHECK(total == expected);
    }
    CHECK(search.settled_count() == count);
    if (!search.exhausted()) {
        CHECK(options.goal.has_value());
        CHECK(search.settled(*options.goal));
    }
}

void test_random_graphs() {
    std::mt19937 random(0x50544853u);
    for (int algorithm = 0; algorithm < 3; ++algorithm) {
        for (int n = 1; n <= 18; ++n) {
            ahc::ShortestPath<> search(n);
            for (int trial = 0; trial < 30; ++trial) {
                Matrix edge(n, std::vector<int>(n, infinity));
                for (int a = 0; a < n; ++a) {
                    for (int b = 0; b < n; ++b) {
                        if (random() % 5 == 0) {
                            edge[a][b] = algorithm == 0 ? 1 :
                                         static_cast<int>(random() % (algorithm == 1 ? 2 : 20));
                        }
                    }
                }
                const auto expand_plain = [&](int from, auto emit) {
                    for (int to = 0; to < n; ++to) if (edge[from][to] != infinity) emit(to);
                };
                const auto expand_weighted = [&](int from, auto emit) {
                    for (int to = 0; to < n; ++to) {
                        if (edge[from][to] != infinity) emit(to, edge[from][to]);
                    }
                };
                std::vector<int> starts;
                std::vector<ahc::SearchStart<>> weighted_starts;
                const int source_count = static_cast<int>(random() % 6);
                for (int i = 0; i < source_count; ++i) {
                    const int vertex = static_cast<int>(random() % static_cast<unsigned>(n));
                    starts.push_back(vertex);
                    weighted_starts.push_back({vertex, 0});
                }
                ahc::SearchOptions<> options;
                if (trial % 3 == 0) options.max_distance = random() % 12;
                if (trial % 4 == 0) options.goal = random() % static_cast<unsigned>(n);
                if (trial % 2 == 0) options.tie_seed = random();
                if (algorithm == 0) search.bfs(starts, expand_plain, options);
                if (algorithm == 1) search.zero_one_bfs(starts, expand_weighted, options);
                if (algorithm == 2) search.dijkstra(starts, expand_weighted, options);
                verify(search, edge, weighted_starts, options);

                // 始点費用と実数費用も、独立した同じ全点対参照から検査する。
                if (algorithm == 2) {
                    for (auto& start : weighted_starts) start.cost = random() % 20;
                    search.dijkstra_from(weighted_starts, expand_weighted, options);
                    verify(search, edge, weighted_starts, options);
                    ahc::ShortestPath<double> real_search(n);
                    std::vector<ahc::SearchStart<double>> real_starts;
                    for (const auto& start : weighted_starts) {
                        real_starts.push_back({start.vertex, static_cast<double>(start.cost) / 4});
                    }
                    ahc::SearchOptions<double> real_options;
                    real_options.goal = options.goal;
                    if (options.max_distance) real_options.max_distance = *options.max_distance / 4.0;
                    real_options.tie_seed = options.tie_seed;
                    real_search.dijkstra_from(real_starts, [&](int from, auto emit) {
                        for (int to = 0; to < n; ++to) {
                            if (edge[from][to] != infinity) emit(to, edge[from][to] / 4.0);
                        }
                    }, real_options);
                    verify(real_search, edge, real_starts, real_options, 0.25);
                }
            }
        }
    }
}

void test_options_failures_and_recovery() {
    const auto line = [](int from, auto emit) { if (from < 3) emit(from + 1); };
    const auto weighted_line = [](int from, auto emit) { if (from < 3) emit(from + 1, 1); };
    ahc::ShortestPath<> search(4);
    CHECK(!search.ready());
    expect_throw<std::logic_error>([&] { (void)search.exhausted(); });
    expect_throw<std::logic_error>([&] { (void)search.settled_count(); });
    expect_throw<std::logic_error>([&] { (void)search.distance(0); });
    search.bfs(0, line);
    CHECK(search.exhausted());
    CHECK(search.distance(3) == 3);
    expect_throw<std::out_of_range>([&] { search.bfs({0, 4}, line); });
    expect_throw<std::out_of_range>([&] { search.bfs(-1, line); });
    ahc::SearchOptions<> options;
    options.goal = 4;
    expect_throw<std::out_of_range>([&] { search.bfs(0, line, options); });
    options.goal.reset();
    options.max_distance = -1;
    expect_throw<std::invalid_argument>([&] { search.bfs(0, line, options); });
    expect_throw<std::out_of_range>([&] { search.dijkstra_from({{0, 0}, {4, 0}}, weighted_line); });
    expect_throw<std::invalid_argument>([&] { search.dijkstra_from({{0, 0}, {1, -1}}, weighted_line); });
    CHECK(search.ready());
    CHECK((search.path_to(3) == std::vector<int>{0, 1, 2, 3}));
    CHECK(search.distance(3) == 3);
    expect_throw<std::out_of_range>([&] { (void)search.settled(4); });
    expect_throw<std::out_of_range>([&] { (void)search.path_to(-1); });

    expect_throw<std::runtime_error>([&] {
        search.bfs(0, [](int, auto emit) { emit(1); throw std::runtime_error("failure"); });
    });
    CHECK(!search.ready());
    expect_throw<std::logic_error>([&] { (void)search.settled(0); });
    expect_throw<std::logic_error>([&] { (void)search.parent(0); });
    search.dijkstra(0, weighted_line);
    CHECK(search.distance(3) == 3);
    expect_throw<std::out_of_range>([&] {
        search.zero_one_bfs(0, [](int, auto emit) { emit(4, 0); });
    });
    CHECK(!search.ready());
    search.zero_one_bfs({0}, weighted_line);
    expect_throw<std::invalid_argument>([&] {
        search.zero_one_bfs(0, [](int, auto emit) { emit(1, 2); });
    });
    CHECK(!search.ready());
    search.dijkstra(0, weighted_line);
    expect_throw<std::invalid_argument>([&] {
        search.dijkstra(0, [](int, auto emit) { emit(1, -1); });
    });
    CHECK(!search.ready());
    // 同点乱択で確定済みの行先を省く場合も、辺費用の不正は見逃さない。
    ahc::SearchOptions<> randomized;
    randomized.tie_seed = 42;
    expect_throw<std::invalid_argument>([&] {
        search.zero_one_bfs(0, [](int, auto emit) { emit(0, 2); }, randomized);
    });
    CHECK(!search.ready());
    expect_throw<std::out_of_range>([&] {
        search.zero_one_bfs(0, [](int, auto emit) { emit(4, 0); }, randomized);
    });
    CHECK(!search.ready());
    search.bfs({}, line);
    CHECK(search.exhausted());
    CHECK(search.settled_count() == 0);
    for (int i = 0; i < 4; ++i) CHECK(search.distance(i) == -1);

    options.max_distance = 2;
    options.goal.reset();
    search.bfs(0, line, options);
    CHECK(search.exhausted());
    CHECK(search.distance(2) == 2);
    CHECK(search.distance(3) == -1);
    options.goal = 1;
    search.bfs(0, line, options);
    CHECK(!search.exhausted());
    CHECK(search.distance(1) == 1);
    CHECK(!search.reached(3));
    expect_throw<std::logic_error>([&] { (void)search.distance(3); });
    options.goal = 0;
    search.dijkstra(0, [](int, auto) { throw std::runtime_error("must not expand goal"); }, options);
    CHECK(search.settled_count() == 1);
    CHECK(search.distance(0) == 0);
    options.goal = 3;
    search.dijkstra_from({{0, 3}, {1, 2}}, weighted_line, options);
    CHECK(search.exhausted());
    CHECK(search.distance(0) == -1);
    CHECK(search.distance(1) == 2);
    CHECK(search.distance(2) == -1);
}

void test_numeric_boundaries() {
    ahc::ShortestPath<> search(3);
    const auto maximum = std::numeric_limits<std::int64_t>::max();
    search.dijkstra(0, [&](int from, auto emit) { if (from == 0) emit(1, maximum); });
    CHECK(search.distance(1) == maximum);
    expect_throw<std::overflow_error>([&] {
        search.dijkstra(0, [&](int from, auto emit) {
            if (from == 0) emit(1, maximum);
            if (from == 1) emit(2, 1);
        });
    });
    CHECK(!search.ready());
    ahc::SearchOptions<> limited;
    limited.max_distance = 10;
    search.dijkstra(0, [&](int from, auto emit) {
        if (from == 0) emit(1, 1);
        if (from == 1) emit(2, maximum);
    }, limited);
    CHECK(search.exhausted());
    CHECK(search.distance(2) == -1);
    expect_throw<std::overflow_error>([&] {
        search.dijkstra(0, [](int, auto emit) { emit(1, std::numeric_limits<std::uint64_t>::max()); });
    });
    expect_throw<std::overflow_error>([&] {
        search.dijkstra(0, [](int, auto emit) { emit(1, std::ldexp(1.0, 63)); });
    });
    expect_throw<std::invalid_argument>([&] {
        search.dijkstra(0, [](int, auto emit) { emit(1, 0.5); });
    });
    expect_throw<std::invalid_argument>([&] {
        search.dijkstra(0, [](int, auto emit) { emit(1, std::numeric_limits<double>::infinity()); });
    });
    expect_throw<std::invalid_argument>([&] {
        search.zero_one_bfs(0, [](int, auto emit) { emit(1, 0.5); });
    });
    search.dijkstra(0, [](int from, auto emit) { if (from == 0) emit(1, 1.0); });
    CHECK(search.distance(1) == 1);

    ahc::ShortestPath<double> real(3);
    real.dijkstra(0, [](int from, auto emit) { if (from == 0) emit(1, 0.5); });
    ahc::SearchOptions<double> options;
    options.max_distance = std::numeric_limits<double>::quiet_NaN();
    expect_throw<std::invalid_argument>([&] { real.dijkstra(0, [](int, auto) {}, options); });
    CHECK(real.ready());
    CHECK(real.distance(1) == 0.5);
    expect_throw<std::invalid_argument>([&] {
        real.dijkstra_from({{0, std::numeric_limits<double>::infinity()}}, [](int, auto) {});
    });
    CHECK(real.distance(1) == 0.5);
    expect_throw<std::invalid_argument>([&] {
        real.dijkstra(0, [](int, auto emit) { emit(1, std::numeric_limits<double>::quiet_NaN()); });
    });
    CHECK(!real.ready());
    expect_throw<std::overflow_error>([&] {
        real.dijkstra(0, [](int from, auto emit) {
            if (from == 0) emit(1, std::numeric_limits<double>::max());
            if (from == 1) emit(2, std::numeric_limits<double>::max());
        });
    });
    options.max_distance = std::numeric_limits<double>::max();
    real.dijkstra(0, [](int from, auto emit) {
        if (from == 0) emit(1, std::numeric_limits<double>::max());
        if (from == 1) emit(2, std::numeric_limits<double>::max());
    }, options);
    CHECK(real.exhausted());
    CHECK(real.distance(2) == -1);
    ahc::ShortestPath<float> small_real(2);
    expect_throw<std::invalid_argument>([&] {
        small_real.zero_one_bfs(0, [](int, auto emit) { emit(1, 1.000000001); });
    });
    expect_throw<std::invalid_argument>([&] {
        small_real.zero_one_bfs(0, [](int, auto emit) { emit(1, 1e-100); });
    });
    ahc::ShortestPath<std::int8_t> tiny(130);
    expect_throw<std::overflow_error>([&] {
        tiny.bfs(0, [](int from, auto emit) { if (from < 129) emit(from + 1); });
    });
    CHECK(!tiny.ready());
    tiny.bfs(129, [](int, auto) {});
    CHECK(tiny.distance(129) == 0);
    // 距離127の頂点同士に辺があると、行先が既登録でも加算検査は必要。
    expect_throw<std::overflow_error>([&] {
        tiny.bfs(0, [](int from, auto emit) {
            if (from < 127) emit(from + 1);
            if (from == 126 || from == 127) emit(128);
        });
    });
    CHECK(!tiny.ready());
}

// 十分大きい上限の有無で結果が変わらないことを照合する。
// 同じ距離だけでなく、辺順・始点順から決まる親と根も保持する。
template <class Cost>
void check_unit_fast_path(int n) {
    ahc::ShortestPath<Cost> plain(n), limited(n);
    for (int algorithm = 0; algorithm < 2; ++algorithm) {
        for (int trial = 0; trial < 12; ++trial) {
            const auto expand_plain = [&](int from, auto emit) {
                emit(from);
                emit((from + 1) % n);
                emit((from + 11) % n);
                if (from % 3 == 0) emit((from + 1) % n);
            };
            const auto expand_weighted = [&](int from, auto emit) {
                expand_plain(from, [&](int to) { emit(to, (from + to) % 2); });
            };
            const int start = trial % n;
            const std::vector<int> starts{start, (start + 3) % n, start};
            ahc::SearchOptions<Cost> options;
            if (trial % 2 == 0) options.goal = (start + 7) % n;
            auto bounded = options;
            bounded.max_distance = std::numeric_limits<Cost>::max();
            if (algorithm == 0) {
                plain.bfs(starts, expand_plain, options);
                limited.bfs(starts, expand_plain, bounded);
            } else {
                plain.zero_one_bfs(starts, expand_weighted, options);
                limited.zero_one_bfs(starts, expand_weighted, bounded);
            }
            CHECK(plain.exhausted() == limited.exhausted());
            CHECK(plain.settled_count() == limited.settled_count());
            for (int to = 0; to < n; ++to) {
                CHECK(plain.settled(to) == limited.settled(to));
                if (plain.exhausted() || plain.settled(to)) {
                    CHECK(plain.distance(to) == limited.distance(to));
                    CHECK(plain.parent(to) == limited.parent(to));
                    CHECK(plain.root(to) == limited.root(to));
                    CHECK(plain.path_to(to) == limited.path_to(to));
                }
            }
        }
    }
}

void test_unit_fast_path_boundaries() {
    check_unit_fast_path<std::int64_t>(79);
    check_unit_fast_path<double>(79);
    check_unit_fast_path<float>(79);
    // int8_t で V を表せる境界の両側を通す。
    for (int n : {1, 126, 127, 128, 130}) check_unit_fast_path<std::int8_t>(n);
    ahc::ShortestPath<> search(3);
    for (int invalid : {-1, 3, std::numeric_limits<int>::max()}) {
        expect_throw<std::out_of_range>([&] {
            search.bfs(0, [&](int, auto emit) { emit(1); emit(invalid); });
        });
        CHECK(!search.ready());
        expect_throw<std::out_of_range>([&] {
            search.zero_one_bfs(0, [&](int, auto emit) { emit(invalid, 0); });
        });
        CHECK(!search.ready());
    }
    // 小数の上限でも境界頂点を展開し、callbackや不正ID/費用を見落とさない。
    ahc::ShortestPath<double> real(4);
    ahc::SearchOptions<double> fractional;
    fractional.max_distance = 0.5;
    std::vector<int> calls;
    real.bfs(0, [&](int from, auto emit) {
        calls.push_back(from);
        emit(1);
        emit(3);
    }, fractional);
    CHECK((calls == std::vector<int>{0}));
    CHECK(real.settled_count() == 1 && real.distance(1) == -1);
    calls.clear();
    real.zero_one_bfs(0, [&](int from, auto emit) {
        calls.push_back(from);
        if (from == 0) { emit(1, 0); emit(2, 1); }
        if (from == 1) { emit(3, 0); emit(2, 1); }
        if (from == 3) emit(0, 1);
    }, fractional);
    CHECK((calls == std::vector<int>{0, 1, 3}));
    CHECK(real.distance(3) == 0 && real.distance(2) == -1);
    expect_throw<std::out_of_range>([&] {
        real.bfs(0, [](int, auto emit) { emit(4); }, fractional);
    });
    CHECK(!real.ready());
    expect_throw<std::invalid_argument>([&] {
        real.zero_one_bfs(0, [](int, auto emit) { emit(0, 2); }, fractional);
    });
    CHECK(!real.ready());
    fractional.goal = 0;
    real.bfs(0, [](int, auto) { throw std::runtime_error("must not expand goal"); }, fractional);
    CHECK(real.settled_count() == 1 && !real.exhausted());

    ahc::ShortestPath<std::int8_t> tiny(130);
    expect_throw<std::overflow_error>([&] {
        tiny.zero_one_bfs(0, [](int from, auto emit) { if (from < 129) emit(from + 1, 1); });
    });
    CHECK(!tiny.ready());
    ahc::SearchOptions<std::int8_t> bounded;
    bounded.max_distance = 127;
    tiny.zero_one_bfs(0, [](int from, auto emit) { if (from < 129) emit(from + 1, 1); }, bounded);
    CHECK(tiny.exhausted());
    CHECK(tiny.distance(127) == 127);
    CHECK(tiny.distance(128) == -1);
}

void test_zero_cycles_and_queue_growth() {
    // 0 から各頂点へ費用 1 と 0 を順に登録し、古い候補を大量に残す。
    // 0 費用循環・重複辺・始点重複も含め、再登録数を V に制限しないことを検査する。
    constexpr int n = 257;
    ahc::ShortestPath<> search(n);
    const auto expand = [](int from, auto emit) {
        if (from == 0) {
            for (int to = 1; to < n; ++to) emit(to, 1);
            for (int to = 1; to < n; ++to) emit(to, 0);
        } else {
            emit((from + 1) % n, 0);
            emit(from, 0);
            emit(0, 0);
        }
    };
    for (int trial = 0; trial < 5; ++trial) {
        ahc::SearchOptions<> options;
        if (trial != 0) options.tie_seed = trial;
        search.zero_one_bfs({0, 0}, expand, options);
        CHECK(search.settled_count() == n);
        for (int to = 0; to < n; ++to) {
            CHECK(search.distance(to) == 0);
            CHECK(search.root(to) == 0);
            const auto path = search.path_to(to);
            CHECK(path.front() == 0);
            CHECK(path.back() == to);
            CHECK(path.size() <= static_cast<std::size_t>(n));
        }
    }
    search.dijkstra_from({{0, 10}, {1, 20}, {0, 0}}, expand);
    CHECK(search.distance(n - 1) == 0);
    CHECK(search.root(n - 1) == 0);
    CHECK(search.parent(0) == -1);
}

void test_ties_copy_move_and_reset() {
    const auto plain = [](int from, auto emit) {
        if (from == 0) { emit(1); emit(2); }
        if (from == 1 || from == 2) emit(3);
    };
    const auto weighted = [](int from, auto emit) {
        if (from == 0) { emit(1, 1); emit(2, 1); }
        if (from == 1 || from == 2) emit(3, 1);
    };
    ahc::ShortestPath<> search(4);
    for (int algorithm = 0; algorithm < 3; ++algorithm) {
        std::set<int> parents;
        for (std::uint64_t seed = 0; seed < 50; ++seed) {
            ahc::SearchOptions<> options;
            options.tie_seed = seed;
            const auto run = [&] {
                if (algorithm == 0) search.bfs(0, plain, options);
                if (algorithm == 1) search.zero_one_bfs(0, weighted, options);
                if (algorithm == 2) search.dijkstra(0, weighted, options);
            };
            run();
            const auto path = search.path_to(3);
            CHECK(search.distance(3) == 2);
            parents.insert(search.parent(3));
            run();
            CHECK(search.path_to(3) == path);
        }
        CHECK(parents.size() == 2);
    }
    search.bfs(0, plain);
    ahc::ShortestPath<> copy = search;
    search.bfs(3, plain);
    CHECK(copy.distance(3) == 2);
    CHECK(search.distance(3) == 0);
    auto moved = std::move(copy);
    CHECK(moved.distance(3) == 2);
    CHECK(copy.vertex_count() == 0);
    CHECK(!copy.ready());
    copy.bfs({}, plain);
    CHECK(copy.exhausted());
    CHECK(copy.settled_count() == 0);
    search = moved;
    CHECK(search.distance(3) == 2);
    search = std::move(moved);
    CHECK(moved.vertex_count() == 0);
    CHECK(!moved.ready());
    CHECK(search.distance(3) == 2);
    expect_throw<std::invalid_argument>([&] { search.reset(-1); });
    CHECK(search.vertex_count() == 4);
    CHECK(search.distance(3) == 2);
    search.reset(0);
    CHECK(!search.ready());
    CHECK(search.vertex_count() == 0);
    search.dijkstra_from({}, weighted);
    CHECK(search.exhausted());
    CHECK(search.settled_count() == 0);
    expect_throw<std::out_of_range>([&] { search.bfs(0, plain); });
    CHECK(search.ready());
    expect_throw<std::invalid_argument>([] { ahc::ShortestPath<> invalid(-1); });
}

void test_repeated_partial_searches() {
    // 前回の未確定候補や到達済みの値を、別の探索の結果へ混ぜない。
    // 探索範囲・算法・始点費用・早期終了・失敗を同じ作業領域で切り替える。
    constexpr int n = 73;
    ahc::ShortestPath<> reused(n);
    for (int trial = 0; trial < 600; ++trial) {
        const int algorithm = trial % 3;
        const int start = (trial * 17) % n;
        const auto plain = [&](int from, auto emit) {
            for (int to : {(from + 1) % n, (from + 7) % n, (from + 31) % n}) {
                if (trial % 5 != 1 || to % 4 == 0) emit(to);
            }
        };
        const auto weighted = [&](int from, auto emit) {
            plain(from, [&](int to) {
                emit(to, algorithm == 1 ? (from + to) % 2 : (from + to) % 9);
            });
        };
        ahc::SearchOptions<> options;
        if (trial % 4 == 0) options.goal = (start + 1) % n;
        if (trial % 5 == 0) options.max_distance = trial % 7;
        if (trial % 2 == 0) options.tie_seed = static_cast<std::uint64_t>(trial);
        const auto run = [&](ahc::ShortestPath<>& search) {
            if (trial % 13 == 0) {
                search.bfs({}, plain, options);
            } else if (algorithm == 0) {
                search.bfs(start, plain, options);
            } else if (algorithm == 1) {
                search.zero_one_bfs(start, weighted, options);
            } else {
                search.dijkstra_from({{start, 2}, {(start + 19) % n, 0}, {start, 1}},
                                     weighted, options);
            }
        };
        if (trial % 7 == 0) {
            expect_throw<std::runtime_error>([&] {
                reused.bfs(start, [&](int from, auto emit) {
                    plain(from, emit);
                    throw std::runtime_error("failure after adding candidates");
                });
            });
            CHECK(!reused.ready());
        }
        run(reused);
        ahc::ShortestPath<> fresh(n);
        run(fresh);
        CHECK(reused.exhausted() == fresh.exhausted());
        CHECK(reused.settled_count() == fresh.settled_count());
        for (int vertex = 0; vertex < n; ++vertex) {
            CHECK(reused.settled(vertex) == fresh.settled(vertex));
            if (fresh.exhausted() || fresh.settled(vertex)) {
                CHECK(reused.distance(vertex) == fresh.distance(vertex));
                CHECK(reused.parent(vertex) == fresh.parent(vertex));
                CHECK(reused.root(vertex) == fresh.root(vertex));
                CHECK(reused.path_to(vertex) == fresh.path_to(vertex));
            } else {
                expect_throw<std::logic_error>([&] { (void)reused.distance(vertex); });
            }
        }
        // コピー後も、世代と有効な結果をそれぞれ独立して保持する。
        if (trial % 17 == 0) {
            auto saved = reused;
            reused.bfs({start}, [](int, auto) {});
            CHECK(reused.parent(start) == -1);
            CHECK(reused.root(start) == start);
            CHECK(saved.exhausted() == fresh.exhausted());
            for (int vertex = 0; vertex < n; ++vertex) {
                CHECK(saved.settled(vertex) == fresh.settled(vertex));
            }
            reused = std::move(saved);
        }
    }
}

}  // 無名名前空間

int main() {
    test_random_graphs();
    test_options_failures_and_recovery();
    test_numeric_boundaries();
    test_unit_fast_path_boundaries();
    test_zero_cycles_and_queue_growth();
    test_ties_copy_move_and_reset();
    test_repeated_partial_searches();
    std::cout << "shortest_path_test: OK\n";
}
