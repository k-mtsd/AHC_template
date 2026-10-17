#ifndef AHC_SHORTEST_PATH_HPP
#define AHC_SHORTEST_PATH_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace ahc {

// goal は確定時に終了する。上限と同点乱択は、どの探索にも指定できる。
template <class Cost = std::int64_t>
struct SearchOptions {
    std::optional<int> goal;
    std::optional<Cost> max_distance;
    std::optional<std::uint64_t> tie_seed;
};

template <class Cost = std::int64_t>
struct SearchStart {
    int vertex;
    Cost cost;
};

// 頂点 ID は [0, vertex_count)。盤面、向き付き状態、時刻付き状態にも使える。
// expand(from, emit) は遷移を emit(to[, cost]) で列挙する。
// 探索中のグラフと費用は不変にする。同じ workspace の再入呼び出しはできない。
template <class Cost = std::int64_t>
class ShortestPath {
    static_assert((std::is_integral<Cost>::value && std::is_signed<Cost>::value) ||
                      std::is_floating_point<Cost>::value,
                  "ShortestPath: Cost must be a signed integer or floating point type");

    enum class Algorithm { bfs, zero_one, dijkstra };
    struct Edge { int to; Cost cost; std::uint64_t tie; };
    struct EdgeEarlier {
        bool operator()(const Edge& a, const Edge& b) const noexcept {
            if (a.tie != b.tie) return a.tie < b.tie;
            if (a.to != b.to) return a.to < b.to;
            return a.cost < b.cost;
        }
    };
    struct QueueEntry { int vertex; Cost distance; };
    struct HeapEntry {
        int vertex;
        Cost distance;
        std::uint64_t tie;
        std::size_t sequence;
    };
    struct HeapLater {
        bool operator()(const HeapEntry& a, const HeapEntry& b) const noexcept {
            if (a.distance != b.distance) return a.distance > b.distance;
            if (a.tie != b.tie) return a.tie > b.tie;
            return a.sequence > b.sequence;
        }
    };

public:
    explicit ShortestPath(int vertex_count = 0)
        : distance_(checked_size(vertex_count), Cost(-1)),
          parent_(distance_.size(), -1), root_(distance_.size(), -1),
          stamp_(distance_.size(), 0) {}

    ShortestPath(const ShortestPath&) = default;
    ShortestPath(ShortestPath&& other) noexcept : ShortestPath() { swap(other); }
    ShortestPath& operator=(ShortestPath other) noexcept {
        swap(other);
        return *this;
    }

    void swap(ShortestPath& other) noexcept {
        using std::swap;
        distance_.swap(other.distance_);
        parent_.swap(other.parent_);
        root_.swap(other.root_);
        stamp_.swap(other.stamp_);
        bfs_queue_.swap(other.bfs_queue_);
        ring_.swap(other.ring_);
        heap_.swap(other.heap_);
        edges_.swap(other.edges_);
        swap(ring_head_, other.ring_head_);
        swap(ring_size_, other.ring_size_);
        swap(sequence_, other.sequence_);
        swap(ready_, other.ready_);
        swap(exhausted_, other.exhausted_);
        swap(settled_count_, other.settled_count_);
        swap(generation_, other.generation_);
    }

    // 確保が失敗しても、元のサイズと結果を保持する。
    void reset(int vertex_count) {
        ShortestPath replacement(vertex_count);
        swap(replacement);
    }

    int vertex_count() const noexcept { return static_cast<int>(distance_.size()); }
    bool ready() const noexcept { return ready_; }
    bool exhausted() const { require_ready(); return exhausted_; }
    int settled_count() const { require_ready(); return settled_count_; }
    bool settled(int vertex) const { check_result_id(vertex); return is_settled(vertex); }
    bool reached(int vertex) const { return settled(vertex); }

    Cost distance(int vertex) const {
        check_final(vertex);
        return is_settled(vertex) ? distance_[vertex] : Cost(-1);
    }
    int parent(int vertex) const {
        check_final(vertex);
        return is_settled(vertex) ? parent_[vertex] : -1;
    }
    int root(int vertex) const {
        check_final(vertex);
        return is_settled(vertex) ? root_[vertex] : -1;
    }

    // 始点と終点を含む。確定していない頂点は、早期終了時には取得できない。
    std::vector<int> path_to(int vertex) const {
        check_final(vertex);
        std::vector<int> path;
        if (!is_settled(vertex)) return path;
        for (int at = vertex; at != -1; at = parent_[at]) path.push_back(at);
        std::reverse(path.begin(), path.end());
        return path;
    }

