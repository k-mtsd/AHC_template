#ifndef AHC_GRID_PATH_HPP
#define AHC_GRID_PATH_HPP

#include "grid.hpp"
#include "search_noise.hpp"
#include "shortest_path.hpp"

#include <cassert>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ahc {

// run の引数で探索方法を選ぶ。どの方法も費用は非負である必要がある。
enum class SearchAlgorithm { Bfs, ZeroOneBfs, Dijkstra };

struct NoiseOptions {
    double amplitude = 0.0;
    std::uint64_t seed = 0;
    bool symmetric = false;
};

template <class Cost = std::int64_t>
struct GridSearchOptions {
    SearchAlgorithm algorithm = SearchAlgorithm::Bfs;
    std::optional<int> goal;
    std::optional<Cost> max_distance;
    std::optional<std::uint64_t> tie_seed;
    std::optional<NoiseOptions> noise;
};

namespace grid_path_detail {

struct UnitCost {
    constexpr int operator()(int, int) const noexcept { return 1; }
};

}  // 名前空間 grid_path_detail

// 通れないセルと、セル間の壁を所有する。探索中は変更しない。
class GridMoves4 {
public:
    explicit GridMoves4(GridShape shape = GridShape{})
        : blocked_(shape, std::uint8_t{0}), walls_(shape, std::uint8_t{0}) {}

    GridMoves4(const GridMoves4&) = default;
    GridMoves4(GridMoves4&& other) noexcept : GridMoves4() { swap(other); }
    GridMoves4& operator=(GridMoves4 other) noexcept { swap(other); return *this; }
    void swap(GridMoves4& other) noexcept {
        blocked_.swap(other.blocked_);
        walls_.swap(other.walls_);
    }

    static GridMoves4 from_strings(const std::vector<std::string>& rows, char wall = '#') {
        const auto board = ahc::from_strings(rows);
        GridMoves4 moves(board.shape());
        for (int id = 0; id < board.size(); ++id) moves.blocked_[id] = board[id] == wall;
        return moves;
    }

    const GridShape& shape() const noexcept { return blocked_.shape(); }
    void set_blocked(int id, bool value = true) { blocked_.at(id) = value; }
    void set_blocked(Cell p, bool value = true) { set_blocked(shape().id(p), value); }
    bool blocked(int id) const { return blocked_.at(id) != 0; }
    bool blocked(Cell p) const { return blocked(shape().id(p)); }

    // 通常の壁は両向きに設定する。盤外方向は設定前に拒否する。
    void set_wall(int from, Dir4 direction, bool present = true) {
        const auto to = shape().step(from, direction);
        if (!to) throw std::out_of_range("wall must join two grid cells");
        set_directed_wall(from, direction, present);
        set_directed_wall(*to, opposite(direction), present);
    }
    void set_wall(Cell from, Dir4 direction, bool present = true) {
        set_wall(shape().id(from), direction, present);
    }

    // 一方通行を表す場合だけこちらを使う。逆向きの設定は変わらない。
    void set_directed_wall(int from, Dir4 direction, bool present = true) {
        if (!shape().step(from, direction)) {
            throw std::out_of_range("wall must join two grid cells");
        }
        const auto bit = static_cast<std::uint8_t>(1u << static_cast<unsigned>(direction));
        if (present) walls_[from] |= bit;
        else walls_[from] &= static_cast<std::uint8_t>(~bit);
    }
    void set_directed_wall(Cell from, Dir4 direction, bool present = true) {
        set_directed_wall(shape().id(from), direction, present);
    }

    bool operator()(int from, int to) const {
        if (!shape().contains_id(from) || !shape().contains_id(to)) {
            throw std::out_of_range("grid ID");
        }
        if (blocked_[from] || blocked_[to]) return false;
        const int difference = to - from;
        const int width = shape().width();
        int direction;
        // 上下はID差だけで判定できる。幅1でも左右と混同しない順序にする。
        if (difference == -width) direction = 0;
        else if (difference == width) direction = 2;
        else if (difference == 1 && from % width + 1 < width) direction = 1;
        else if (difference == -1 && from % width > 0) direction = 3;
        else return false;
        return (walls_[from] & (1u << direction)) == 0;
    }

private:
    template <class> friend class GridSearch;

