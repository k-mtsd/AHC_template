#include "grid_search.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "grid_search_test.cpp:" << line << ": " << expression << '\n';
        std::exit(1);
    }
}

#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)

template <class Exception, class F>
void expect_throw(F&& action) {
    bool thrown = false;
    try {
        action();
    } catch (const Exception&) {
        thrown = true;
    }
    CHECK(thrown);
}

constexpr int infinity = 1000000;

// 独立した参照計算：隣接行列を構築して Floyd–Warshall 法で全点対距離を求める。
// 隣接行列の構築・参照計算とも、GridShape の近傍列挙は使わない。
using Matrix = std::vector<std::vector<int>>;

Matrix floyd_warshall(const Matrix& edge) {
    Matrix distance = edge;
    const int n = static_cast<int>(edge.size());
    for (int i = 0; i < n; ++i) distance[i][i] = 0;
    for (int k = 0; k < n; ++k) {
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                distance[i][j] = std::min(distance[i][j], distance[i][k] + distance[k][j]);
            }
        }
    }
    return distance;
}

bool adjacent(int a, int b, int width) {
    return std::abs(a / width - b / width) + std::abs(a % width - b % width) == 1;
}

void verify_result(const ahc::Bfs4& bfs, const std::vector<int>& sources,
                   const Matrix& edge, const Matrix& reference) {
    CHECK(bfs.ready());
    int reached = 0;
    for (int goal = 0; goal < bfs.shape().size(); ++goal) {
        int expected = infinity;
        int expected_root = -1;
        for (int source : sources) {
            if (reference[source][goal] < expected) {
                expected = reference[source][goal];
                expected_root = source;
            }
        }
        if (expected == infinity) {
            CHECK(bfs.distance(goal) == -1);
            CHECK(bfs.parent(goal) == -1);
            CHECK(bfs.root(goal) == -1);
            CHECK(!bfs.reached(goal));
            CHECK(bfs.path_to(goal).empty());
            continue;
        }
        ++reached;
        CHECK(bfs.distance(goal) == expected);
        CHECK(bfs.root(goal) == expected_root);
        CHECK(bfs.reached(goal));
        const auto path = bfs.path_to(goal);
        CHECK(path.size() == static_cast<std::size_t>(expected) + 1);
        CHECK(path.front() == expected_root);
        CHECK(path.back() == goal);
        for (std::size_t i = 1; i < path.size(); ++i) {
            CHECK(edge[path[i - 1]][path[i]] == 1);
            CHECK(bfs.distance(path[i]) == static_cast<int>(i));
            CHECK(bfs.parent(path[i]) == path[i - 1]);
        }
        CHECK(bfs.parent(path.front()) == -1);
    }
    CHECK(bfs.visited_count() == reached);
}

void test_random_directed_bfs() {
    std::mt19937 random(0x47524944u);
    for (int height = 1; height <= 6; ++height) {
        for (int width = 1; width <= 6; ++width) {
            const int n = height * width;
            ahc::Bfs4 bfs(ahc::GridShape(height, width));
            for (int trial = 0; trial < 10; ++trial) {
                Matrix edge(n, std::vector<int>(n, infinity));
                for (int a = 0; a < n; ++a) {
                    for (int b = 0; b < n; ++b) {
                        if (adjacent(a, b, width) && random() % 4 != 0) edge[a][b] = 1;
                    }
                }
                const auto reference = floyd_warshall(edge);
                const auto can_step = [&](int from, int to) {
                    CHECK(adjacent(from, to, width));
                    return edge[from][to] == 1;
                };
                std::vector<int> sources;
                for (unsigned count = random() % 8; count != 0; --count) {
                    sources.push_back(static_cast<int>(random() % static_cast<unsigned>(n)));
                }
                bfs.run(sources, can_step);
                verify_result(bfs, sources, edge, reference);

                const int single = static_cast<int>(random() % static_cast<unsigned>(n));
                bfs.run(single, can_step);
                verify_result(bfs, {single}, edge, reference);
            }
        }
    }
}