    template <class Expand>
    void bfs(int start, Expand&& expand, const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::bfs>(&start, &start + 1, expand, options);
    }
    template <class Expand>
    void bfs(const std::vector<int>& starts, Expand&& expand,
             const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::bfs>(starts.begin(), starts.end(), expand, options);
    }
    template <class Expand>
    void bfs(std::initializer_list<int> starts, Expand&& expand,
             const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::bfs>(starts.begin(), starts.end(), expand, options);
    }
    template <class Expand>
    void zero_one_bfs(int start, Expand&& expand, const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::zero_one>(&start, &start + 1, expand, options);
    }
    template <class Expand>
    void zero_one_bfs(const std::vector<int>& starts, Expand&& expand,
                      const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::zero_one>(starts.begin(), starts.end(), expand, options);
    }
    template <class Expand>
    void zero_one_bfs(std::initializer_list<int> starts, Expand&& expand,
                      const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::zero_one>(starts.begin(), starts.end(), expand, options);
    }
    template <class Expand>
    void dijkstra(int start, Expand&& expand, const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::dijkstra>(&start, &start + 1, expand, options);
    }
    template <class Expand>
    void dijkstra(const std::vector<int>& starts, Expand&& expand,
                  const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::dijkstra>(starts.begin(), starts.end(), expand, options);
    }
    template <class Expand>
    void dijkstra(std::initializer_list<int> starts, Expand&& expand,
                  const SearchOptions<Cost>& options = {}) {
        run_plain<Algorithm::dijkstra>(starts.begin(), starts.end(), expand, options);
    }

    // 始点ごとの初期費用を含む最小値を求める。同じ頂点の重複は最小費用を採る。
    template <class Expand>
    void dijkstra_from(const std::vector<SearchStart<Cost>>& starts, Expand&& expand,
                       const SearchOptions<Cost>& options = {}) {
        validate_options(options);
        for (const auto& start : starts) {
            check_vertex(start.vertex);
            (void)checked_cost(start.cost);
        }
        begin_run();
        for (const auto& start : starts) {
            if (!within_limit(start.cost, options)) continue;
            if (stamp_[start.vertex] != generation_) {
                // 同じ頂点の始点費用を先にまとめ、重複数だけヒープを増やさない。
                bfs_queue_.push_back(start.vertex);
                distance_[start.vertex] = start.cost;
                parent_[start.vertex] = -1;
                root_[start.vertex] = start.vertex;
                stamp_[start.vertex] = generation_;
            } else if (start.cost < distance_[start.vertex]) {
                distance_[start.vertex] = start.cost;
            }
        }
        for (int vertex : bfs_queue_) heap_push(vertex, distance_[vertex], options);
        run_loop<Algorithm::dijkstra>(expand, options);
    }

private:
    // GridSearch 自身が範囲内の4近傍だけを列挙する入口。利用者には公開しない。
    template <class> friend class GridSearch;

    template <Algorithm algorithm, class Sources, class Expand>
    void run_grid(const Sources& starts, Expand& expand, const SearchOptions<Cost>& options) {
        if constexpr (std::is_same<Sources, int>::value) {
            run_plain<algorithm, false>(&starts, &starts + 1, expand, options);
        } else {
            run_plain<algorithm, false>(starts.begin(), starts.end(), expand, options);
        }
    }
    template <class Sources, class Expand>
    void bfs_grid(const Sources& starts, Expand& expand, const SearchOptions<Cost>& options) {
        run_grid<Algorithm::bfs>(starts, expand, options);
    }
    template <class Sources, class Expand>
    void zero_one_bfs_grid(const Sources& starts, Expand& expand, const SearchOptions<Cost>& options) {
        run_grid<Algorithm::zero_one>(starts, expand, options);
    }
    template <class Sources, class Expand>
    void dijkstra_grid(const Sources& starts, Expand& expand, const SearchOptions<Cost>& options) {
        run_grid<Algorithm::dijkstra>(starts, expand, options);
    }

    static std::size_t checked_size(int count) {
        if (count < 0) throw std::invalid_argument("ShortestPath: negative vertex count");
        return static_cast<std::size_t>(count);
    }

