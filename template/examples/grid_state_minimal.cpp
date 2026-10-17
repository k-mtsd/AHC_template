#include "grid_path.hpp"

#include <algorithm>
#include <iostream>
#include <limits>

int main() {
    const ahc::GridShape shape(2, 3);
    const int start = shape.id(0, 0), goal = shape.id(1, 2);

    // 向きで次の費用が変わる場合は、位置×4方向を独立した状態にする。
    // この例は最初に右を向き、移動費用1、方向変更には追加費用2。
    ahc::ShortestPath<> turns(shape.size() * 4);
    turns.dijkstra(start * 4 + static_cast<int>(ahc::Dir4::Right), [&](int state, auto emit) {
        const int cell = state / 4;
        const auto facing = static_cast<ahc::Dir4>(state % 4);
        for (auto next_direction : {ahc::Dir4::Up, ahc::Dir4::Right,
                                    ahc::Dir4::Down, ahc::Dir4::Left}) {
            const auto next = shape.step(cell, next_direction);
            if (!next) continue;
            emit(*next * 4 + static_cast<int>(next_direction), 1 + (next_direction != facing ? 2 : 0));
        }
    });
    std::int64_t best = std::numeric_limits<std::int64_t>::max();
    for (int direction = 0; direction < 4; ++direction) {
        const auto distance = turns.distance(goal * 4 + direction);
        if (distance >= 0) best = std::min(best, distance);
    }
    std::cout << "turn cost: " << best << '\n';  // 右・右・下で移動3＋方向変更2。
    if (best != 5) return 1;

    // 時刻別の通行禁止を扱う例。1×3の通路中央を時刻1だけ予約する。
    // 「待機」も辺として列挙し、時刻を外部の可変値ではなく状態へ含める。
    const ahc::GridShape line(1, 3);
    constexpr int horizon = 4;
    const auto state_id = [&](int time, int cell) { return time * line.size() + cell; };
    ahc::ShortestPath<> timed((horizon + 1) * line.size());
    timed.bfs(state_id(0, 0), [&](int state, auto emit) {
        const int time = state / line.size(), cell = state % line.size();
        if (time == horizon) return;
        const auto try_next = [&](int next) {
            if (time + 1 == 1 && next == 1) return;
            emit(state_id(time + 1, next));
        };
        try_next(cell);
        line.for_each_neighbor4(cell, try_next);
    });
    int arrival = -1;
    for (int time = 0; time <= horizon; ++time) {
        if (timed.reached(state_id(time, 2))) { arrival = time; break; }
    }
    std::cout << "reserved cell arrival: " << arrival << '\n';
    if (arrival != 3) return 1;
    // 複数体のすれ違い禁止などは、from/to/timeを使う利用者側の判定へ加える。
}