    // 同じ形状のGridSearchだけが呼ぶ。方向とIDをここで保証し、各辺の再判定を省く。
    template <class Visit>
    void for_each_neighbor_unchecked(int from, Visit&& visit) const {
        assert(shape().contains_id(from));
        if (blocked_[from]) return;
        const int width = shape().width();
        const int column = from % width;
        const auto walls = walls_[from];
        if (from >= width && !(walls & 1u) && !blocked_[from - width]) visit(from - width);
        if (column + 1 < width && !(walls & 2u) && !blocked_[from + 1]) visit(from + 1);
        if (from < shape().size() - width && !(walls & 4u) && !blocked_[from + width]) {
            visit(from + width);
        }
        if (column > 0 && !(walls & 8u) && !blocked_[from - 1]) visit(from - 1);
    }

    Grid<std::uint8_t> blocked_, walls_;
};

inline void swap(GridMoves4& a, GridMoves4& b) noexcept { a.swap(b); }

// 到着セルの費用を使う。盤面は借用するため、返した関数より長く保持する。
template <class T>
auto enter_cost(const Grid<T>& costs) {
    return [&costs](int, int to) -> T { return costs.at(to); };
}
template <class T> auto enter_cost(Grid<T>&&) = delete;
template <class T> auto enter_cost(const Grid<T>&&) = delete;

// 有向辺の逆探索では、通行条件と費用の両方をこの関数で反転する。
template <class Function>
auto reverse_edges(Function&& function) {
    return [fn = std::forward<Function>(function)](int from, int to) mutable -> decltype(auto) {
        return fn(to, from);
    };
}

// 通常の盤面はこの窓口から使う。位置以外の状態がある場合はShortestPathを直接使う。
template <class Cost = std::int64_t>
class GridSearch {
public:
    using cost_type = Cost;
    using Options = SearchOptions<Cost>;
    using RunOptions = GridSearchOptions<Cost>;

    explicit GridSearch(GridShape shape = GridShape{}) : shape_(shape), search_(shape.size()) {}
    GridSearch(int height, int width) : GridSearch(GridShape(height, width)) {}
    GridSearch(const GridSearch&) = default;
    GridSearch(GridSearch&& other) noexcept : GridSearch() { swap(other); }
    GridSearch& operator=(GridSearch other) noexcept { swap(other); return *this; }
    void swap(GridSearch& other) noexcept {
        using std::swap;
        swap(shape_, other.shape_);
        search_.swap(other.search_);
    }
    void reset(GridShape shape) { GridSearch fresh(shape); swap(fresh); }
    const GridShape& shape() const noexcept { return shape_; }

    // 探索方法・打切り・乱択を設定にまとめる。費用を省略すると各移動の費用は1。
    // callback は実行中だけ借用し、探索方法とノイズ有無は開始時に一度だけ分岐する。
    template <class Sources, class CanStep, class EdgeCost = grid_path_detail::UnitCost>
    void run(const Sources& sources, CanStep&& can_step, RunOptions options = {},
             EdgeCost&& edge_cost = {}) {
        const Options search_options = checked_run_options(options);
        switch (options.algorithm) {
        case SearchAlgorithm::Bfs: {
            if constexpr (std::is_same<std::decay_t<EdgeCost>, grid_path_detail::UnitCost>::value) {
                // 費用省略時は個別BFSと同じ型・経路で展開する。
                bfs(sources, std::forward<CanStep>(can_step), search_options);
            } else {
                bfs_checked_cost(sources, can_step, edge_cost, search_options);
            }
            return;
        }
        case SearchAlgorithm::ZeroOneBfs:
            zero_one_bfs(sources, std::forward<CanStep>(can_step),
                         std::forward<EdgeCost>(edge_cost), search_options);
            return;
        case SearchAlgorithm::Dijkstra:
            if (options.noise) {
                if constexpr (std::is_floating_point<Cost>::value) {
                    const auto& noise = *options.noise;
                    auto noisy_cost = with_edge_noise(std::ref(edge_cost), noise.amplitude,
                                                       noise.seed, noise.symmetric);
                    dijkstra(sources, std::forward<CanStep>(can_step), noisy_cost, search_options);
                    return;
                }
                // 整数Costへのノイズ指定は checked_run_options で実行前に拒否される。
            }
            dijkstra(sources, std::forward<CanStep>(can_step),
                     std::forward<EdgeCost>(edge_cost), search_options);
            return;
        }
    }
    template <class CanStep, class EdgeCost = grid_path_detail::UnitCost>
    void run(std::initializer_list<int> sources, CanStep&& can_step, RunOptions options = {},
             EdgeCost&& edge_cost = {}) {
        run<std::initializer_list<int>>(sources, std::forward<CanStep>(can_step), options,
                                        std::forward<EdgeCost>(edge_cost));
    }