    void check_vertex(int vertex) const {
        if (vertex < 0 || vertex >= vertex_count()) {
            throw std::out_of_range("ShortestPath: vertex outside graph");
        }
    }
    void require_ready() const {
        if (!ready_) throw std::logic_error("ShortestPath: no successful result");
    }
    void check_result_id(int vertex) const { require_ready(); check_vertex(vertex); }
    bool is_settled(int vertex) const noexcept {
        return stamp_[vertex] == (generation_ | 1u);
    }
    void check_final(int vertex) const {
        check_result_id(vertex);
        if (!is_settled(vertex) && !exhausted_) {
            throw std::logic_error("ShortestPath: vertex not settled before early exit");
        }
    }

    template <class Value>
    static Cost checked_cost(Value value) {
        static_assert(std::is_arithmetic<Value>::value, "ShortestPath: arithmetic cost required");
        if constexpr (std::is_floating_point<Value>::value) {
            if (!std::isfinite(value) || value < Value(0)) {
                throw std::invalid_argument("ShortestPath: cost must be finite and nonnegative");
            }
        } else if constexpr (std::is_signed<Value>::value) {
            if (value < 0) throw std::invalid_argument("ShortestPath: negative cost");
        }
        if constexpr (std::is_integral<Cost>::value) {
            if constexpr (std::is_floating_point<Value>::value) {
                // 最大値との比較では丸めで境界を越え得るので、2^digits を排他的上限にする。
                if (static_cast<long double>(value) >=
                    std::ldexp(1.0L, std::numeric_limits<Cost>::digits)) {
                    throw std::overflow_error("ShortestPath: cost outside representation");
                }
                if (std::trunc(value) != value) {
                    throw std::invalid_argument("ShortestPath: fractional cost for integer Cost");
                }
            } else if constexpr (std::numeric_limits<Value>::digits >
                                 std::numeric_limits<Cost>::digits) {
                if (value > static_cast<Value>(std::numeric_limits<Cost>::max())) {
                    throw std::overflow_error("ShortestPath: cost outside representation");
                }
            }
        } else {
            if (static_cast<long double>(value) >
                static_cast<long double>(std::numeric_limits<Cost>::max())) {
                throw std::overflow_error("ShortestPath: cost outside representation");
            }
        }
        const Cost result = static_cast<Cost>(value);
        if constexpr (std::is_floating_point<Cost>::value) {
            if (!std::isfinite(result)) {
                throw std::overflow_error("ShortestPath: nonfinite converted cost");
            }
        }
        return result;
    }

    static Cost checked_add(Cost a, Cost b) {
        if constexpr (std::is_integral<Cost>::value) {
            if (b > std::numeric_limits<Cost>::max() - a) {
                throw std::overflow_error("ShortestPath: distance overflow");
            }
        }
        const Cost result = a + b;
        if constexpr (std::is_floating_point<Cost>::value) {
            if (!std::isfinite(result)) throw std::overflow_error("ShortestPath: distance overflow");
        }
        return result;
    }

    void validate_options(const SearchOptions<Cost>& options) const {
        if (options.goal) check_vertex(*options.goal);
        if (options.max_distance) (void)checked_cost(*options.max_distance);
    }
    static bool within_limit(Cost distance, const SearchOptions<Cost>& options) {
        return !options.max_distance || distance <= *options.max_distance;
    }

    void begin_run() {
        // ここから後で例外になれば、途中結果を成功結果として公開しない。
        ready_ = false;
        exhausted_ = false;
        settled_count_ = 0;
        // 偶数の世代番号は仮距離、最下位ビットが 1 なら確定済み。
        // 未訪問の距離・親・根は読まず、前回の探索範囲によらず O(1) で再開する。
        generation_ += 2;
        if (generation_ == 0) {
            // 2^31 - 1 回の探索ごとにだけ全頂点の印を初期化する。
            std::fill(stamp_.begin(), stamp_.end(), 0);
            generation_ = 2;
        }
        bfs_queue_.clear();
        heap_.clear();
        edges_.clear();
        ring_head_ = ring_size_ = sequence_ = 0;
    }

    // 同点順位にだけ使う固定ハッシュ。乱数生成器の状態や呼び出し順に依存しない。
    static std::uint64_t mix(std::uint64_t value) noexcept {
        value += 0x9e3779b97f4a7c15ULL;
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
        return value ^ (value >> 31);
    }
    static std::uint64_t edge_key(std::uint64_t seed, int from, int to) noexcept {
        return mix(seed ^ (static_cast<std::uint64_t>(static_cast<unsigned>(from)) << 32) ^
                   static_cast<unsigned>(to));
    }

