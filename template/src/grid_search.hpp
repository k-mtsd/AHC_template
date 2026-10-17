#ifndef AHC_GRID_SEARCH_HPP
#define AHC_GRID_SEARCH_HPP

#include "grid.hpp"

#include <algorithm>
#include <initializer_list>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ahc {

// 作業領域を再利用する4近傍 BFS。通行可能な辺の費用はすべて1。
class Bfs4 {
public:
    explicit Bfs4(GridShape shape = GridShape{})
        : shape_(shape), distance_(shape.size(), -1),
          parent_(shape.size(), -1), root_(shape.size(), -1),
          queue_(shape.size()) {}

    Bfs4(const Bfs4&) = default;

    Bfs4(Bfs4&& other) noexcept : Bfs4() { swap(other); }

    Bfs4& operator=(Bfs4 other) noexcept {
        swap(other);
        return *this;
    }

    void swap(Bfs4& other) noexcept {
        using std::swap;
        swap(shape_, other.shape_);
        distance_.swap(other.distance_);
        parent_.swap(other.parent_);
        root_.swap(other.root_);
        queue_.swap(other.queue_);
        swap(ready_, other.ready_);
        swap(visited_count_, other.visited_count_);
    }

    void reset(GridShape shape) {
        Bfs4 replacement(shape);
        swap(replacement);
    }

    const GridShape& shape() const noexcept { return shape_; }
    bool ready() const noexcept { return ready_; }

    template <class CanStep>
    void run(int source, CanStep&& can_step) {
        run_range(&source, &source + 1, can_step);
    }

    template <class CanStep>
    void run(const std::vector<int>& sources, CanStep&& can_step) {
        // 結果配列を始点リストに渡した場合にだけ、その内容を退避する。
        if (&sources == &distance_ || &sources == &parent_ || &sources == &root_) {
            const auto saved_sources = sources;
            run_range(saved_sources.begin(), saved_sources.end(), can_step);
        } else {
            run_range(sources.begin(), sources.end(), can_step);
        }
    }

    template <class CanStep>
    void run(std::initializer_list<int> sources, CanStep&& can_step) {
        run_range(sources.begin(), sources.end(), can_step);
    }

    void run(int source) { run(source, AllSteps{}); }
    void run(const std::vector<int>& sources) { run(sources, AllSteps{}); }
    void run(std::initializer_list<int> sources) { run(sources, AllSteps{}); }

    int distance(int id) const {
        check_result_id(id);
        return distance_[id];
    }

    int parent(int id) const {
        check_result_id(id);
        return parent_[id];
    }

    int root(int id) const {
        check_result_id(id);
        return root_[id];
    }

    bool reached(int id) const { return distance(id) != -1; }

    int visited_count() const {
        require_ready();
        return visited_count_;
    }

    const std::vector<int>& distances() const {
        require_ready();
        return distance_;
    }

    const std::vector<int>& parents() const {
        require_ready();
        return parent_;
    }

    const std::vector<int>& roots() const {
        require_ready();
        return root_;
    }

    // 返す経路は自身で領域を保持し、始点と終点を含む。
    std::vector<int> path_to(int goal) const {
        check_result_id(goal);
        if (distance_[goal] == -1) return {};
        std::vector<int> path(static_cast<std::size_t>(distance_[goal]) + 1);
        int current = goal;
        for (std::size_t i = path.size(); i != 0; --i) {
            path[i - 1] = current;
            current = parent_[current];
        }
        return path;
    }

private:
    struct AllSteps {
        bool operator()(int, int) const noexcept { return true; }
    };

    template <class Iterator, class CanStep>
    void run_range(Iterator first, Iterator last, CanStep& can_step) {
        // 前回の正常な結果を置き換える前に、入力をすべて検査する。
        for (auto it = first; it != last; ++it) {
            if (!shape_.contains_id(*it)) {
                throw std::out_of_range("Bfs4: source outside grid");
            }
        }

        // コールバックが例外を投げた場合、途中の配列を正常な結果と扱わない。
        ready_ = false;
        visited_count_ = 0;
        std::fill(distance_.begin(), distance_.end(), -1);
        std::fill(parent_.begin(), parent_.end(), -1);
        std::fill(root_.begin(), root_.end(), -1);

        int tail = 0;
        for (auto it = first; it != last; ++it) {
            const int source = *it;
            if (distance_[source] != -1) continue;
            distance_[source] = 0;
            root_[source] = source;
            queue_[tail++] = source;
        }

        for (int head = 0; head < tail; ++head) {
            const int from = queue_[head];
            shape_.for_each_neighbor4_unchecked(from, [&](int to) {
                if (distance_[to] != -1 || !can_step(from, to)) return;
                distance_[to] = distance_[from] + 1;
                parent_[to] = from;
                root_[to] = root_[from];
                queue_[tail++] = to;
            });
        }
        visited_count_ = tail;
        ready_ = true;
    }

    void require_ready() const {
        if (!ready_) throw std::logic_error("Bfs4: no complete result");
    }

    void check_result_id(int id) const {
        require_ready();
        if (!shape_.contains_id(id)) {
            throw std::out_of_range("Bfs4: result cell outside grid");
        }
    }

    GridShape shape_;
    std::vector<int> distance_;
    std::vector<int> parent_;
    std::vector<int> root_;
    std::vector<int> queue_;
    bool ready_ = false;
    int visited_count_ = 0;
};

inline void swap(Bfs4& lhs, Bfs4& rhs) noexcept { lhs.swap(rhs); }

struct GridComponents {
    // 通れないセルは -1、連結成分の ID は 0 から count()-1。
    Grid<int> labels;
    std::vector<int> sizes;

    int count() const noexcept { return static_cast<int>(sizes.size()); }
};

// 通行可能なセルを無向の4近傍でつないだ連結成分を求める。
// 通れないセルも含めて、各セルの通行判定をちょうど1回行う。
template <class Passable>
GridComponents connected_components4(GridShape shape, Passable&& passable) {
    GridComponents result{Grid<int>(shape, -2), {}};
    std::vector<int> queue(shape.size());
    for (int start = 0; start < shape.size(); ++start) {
        if (result.labels[start] != -2) continue;
        if (!passable(start)) {
            result.labels[start] = -1;
            continue;
        }
        const int component = result.count();
        result.labels[start] = component;
        int head = 0;
        int tail = 0;
        queue[tail++] = start;
        while (head < tail) {
            const int from = queue[head++];
            shape.for_each_neighbor4_unchecked(from, [&](int to) {
                if (result.labels[to] != -2) return;
                if (!passable(to)) {
                    result.labels[to] = -1;
                    return;
                }
                result.labels[to] = component;
                queue[tail++] = to;
            });
        }
        result.sizes.push_back(tail);
    }
    return result;
}

}  // 名前空間 ahc

#endif  // AHC_GRID_SEARCH_HPP