    // 目標の距離が確定した時点で終了する。設定内の goal はこの引数で上書きする。
    template <class Sources, class Goal, class CanStep, class EdgeCost = grid_path_detail::UnitCost>
    void run_to(const Sources& sources, Goal goal, CanStep&& can_step, RunOptions options = {},
                EdgeCost&& edge_cost = {}) {
        options.goal = cell_id(goal);
        run(sources, std::forward<CanStep>(can_step), options, std::forward<EdgeCost>(edge_cost));
    }
    template <class Goal, class CanStep, class EdgeCost = grid_path_detail::UnitCost>
    void run_to(std::initializer_list<int> sources, Goal goal, CanStep&& can_step,
                RunOptions options = {}, EdgeCost&& edge_cost = {}) {
        run_to<std::initializer_list<int>>(sources, goal, std::forward<CanStep>(can_step),
                                           options, std::forward<EdgeCost>(edge_cost));
    }

    // どの探索でも始点・通行条件・設定の渡し方を揃える。
    template <class Sources, class CanStep>
    void bfs(const Sources& sources, CanStep&& can_step, Options options = {}) {
        with_step_expander(can_step, [&](auto&& expand) {
            search_.bfs_grid(source_ids(sources), expand, options);
        });
    }
    template <class CanStep>
    void bfs(std::initializer_list<int> sources, CanStep&& can_step, Options options = {}) {
        bfs<std::initializer_list<int>>(sources, std::forward<CanStep>(can_step), options);
    }

    template <class Sources, class CanStep, class EdgeCost>
    void zero_one_bfs(const Sources& sources, CanStep&& can_step,
                      EdgeCost&& edge_cost, Options options = {}) {
        with_step_expander(can_step, [&](auto&& neighbors) {
            auto expand = [&](int from, auto&& emit) {
                neighbors(from, [&](int to) { emit(to, edge_cost(from, to)); });
            };
            search_.zero_one_bfs_grid(source_ids(sources), expand, options);
        });
    }
    template <class CanStep, class EdgeCost>
    void zero_one_bfs(std::initializer_list<int> sources, CanStep&& can_step,
                      EdgeCost&& edge_cost, Options options = {}) {
        zero_one_bfs<std::initializer_list<int>>(sources, std::forward<CanStep>(can_step),
                                                std::forward<EdgeCost>(edge_cost), options);
    }

    template <class Sources, class CanStep, class EdgeCost>
    void dijkstra(const Sources& sources, CanStep&& can_step,
                  EdgeCost&& edge_cost, Options options = {}) {
        with_step_expander(can_step, [&](auto&& neighbors) {
            auto expand = [&](int from, auto&& emit) {
                neighbors(from, [&](int to) { emit(to, edge_cost(from, to)); });
            };
            search_.dijkstra_grid(source_ids(sources), expand, options);
        });
    }
    template <class CanStep, class EdgeCost>
    void dijkstra(std::initializer_list<int> sources, CanStep&& can_step,
                  EdgeCost&& edge_cost, Options options = {}) {
        dijkstra<std::initializer_list<int>>(sources, std::forward<CanStep>(can_step),
                                            std::forward<EdgeCost>(edge_cost), options);
    }