    void ring_push(QueueEntry entry, bool front) {
        if (ring_size_ == ring_.size()) {
            const std::size_t old_size = ring_.size();
            const std::size_t capacity = old_size == 0 ? 16 : old_size * 2;
            if (capacity < old_size || capacity > ring_.max_size()) {
                throw std::length_error("ShortestPath: queue capacity exceeded");
            }
            std::vector<QueueEntry> replacement(capacity);
            for (std::size_t i = 0; i < ring_size_; ++i) {
                replacement[i] = ring_[(ring_head_ + i) & (old_size - 1)];
            }
            ring_.swap(replacement);
            ring_head_ = 0;
        }
        if (front) {
            ring_head_ = ring_head_ == 0 ? ring_.size() - 1 : ring_head_ - 1;
            ring_[ring_head_] = entry;
        } else {
            ring_[(ring_head_ + ring_size_) & (ring_.size() - 1)] = entry;
        }
        ++ring_size_;
    }
    QueueEntry ring_pop() {
        const QueueEntry result = ring_[ring_head_];
        ring_head_ = (ring_head_ + 1) & (ring_.size() - 1);
        --ring_size_;
        return result;
    }
    void heap_push(int vertex, Cost distance, const SearchOptions<Cost>& options) {
        const std::uint64_t tie = options.tie_seed ? mix(*options.tie_seed ^
                                                        static_cast<unsigned>(vertex)) : 0;
        heap_.push_back({vertex, distance, tie, sequence_++});
        std::push_heap(heap_.begin(), heap_.end(), HeapLater{});
    }

    template <Algorithm algorithm>
    void initialize(int vertex, Cost cost, const SearchOptions<Cost>& options) {
        if (!within_limit(cost, options)) return;
        if (stamp_[vertex] == generation_ && distance_[vertex] <= cost) return;
        distance_[vertex] = cost;
        parent_[vertex] = -1;
        root_[vertex] = vertex;
        stamp_[vertex] = generation_;
        if constexpr (algorithm == Algorithm::bfs) bfs_queue_.push_back(vertex);
        if constexpr (algorithm == Algorithm::zero_one) ring_push({vertex, cost}, false);
        if constexpr (algorithm == Algorithm::dijkstra) heap_push(vertex, cost, options);
    }

    template <Algorithm algorithm, bool check_emitted_vertex = true, class Iterator, class Expand>
    void run_plain(Iterator first, Iterator last, Expand& expand,
                   const SearchOptions<Cost>& options) {
        validate_options(options);
        for (auto it = first; it != last; ++it) check_vertex(*it);
        begin_run();
        for (auto it = first; it != last; ++it) initialize<algorithm>(*it, Cost(0), options);
        if constexpr (algorithm != Algorithm::dijkstra) {
            // 単位費用の距離候補は高々 V。型で表せる場合だけ加算検査を省ける。
            // 目標は頂点ごとに調べ、辺ごとの上限・乱択分岐は開始時に分ける。
            if (!options.tie_seed && unit_distances_fit()) {
                if (options.max_distance) {
                    run_unit_loop<algorithm, check_emitted_vertex, true>(
                        expand, options.goal.value_or(-1), *options.max_distance);
                } else {
                    run_unit_loop<algorithm, check_emitted_vertex, false>(
                        expand, options.goal.value_or(-1), Cost(0));
                }
                return;
            }
        }
        run_loop<algorithm, check_emitted_vertex>(expand, options);
    }

    bool unit_distances_fit() const noexcept {
        if constexpr (std::numeric_limits<Cost>::max() >= std::numeric_limits<int>::max()) {
            return true;
        } else {
            return vertex_count() <= static_cast<int>(std::numeric_limits<Cost>::max());
        }
    }