void test_basics_and_failure_states() {
    ahc::Bfs4 bfs(ahc::GridShape(3, 3));
    CHECK(!bfs.ready());
    expect_throw<std::logic_error>([&] { (void)bfs.distance(0); });
    expect_throw<std::logic_error>([&] { (void)bfs.path_to(0); });
    bfs.run(4);
    CHECK((bfs.path_to(0) == std::vector<int>{4, 1, 0}));
    CHECK((bfs.path_to(4) == std::vector<int>{4}));
    CHECK(bfs.visited_count() == 9);
    CHECK(bfs.parent(4) == -1);
    const int* distance_storage = bfs.distances().data();
    const auto previous = bfs.distances();
    expect_throw<std::out_of_range>([&] { bfs.run({0, 9}); });
    CHECK(bfs.ready());
    CHECK(bfs.distances() == previous);
    expect_throw<std::out_of_range>([&] { bfs.run(-1); });
    CHECK(bfs.distances() == previous);
    expect_throw<std::out_of_range>([&] { (void)bfs.distance(-1); });
    expect_throw<std::out_of_range>([&] { (void)bfs.parent(9); });
    expect_throw<std::out_of_range>([&] { (void)bfs.root(9); });
    expect_throw<std::out_of_range>([&] { (void)bfs.path_to(9); });

    int calls = 0;
    expect_throw<std::runtime_error>([&] {
        bfs.run(0, [&](int, int) {
            if (++calls == 3) throw std::runtime_error("predicate failure");
            return true;
        });
    });
    CHECK(!bfs.ready());
    expect_throw<std::logic_error>([&] { (void)bfs.distances(); });
    expect_throw<std::logic_error>([&] { (void)bfs.parents(); });
    expect_throw<std::logic_error>([&] { (void)bfs.roots(); });
    expect_throw<std::logic_error>([&] { (void)bfs.visited_count(); });
    expect_throw<std::logic_error>([&] { (void)bfs.reached(0); });

    bfs.run({8, 0, 8});
    CHECK(bfs.ready());
    CHECK(bfs.root(4) == 8);  // 同距離では始点リストの先頭を優先する。
    CHECK(bfs.distances().data() == distance_storage);
    CHECK(bfs.visited_count() == 9);
    bfs.run({0, 8, 0});
    CHECK(bfs.root(4) == 0);
    bfs.run({});
    CHECK(bfs.visited_count() == 0);
    for (int id = 0; id < 9; ++id) CHECK(bfs.distance(id) == -1);

    bfs.run(0, [](int, int) { return false; });
    CHECK(bfs.visited_count() == 1);
    CHECK(bfs.reached(0));  // 始点は無条件で到達済みとし、通行判定は辺に適用する。
    CHECK(!bfs.reached(1));

    struct NoncopyablePredicate {
        NoncopyablePredicate() = default;
        NoncopyablePredicate(const NoncopyablePredicate&) = delete;
        bool operator()(int from, int to) { return from < to; }
    } predicate;
    bfs.run(0, predicate);
    CHECK(bfs.visited_count() == 9);
    bfs.run(8, predicate);
    CHECK(bfs.visited_count() == 1);

    ahc::Bfs4 line(ahc::GridShape(1, 4));
    line.run(0);
    line.run(line.distances());  // 結果配列そのものを始点リストにしてもよい。
    for (int id = 0; id < 4; ++id) CHECK(line.distance(id) == 0);
    line.run(3);
    line.run(line.roots());
    CHECK(line.distance(0) == 3);
    CHECK(line.root(0) == 3);
    const auto before_bad_alias = line.parents();
    expect_throw<std::out_of_range>([&] { line.run(line.parents()); });
    CHECK(line.parents() == before_bad_alias);
}