    // 名前に_toが付く版は、指定した目標の最短距離が確定した時点で終了する。
    template <class Sources, class Goal, class CanStep>
    void bfs_to(const Sources& sources, Goal goal, CanStep&& can_step, Options options = {}) {
        options.goal = cell_id(goal);
        bfs(sources, std::forward<CanStep>(can_step), options);
    }
    template <class Goal, class CanStep>
    void bfs_to(std::initializer_list<int> sources, Goal goal, CanStep&& can_step, Options options = {}) {
        bfs_to<std::initializer_list<int>>(sources, goal, std::forward<CanStep>(can_step), options);
    }
    template <class Sources, class Goal, class CanStep, class EdgeCost>
    void zero_one_bfs_to(const Sources& sources, Goal goal, CanStep&& can_step,
                         EdgeCost&& edge_cost, Options options = {}) {
        options.goal = cell_id(goal);
        zero_one_bfs(sources, std::forward<CanStep>(can_step),
                     std::forward<EdgeCost>(edge_cost), options);
    }
    template <class Goal, class CanStep, class EdgeCost>
    void zero_one_bfs_to(std::initializer_list<int> sources, Goal goal, CanStep&& can_step,
                         EdgeCost&& edge_cost, Options options = {}) {
        zero_one_bfs_to<std::initializer_list<int>>(sources, goal, std::forward<CanStep>(can_step),
                                                   std::forward<EdgeCost>(edge_cost), options);
    }
    template <class Sources, class Goal, class CanStep, class EdgeCost>
    void dijkstra_to(const Sources& sources, Goal goal, CanStep&& can_step,
                     EdgeCost&& edge_cost, Options options = {}) {
        options.goal = cell_id(goal);
        dijkstra(sources, std::forward<CanStep>(can_step),
                 std::forward<EdgeCost>(edge_cost), options);
    }
    template <class Goal, class CanStep, class EdgeCost>
    void dijkstra_to(std::initializer_list<int> sources, Goal goal, CanStep&& can_step,
                     EdgeCost&& edge_cost, Options options = {}) {
        dijkstra_to<std::initializer_list<int>>(sources, goal, std::forward<CanStep>(can_step),
                                               std::forward<EdgeCost>(edge_cost), options);
    }

    // 初期費用を持つ複数始点。各SearchStart.vertexにはセルIDを指定する。
    template <class CanStep, class EdgeCost>
    void dijkstra_from(const std::vector<SearchStart<Cost>>& starts, CanStep&& can_step,
                       EdgeCost&& edge_cost, Options options = {}) {
        with_step_expander(can_step, [&](auto&& neighbors) {
            auto expand = [&](int from, auto&& emit) {
                neighbors(from, [&](int to) { emit(to, edge_cost(from, to)); });
            };
            search_.dijkstra_from(starts, expand, options);
        });
    }