    // 乱択なしのBFS/0-1 BFS。小さい距離型で V を表せなければ通常版を使う。
    // 上限の有無だけで分け、同じ内側ループで未使用の設定を毎辺調べない。
    template <Algorithm algorithm, bool check_emitted_vertex, bool limited, class Expand>
    void run_unit_loop(Expand& expand, int goal, Cost max_distance) {
        auto* const distance = distance_.data();
        auto* const parent = parent_.data();
        auto* const root = root_.data();
        auto* const stamp = stamp_.data();
        const std::uint32_t generation = generation_;
        const std::uint32_t settled_generation = generation | 1u;
        std::size_t head = 0;
        int count = 0;
        while (true) {
            int from;
            if constexpr (algorithm == Algorithm::bfs) {
                if (head == bfs_queue_.size()) break;
                from = bfs_queue_[head++];
            } else {
                if (ring_size_ == 0) break;
                const QueueEntry next = ring_pop();
                from = next.vertex;
                if (stamp[from] == settled_generation || distance[from] != next.distance) continue;
            }
            stamp[from] = settled_generation;
            ++count;
            if (from == goal) {
                settled_count_ = count;
                ready_ = true;
                return;
            }
            if constexpr (algorithm == Algorithm::bfs) {
                const Cost next_distance = distance[from] + Cost(1);
                if constexpr (limited) {
                    if (next_distance > max_distance) {
                        // 上限上でも列挙・費用callbackと不正IDの検査順を保持する。
                        expand(from, [this](int to) {
                            if constexpr (check_emitted_vertex) check_vertex(to);
                        });
                        continue;
                    }
                }
                const int from_root = root[from];
                expand(from, [=](int to) {
                    if constexpr (check_emitted_vertex) check_vertex(to);
                    // 印は周回時に全消去するため、現在の仮距離・確定印だけが世代以上。
                    if (stamp[to] >= generation) return;
                    distance[to] = next_distance;
                    parent[to] = from;
                    root[to] = from_root;
                    stamp[to] = generation;
                    bfs_queue_.push_back(to);
                });
            } else {
                const Cost from_distance = distance[from];
                const int from_root = root[from];
                expand(from, [=](int to, auto raw_cost) {
                    static_assert(std::is_arithmetic<decltype(raw_cost)>::value,
                                  "ShortestPath: arithmetic cost required");
                    if (raw_cost != 0 && raw_cost != 1) {
                        throw std::invalid_argument("ShortestPath: 0/1 BFS requires cost 0 or 1");
                    }
                    if constexpr (check_emitted_vertex) check_vertex(to);
                    if (stamp[to] == settled_generation) return;
                    const Cost cost = static_cast<Cost>(raw_cost);
                    const Cost candidate = from_distance + cost;
                    if constexpr (limited) {
                        if (candidate > max_distance) return;
                    }
                    if (stamp[to] == generation && distance[to] <= candidate) return;
                    distance[to] = candidate;
                    parent[to] = from;
                    root[to] = from_root;
                    stamp[to] = generation;
                    ring_push({to, candidate}, cost == 0);
                });
            }
        }
        settled_count_ = count;
        exhausted_ = true;
        ready_ = true;
    }

    template <Algorithm algorithm>
    void relax(int from, int to, Cost cost, const SearchOptions<Cost>& options) {
        // 確定済み頂点に向かう辺も検査するが、不要な加算はしない。
        const auto stamp = stamp_[to];
        if (stamp == (generation_ | 1u)) return;
        Cost candidate;
        if constexpr (std::is_integral<Cost>::value) {
            // 上限の外と分かる辺は加算せず捨て、不要な桁あふれを避ける。
            if (options.max_distance && cost > *options.max_distance - distance_[from]) return;
            candidate = checked_add(distance_[from], cost);
        } else {
            candidate = distance_[from] + cost;
            if (options.max_distance && candidate > *options.max_distance) return;
            if (!std::isfinite(candidate)) {
                throw std::overflow_error("ShortestPath: distance overflow");
            }
        }
        if (!within_limit(candidate, options)) return;
        if constexpr (algorithm == Algorithm::bfs) {
            // 全始点が距離0で、FIFOの最初の登録時に最短距離が決まる。
            // 既登録でも上の加算検査は残し、小さい Cost の桁あふれを見逃さない。
            if (stamp == generation_) return;
        } else {
            if (stamp == generation_ && distance_[to] <= candidate) return;
        }
        distance_[to] = candidate;
        parent_[to] = from;
        root_[to] = root_[from];
        stamp_[to] = generation_;
        if constexpr (algorithm == Algorithm::bfs) bfs_queue_.push_back(to);
        if constexpr (algorithm == Algorithm::zero_one) ring_push({to, candidate}, cost == 0);
        if constexpr (algorithm == Algorithm::dijkstra) heap_push(to, candidate, options);
    }

