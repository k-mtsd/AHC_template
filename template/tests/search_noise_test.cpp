#include "search_noise.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "search_noise_test.cpp:" << line << ": " << expression << '\n';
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

// ハッシュの実装を複製せず、値域・呼び出し順への不変性・対称性を検査する。
void noise_invariants() {
    const std::vector<int> ids = {
        std::numeric_limits<int>::min(), -10, -1, 0, 1, 2, 10,
        std::numeric_limits<int>::max()
    };
    bool directed_difference = false;
    bool seed_difference = false;
    const ahc::EdgeNoise directed(3.5, 42);
    const ahc::EdgeNoise alternate(3.5, 43);
    const ahc::EdgeNoise symmetric(3.5, 42, true);
    for (int from : ids) {
        for (int to : ids) {
            const double saved = directed(from, to);
            CHECK(std::isfinite(saved));
            CHECK(saved >= 0.0 && saved <= 3.5);
            for (int other : ids) (void)directed(other, from);
            CHECK(directed(from, to) == saved);
            CHECK(ahc::EdgeNoise(3.5, 42)(from, to) == saved);
            CHECK(symmetric(from, to) == symmetric(to, from));
            CHECK(ahc::EdgeNoise(0.0, 42)(from, to) == 0.0);
            CHECK(!std::signbit(ahc::EdgeNoise(-0.0, 42)(from, to)));
            directed_difference |= (saved != directed(to, from));
            seed_difference |= (saved != alternate(from, to));
        }
    }
    CHECK(directed_difference);
    CHECK(seed_difference);
    CHECK(directed.amplitude() == 3.5);
    CHECK(directed.seed() == 42);
    CHECK(!directed.symmetric());
    CHECK(symmetric.symmetric());

    // 最大有限値や非正規化数でも、積の計算で範囲を外れない。
    for (double amplitude : {std::numeric_limits<double>::max(),
                             std::numeric_limits<double>::min(),
                             std::numeric_limits<double>::denorm_min()}) {
        const ahc::EdgeNoise noise(amplitude, 0);
        for (int from = 0; from < 100; ++from) {
            for (int to = 0; to < 20; ++to) {
                const double value = noise(from, to);
                CHECK(std::isfinite(value));
                CHECK(value >= 0.0 && value <= amplitude);
            }
        }
    }
}

void invalid_inputs() {
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (double amplitude : {-1.0, -inf, inf, nan}) {
        expect_throw<std::invalid_argument>([&] { ahc::EdgeNoise noise(amplitude, 0); });
        expect_throw<std::invalid_argument>([&] {
            (void)ahc::with_edge_noise([](int, int) { return 1; }, amplitude, 0);
        });
    }
    for (double value : {-1.0, -inf, inf, nan}) {
        auto cost = ahc::with_edge_noise([=](int, int) { return value; }, 0.0, 0);
        expect_throw<std::invalid_argument>([&] { (void)cost(0, 1); });
    }
    auto overflowing = ahc::with_edge_noise(
        [](int, int) { return std::numeric_limits<double>::max(); },
        std::numeric_limits<double>::max(), 0);
    expect_throw<std::overflow_error>([&] { (void)overflowing(0, 1); });
    // long double が double より広い環境では、変換前の範囲検査も確認する。
    if (std::numeric_limits<long double>::max() >
        static_cast<long double>(std::numeric_limits<double>::max())) {
        auto too_wide = ahc::with_edge_noise(
            [](int, int) { return std::numeric_limits<long double>::max(); }, 0.0, 0);
        expect_throw<std::overflow_error>([&] { (void)too_wide(0, 1); });
    }
}

void wrapper_behavior() {
    auto base = [](int from, int to) { return from * 3 + to; };
    const auto unchanged = ahc::with_edge_noise(base, 0.0, 71);
    const auto noisy = ahc::with_edge_noise(base, 0.25, 71);
    const ahc::EdgeNoise noise(0.25, 71);
    for (int from = 0; from < 20; ++from) {
        for (int to = 0; to < 20; ++to) {
            CHECK(unchanged(from, to) == base(from, to));
            CHECK(noisy(from, to) >= base(from, to));
            CHECK(noisy(from, to) <= base(from, to) + 0.25);
            CHECK(noisy(from, to) == base(from, to) + noise(from, to));
        }
    }
    const auto symmetric = ahc::with_edge_noise(
        [](int from, int to) { return from + to; }, 0.25, 71, true);
    CHECK(symmetric(2, 5) == symmetric(5, 2));

    // コピーしたコールバックは独立し、ムーブ専用の所有物も保持できる。
    struct MutableCost {
        int calls = 0;
        int operator()(int, int) { return ++calls; }
    };
    auto owned = ahc::with_edge_noise(MutableCost{}, 0.0, 0);
    auto copied = owned;
    CHECK(owned(0, 1) == 1.0);
    CHECK(owned(0, 1) == 2.0);
    CHECK(copied(0, 1) == 1.0);
    auto movable = ahc::with_edge_noise(
        [value = std::make_unique<int>(7)](int, int) { return *value; }, 0.0, 0);
    CHECK(movable(0, 1) == 7.0);

    // ラッパーは基礎費用を辺ごとに1回だけ評価し、その例外はそのまま伝える。
    int calls = 0;
    auto counted = ahc::with_edge_noise([&](int, int) { ++calls; return 3; }, 1.0, 0);
    CHECK(counted(0, 1) >= 3.0);
    CHECK(calls == 1);
    auto throwing = ahc::with_edge_noise([](int, int) -> int {
        throw std::runtime_error("callback failure");
    }, 1.0, 0);
    expect_throw<std::runtime_error>([&] { (void)throwing(0, 1); });
}

}  // 無名名前空間

int main() {
    noise_invariants();
    invalid_inputs();
    wrapper_behavior();
    std::cout << "search_noise tests passed\n";
}