    bool ready() const noexcept { return search_.ready(); }
    bool exhausted() const { return search_.exhausted(); }
    int settled_count() const { return search_.settled_count(); }
    bool settled(int id) const { return search_.settled(id); }
    bool settled(Cell p) const { return settled(shape_.id(p)); }
    bool reached(int id) const { return search_.reached(id); }
    bool reached(Cell p) const { return reached(shape_.id(p)); }
    Cost distance(int id) const { return search_.distance(id); }
    Cost distance(Cell p) const { return distance(shape_.id(p)); }
    int parent(int id) const { return search_.parent(id); }
    int parent(Cell p) const { return parent(shape_.id(p)); }
    int root(int id) const { return search_.root(id); }
    int root(Cell p) const { return root(shape_.id(p)); }
    std::vector<int> path_to(int id) const { return search_.path_to(id); }
    std::vector<int> path_to(Cell p) const { return path_to(shape_.id(p)); }
    std::vector<Cell> cell_path_to(int id) const {
        const auto path = path_to(id);
        std::vector<Cell> cells;
        cells.reserve(path.size());
        for (int v : path) cells.push_back(shape_.coord_unchecked(v));
        return cells;
    }
    std::vector<Cell> cell_path_to(Cell p) const { return cell_path_to(shape_.id(p)); }
    std::string directions_to(int id) const {
        const auto path = path_to(id);
        std::string result;
        if (!path.empty()) result.reserve(path.size() - 1);
        for (std::size_t i = 1; i < path.size(); ++i) {
            const auto a = shape_.coord_unchecked(path[i - 1]);
            const auto b = shape_.coord_unchecked(path[i]);
            result += b.row < a.row ? 'U' : b.col > a.col ? 'R' : b.row > a.row ? 'D' : 'L';
        }
        return result;
    }
    std::string directions_to(Cell p) const { return directions_to(shape_.id(p)); }

private:
    // 形状確認は探索開始時に一度だけ行う。異なる形状は従来の通行判定を使う。
    template <class CanStep, class Run>
    void with_step_expander(CanStep& can_step, Run&& run) {
        if constexpr (std::is_same<std::decay_t<CanStep>, GridMoves4>::value) {
            if (can_step.shape().height() == shape_.height() &&
                can_step.shape().width() == shape_.width()) {
                auto expand = [&](int from, auto&& emit) {
                    can_step.for_each_neighbor_unchecked(from, std::forward<decltype(emit)>(emit));
                };
                run(expand);
                return;
            }
        }
        auto expand = [&](int from, auto&& emit) {
            shape_.for_each_neighbor4_unchecked(from, [&](int to) {
                if (can_step(from, to)) emit(to);
            });
        };
        run(expand);
    }

    template <class Sources, class CanStep, class EdgeCost>
    void bfs_checked_cost(const Sources& sources, CanStep& can_step,
                          EdgeCost& edge_cost, Options options) {
        with_step_expander(can_step, [&](auto&& neighbors) {
            auto expand = [&](int from, auto&& emit) {
                neighbors(from, [&](int to) {
                    const auto cost = edge_cost(from, to);
                    static_assert(std::is_arithmetic<decltype(cost)>::value,
                                  "edge cost must be arithmetic");
                    // 変換で1へ丸められる値も拒否し、渡された費用を黙って無視しない。
                    if (cost != 1) throw std::invalid_argument("BFS edge cost must equal one");
                    emit(to);
                });
            };
            search_.bfs_grid(source_ids(sources), expand, options);
        });
    }

    // 設定の組合せに誤りがあれば、前回の探索結果を変える前に拒否する。
    static Options checked_run_options(const RunOptions& options) {
        switch (options.algorithm) {
        case SearchAlgorithm::Bfs:
        case SearchAlgorithm::ZeroOneBfs:
        case SearchAlgorithm::Dijkstra:
            break;
        default:
            throw std::invalid_argument("invalid search algorithm");
        }
        if (options.noise) {
            if (options.algorithm != SearchAlgorithm::Dijkstra) {
                throw std::invalid_argument("edge noise requires Dijkstra");
            }
            if constexpr (!std::is_floating_point<Cost>::value) {
                throw std::invalid_argument("edge noise requires floating point Cost");
            }
            const auto& noise = *options.noise;
            (void)EdgeNoise(noise.amplitude, noise.seed, noise.symmetric);
        }
        Options result;
        result.goal = options.goal;
        result.max_distance = options.max_distance;
        result.tie_seed = options.tie_seed;
        return result;
    }

    int cell_id(int id) const { return id; }
    int cell_id(Cell p) const { return shape_.id(p); }
    int source_ids(int id) const { return id; }
    int source_ids(Cell p) const { return shape_.id(p); }
    const std::vector<int>& source_ids(const std::vector<int>& ids) const { return ids; }
    const std::initializer_list<int>& source_ids(const std::initializer_list<int>& ids) const { return ids; }
    std::vector<int> source_ids(const std::vector<Cell>& cells) const {
        std::vector<int> ids;
        ids.reserve(cells.size());
        for (Cell p : cells) ids.push_back(shape_.id(p));
        return ids;
    }

    GridShape shape_;
    ShortestPath<Cost> search_;
};

template <class Cost>
void swap(GridSearch<Cost>& a, GridSearch<Cost>& b) noexcept { a.swap(b); }

}  // 名前空間 ahc
#endif  // AHC_GRID_PATH_HPP