void test_empty_lifetime_and_reset() {
    for (auto shape : {ahc::GridShape{}, ahc::GridShape(0, 4), ahc::GridShape(3, 0)}) {
        ahc::Bfs4 bfs(shape);
        bfs.run({});
        CHECK(bfs.ready());
        CHECK(bfs.visited_count() == 0);
        CHECK(bfs.distances().empty());
        expect_throw<std::out_of_range>([&] { bfs.run(0); });
        CHECK(bfs.ready());
    }
    ahc::Bfs4 original(ahc::GridShape(1, 7));
    original.run(0);
    const auto owned_path = original.path_to(6);
    ahc::Bfs4 copy = original;
    copy.run(6);
    CHECK(copy.root(3) == 6);
    CHECK(original.root(3) == 0);

    ahc::Bfs4 moved(std::move(copy));
    CHECK(moved.distance(0) == 6);
    CHECK(copy.shape().empty());
    CHECK(!copy.ready());
    copy.run({});
    CHECK(copy.visited_count() == 0);

    original = moved;
    CHECK(original.root(0) == 6);
    original = std::move(moved);
    CHECK(original.root(0) == 6);
    CHECK(moved.shape().empty());
    CHECK(!moved.ready());
    original = original;
    CHECK(original.root(0) == 6);

    expect_throw<std::invalid_argument>([&] { original.reset(ahc::GridShape(-1, 2)); });
    CHECK(original.root(0) == 6);
    original.reset(ahc::GridShape(2, 3));
    CHECK(!original.ready());
    original.run(0);
    CHECK(original.distance(5) == 3);
    CHECK((owned_path == std::vector<int>{0, 1, 2, 3, 4, 5, 6}));
}

void test_components() {
    std::mt19937 random(0x434f4d50u);
    for (int height = 0; height <= 6; ++height) {
        for (int width = 0; width <= 6; ++width) {
            const int n = height * width;
            for (int trial = 0; trial < 12; ++trial) {
                std::vector<int> passable(n), calls(n);
                for (int id = 0; id < n; ++id) {
                    passable[id] = trial == 0 ? 0 : trial == 1 ? 1 : random() % 3 != 0;
                }
                Matrix edge(n, std::vector<int>(n, infinity));
                for (int a = 0; a < n; ++a) {
                    for (int b = 0; b < n; ++b) {
                        if (passable[a] && passable[b] && adjacent(a, b, width)) edge[a][b] = 1;
                    }
                }
                const auto reference = floyd_warshall(edge);
                const auto components = ahc::connected_components4(ahc::GridShape(height, width), [&](int id) {
                    ++calls[id];
                    return passable[id] != 0;
                });
                CHECK(components.labels.height() == height);
                CHECK(components.labels.width() == width);
                int next_component = 0;
                std::vector<int> expected_sizes;
                std::vector<int> expected_labels(n, -1);
                for (int a = 0; a < n; ++a) {
                    CHECK(calls[a] == 1);
                    if (!passable[a]) {
                        CHECK(components.labels[a] == -1);
                        continue;
                    }
                    if (expected_labels[a] == -1) {
                        int size = 0;
                        for (int b = a; b < n; ++b) {
                            if (passable[b] && reference[a][b] != infinity) {
                                expected_labels[b] = next_component;
                                ++size;
                            }
                        }
                        expected_sizes.push_back(size);
                        ++next_component;
                    }
                    CHECK(components.labels[a] == expected_labels[a]);
                }
                CHECK(components.count() == next_component);
                CHECK(components.sizes == expected_sizes);
            }
        }
    }
    expect_throw<std::runtime_error>([] {
        (void)ahc::connected_components4(ahc::GridShape(3, 4), [](int id) {
            if (id == 3) throw std::runtime_error("passability failure");
            return true;
        });
    });
}

}  // 無名名前空間

int main() {
    test_random_directed_bfs();
    test_basics_and_failure_states();
    test_empty_lifetime_and_reset();
    test_components();
    std::cout << "grid_search_test: OK\n";
}