    template <Algorithm algorithm, bool check_emitted_vertex, class Expand>
    void expand_vertex(int from, Expand& expand, const SearchOptions<Cost>& options) {
        const auto accept = [&](int to, Cost cost) {
            if constexpr (check_emitted_vertex) check_vertex(to);
            if constexpr (algorithm != Algorithm::dijkstra) {
                if (options.tie_seed) {
                    // ID と費用の検査は済ませ、緩和されない辺の乱択処理を省く。
                    if (is_settled(to)) return;
                    edges_.push_back({to, cost, edge_key(*options.tie_seed, from, to)});
                    return;
                }
            }
            relax<algorithm>(from, to, cost, options);
        };
        if constexpr (algorithm == Algorithm::bfs) {
            edges_.clear();
            expand(from, [&](int to) { accept(to, Cost(1)); });
        } else {
            if constexpr (algorithm == Algorithm::zero_one) edges_.clear();
            expand(from, [&](int to, auto raw_cost) {
                if constexpr (algorithm == Algorithm::zero_one) {
                    // 変換で 0 / 1 に丸められる値も拒否する。
                    if (raw_cost != 0 && raw_cost != 1) {
                        throw std::invalid_argument("ShortestPath: 0/1 BFS requires cost 0 or 1");
                    }
                }
                const Cost cost = checked_cost(raw_cost);
                accept(to, cost);
            });
        }
        if constexpr (algorithm != Algorithm::dijkstra) {
            if (options.tie_seed) {
                const EdgeEarlier earlier;
                if (edges_.size() <= 4) {
                    // 4近傍では小さな挿入ソートで済ませる。キーは辺ごとに1回だけ計算する。
                    for (std::size_t i = 1; i < edges_.size(); ++i) {
                        const Edge edge = edges_[i];
                        std::size_t j = i;
                        while (j != 0 && earlier(edge, edges_[j - 1])) {
                            edges_[j] = edges_[j - 1];
                            --j;
                        }
                        edges_[j] = edge;
                    }
                } else {
                    std::sort(edges_.begin(), edges_.end(), earlier);
                }
                for (const Edge& edge : edges_) relax<algorithm>(from, edge.to, edge.cost, options);
            }
        }
    }

    template <Algorithm algorithm, bool check_emitted_vertex = true, class Expand>
    void run_loop(Expand& expand, const SearchOptions<Cost>& options) {
        std::size_t bfs_head = 0;
        while (true) {
            QueueEntry next{};
            if constexpr (algorithm == Algorithm::bfs) {
                if (bfs_head == bfs_queue_.size()) break;
                const int vertex = bfs_queue_[bfs_head++];
                next.vertex = vertex;
            } else if constexpr (algorithm == Algorithm::zero_one) {
                if (ring_size_ == 0) break;
                next = ring_pop();
            } else {
                if (heap_.empty()) break;
                std::pop_heap(heap_.begin(), heap_.end(), HeapLater{});
                next = {heap_.back().vertex, heap_.back().distance};
                heap_.pop_back();
            }
            const int from = next.vertex;
            if constexpr (algorithm != Algorithm::bfs) {
                // BFS は初回発見時にだけ登録するため、古い候補や重複が残らない。
                if (is_settled(from) || distance_[from] != next.distance) continue;
            }
            stamp_[from] = generation_ | 1u;
            ++settled_count_;
            if (options.goal && from == *options.goal) {
                ready_ = true;
                return;
            }
            expand_vertex<algorithm, check_emitted_vertex>(from, expand, options);
        }
        exhausted_ = true;
        ready_ = true;
    }

    std::vector<Cost> distance_;
    std::vector<int> parent_;
    std::vector<int> root_;
    std::vector<std::uint32_t> stamp_;
    std::vector<int> bfs_queue_;
    std::vector<QueueEntry> ring_;
    std::vector<HeapEntry> heap_;
    std::vector<Edge> edges_;
    std::size_t ring_head_ = 0;
    std::size_t ring_size_ = 0;
    std::size_t sequence_ = 0;
    bool ready_ = false;
    bool exhausted_ = false;
    int settled_count_ = 0;
    std::uint32_t generation_ = 0;
};

template <class Cost>
void swap(ShortestPath<Cost>& left, ShortestPath<Cost>& right) noexcept { left.swap(right); }

}  // 名前空間 ahc

#endif  // AHC_SHORTEST_PATH_HPP
