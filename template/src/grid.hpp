#ifndef AHC_GRID_HPP
#define AHC_GRID_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ahc {

static_assert(std::numeric_limits<int>::digits == 31, "grid requires a 32-bit int");

struct Cell {
    int row = 0;
    int col = 0;
};

constexpr bool operator==(Cell a, Cell b) noexcept {
    return a.row == b.row && a.col == b.col;
}
constexpr bool operator!=(Cell a, Cell b) noexcept { return !(a == b); }
constexpr bool operator<(Cell a, Cell b) noexcept {
    return a.row < b.row || (a.row == b.row && a.col < b.col);
}
constexpr std::int64_t manhattan(Cell a, Cell b) noexcept {
    const auto dr = static_cast<std::int64_t>(a.row) - b.row;
    const auto dc = static_cast<std::int64_t>(a.col) - b.col;
    return (dr < 0 ? -dr : dr) + (dc < 0 ? -dc : dc);
}
constexpr std::int64_t chebyshev(Cell a, Cell b) noexcept {
    const auto dr = static_cast<std::int64_t>(a.row) - b.row;
    const auto dc = static_cast<std::int64_t>(a.col) - b.col;
    const auto ar = dr < 0 ? -dr : dr;
    const auto ac = dc < 0 ? -dc : dc;
    return ar < ac ? ac : ar;
}

// 上から時計回りの順序。座標は（行、列）。
enum class Dir4 { Up = 0, Right = 1, Down = 2, Left = 3 };

namespace grid_detail {
constexpr int direction_index(Dir4 d) {
    const int i = static_cast<int>(d);
    if (i < 0 || i >= 4) throw std::invalid_argument("invalid Dir4");
    return i;
}
}  // 名前空間 grid_detail

constexpr Cell delta(Dir4 d) {
    constexpr Cell steps[] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    return steps[grid_detail::direction_index(d)];
}
constexpr Dir4 opposite(Dir4 d) {
    return static_cast<Dir4>((grid_detail::direction_index(d) + 2) % 4);
}
constexpr Dir4 turn_left(Dir4 d) {
    return static_cast<Dir4>((grid_detail::direction_index(d) + 3) % 4);
}
constexpr Dir4 turn_right(Dir4 d) {
    return static_cast<Dir4>((grid_detail::direction_index(d) + 1) % 4);
}
constexpr char direction_char(Dir4 d) {
    return "URDL"[grid_detail::direction_index(d)];
}
constexpr std::optional<Dir4> parse_direction(char c) noexcept {
    switch (c) {
        case 'U': return Dir4::Up;
        case 'R': return Dir4::Right;
        case 'D': return Dir4::Down;
        case 'L': return Dir4::Left;
        default: return std::nullopt;
    }
}

// ID を内部に保持するため、返した範囲は形状や作業領域の寿命に依存しない。
template <std::size_t N>
class NeighborList {
    static_assert(N > 0, "neighbor capacity must be positive");
public:
    const int* begin() const noexcept { return values_.data(); }
    const int* end() const noexcept { return values_.data() + count_; }
    std::size_t size() const noexcept { return count_; }
    bool empty() const noexcept { return count_ == 0; }
    int operator[](std::size_t i) const noexcept {
        assert(i < count_);
        return values_[i];
    }

private:
    friend class GridShape;
    void push_back(int id) noexcept {
        assert(count_ < N);
        values_[count_++] = id;
    }
    std::array<int, N> values_{};
    std::size_t count_ = 0;
};

class GridShape {
public:
    explicit GridShape(int height = 0, int width = 0)
        : height_(height), width_(width) {
        if (height < 0 || width < 0) {
            throw std::invalid_argument("negative grid dimension");
        }
        const auto area = static_cast<std::int64_t>(height) * width;
        if (area > std::numeric_limits<int>::max()) {
            throw std::length_error("grid IDs exceed int range");
        }
        size_ = static_cast<int>(area);
    }

    int height() const noexcept { return height_; }
    int width() const noexcept { return width_; }
    int size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    bool contains(int row, int col) const noexcept {
        return 0 <= row && row < height_ && 0 <= col && col < width_;
    }
    bool contains(Cell p) const noexcept { return contains(p.row, p.col); }
    bool contains_id(int id) const noexcept { return 0 <= id && id < size_; }

    int id(int row, int col) const {
        if (!contains(row, col)) throw std::out_of_range("grid coordinate");
        return row * width_ + col;
    }
    int id(Cell p) const { return id(p.row, p.col); }
    Cell coord(int id) const {
        check_id(id);
        return {id / width_, id % width_};
    }
    int id_unchecked(int row, int col) const noexcept {
        assert(contains(row, col));
        return row * width_ + col;
    }
    int id_unchecked(Cell p) const noexcept { return id_unchecked(p.row, p.col); }
    Cell coord_unchecked(int id) const noexcept {
        assert(contains_id(id));
        return {id / width_, id % width_};
    }

    NeighborList<4> neighbors4(int id) const {
        check_id(id);
        return neighbors4_unchecked(id);
    }
    NeighborList<4> neighbors4_unchecked(int id) const noexcept {
        assert(contains_id(id));
        NeighborList<4> out;
        const int col = id % width_;
        if (id >= width_) out.push_back(id - width_);
        if (col + 1 < width_) out.push_back(id + 1);
        if (id < size_ - width_) out.push_back(id + width_);
        if (col > 0) out.push_back(id - 1);
        return out;
    }

    // 範囲オブジェクトを作らず、上・右・下・左の順で直接呼び出す。
    // コールバックの例外は伝播し、訪問済みセルを再度呼び出さない。
    template <class Visit>
    void for_each_neighbor4(int id, Visit&& visit) const {
        check_id(id);
        for_each_neighbor4_unchecked(id, std::forward<Visit>(visit));
    }
    template <class Visit>
    void for_each_neighbor4_unchecked(int id, Visit&& visit) const {
        assert(contains_id(id));
        const int col = id % width_;
        if (id >= width_) visit(id - width_);
        if (col + 1 < width_) visit(id + 1);
        if (id < size_ - width_) visit(id + width_);
        if (col > 0) visit(id - 1);
    }

    NeighborList<8> neighbors8(int id) const {
        check_id(id);
        return neighbors8_unchecked(id);
    }
    NeighborList<8> neighbors8_unchecked(int id) const noexcept {
        assert(contains_id(id));
        NeighborList<8> out;
        const int col = id % width_;
        const bool up = id >= width_, down = id < size_ - width_;
        const bool left = col > 0, right = col + 1 < width_;
        if (up) out.push_back(id - width_);
        if (up && right) out.push_back(id - width_ + 1);
        if (right) out.push_back(id + 1);
        if (down && right) out.push_back(id + width_ + 1);
        if (down) out.push_back(id + width_);
        if (down && left) out.push_back(id + width_ - 1);
        if (left) out.push_back(id - 1);
        if (up && left) out.push_back(id - width_ - 1);
        return out;
    }

    std::optional<int> step(int start, Dir4 d) const {
        const Cell p = coord(start), v = delta(d);
        const Cell q{p.row + v.row, p.col + v.col};
        if (!contains(q)) return std::nullopt;
        return id_unchecked(q);
    }
    Cell wrap(Cell p) const {
        if (empty()) throw std::invalid_argument("cannot wrap an empty grid");
        int row = p.row % height_, col = p.col % width_;
        if (row < 0) row += height_;
        if (col < 0) col += width_;
        return {row, col};
    }
    int wrapped_step(int start, Dir4 d) const {
        const Cell p = coord(start), v = delta(d);
        return id_unchecked(wrap({p.row + v.row, p.col + v.col}));
    }

    // 始点は含めない。visit(id) が false を返したセルで走査を止める。
    template <class Visit>
    void for_each_ray(int start, Dir4 d, Visit&& visit) const {
        Cell p = coord(start);
        const Cell v = delta(d);
        for (;;) {
            p.row += v.row;
            p.col += v.col;
            if (!contains(p)) return;
            if (!visit(id_unchecked(p))) return;
        }
    }

private:
    void check_id(int id) const {
        if (!contains_id(id)) throw std::out_of_range("grid ID");
    }
    int height_ = 0, width_ = 0, size_ = 0;
};

template <class T>
class Grid {
    static_assert(!std::is_same<T, bool>::value,
                  "Grid<bool> is unsupported; use Grid<uint8_t> for flags");
public:
    using value_type = T;
    using iterator = typename std::vector<T>::iterator;
    using const_iterator = typename std::vector<T>::const_iterator;

    Grid() = default;
    Grid(int height, int width, const T& value = T{})
        : Grid(GridShape(height, width), value) {}
    explicit Grid(GridShape shape, const T& value = T{})
        : shape_(shape), values_(static_cast<std::size_t>(shape.size()), value) {}
    Grid(const Grid&) = default;
    Grid& operator=(const Grid& other) {
        if (this != &other) {
            Grid copy(other);
            swap(copy);
        }
        return *this;
    }
    Grid(Grid&& other) noexcept
        : shape_(other.shape_), values_(std::move(other.values_)) {
        other.shape_ = GridShape();
        other.values_.clear();
    }
    Grid& operator=(Grid&& other) noexcept {
        if (this != &other) {
            shape_ = other.shape_;
            values_ = std::move(other.values_);
            other.shape_ = GridShape();
            other.values_.clear();
        }
        return *this;
    }

    const GridShape& shape() const noexcept { return shape_; }
    int height() const noexcept { return shape_.height(); }
    int width() const noexcept { return shape_.width(); }
    int size() const noexcept { return shape_.size(); }
    bool empty() const noexcept { return shape_.empty(); }
    bool contains(Cell p) const noexcept { return shape_.contains(p); }
    bool contains(int row, int col) const noexcept { return shape_.contains(row, col); }

    T& operator[](int id) noexcept {
        assert(shape_.contains_id(id));
        return values_[static_cast<std::size_t>(id)];
    }
    const T& operator[](int id) const noexcept {
        assert(shape_.contains_id(id));
        return values_[static_cast<std::size_t>(id)];
    }
    T& operator[](Cell p) noexcept { return (*this)[shape_.id_unchecked(p)]; }
    const T& operator[](Cell p) const noexcept { return (*this)[shape_.id_unchecked(p)]; }
    T& operator()(int row, int col) noexcept { return (*this)[Cell{row, col}]; }
    const T& operator()(int row, int col) const noexcept { return (*this)[Cell{row, col}]; }
    T& at(int id) {
        if (!shape_.contains_id(id)) throw std::out_of_range("grid ID");
        return values_[static_cast<std::size_t>(id)];
    }
    const T& at(int id) const {
        if (!shape_.contains_id(id)) throw std::out_of_range("grid ID");
        return values_[static_cast<std::size_t>(id)];
    }
    T& at(Cell p) { return at(shape_.id(p)); }
    const T& at(Cell p) const { return at(shape_.id(p)); }
    T& at(int row, int col) { return at(Cell{row, col}); }
    const T& at(int row, int col) const { return at(Cell{row, col}); }

    T* data() noexcept { return values_.data(); }
    const T* data() const noexcept { return values_.data(); }
    iterator begin() noexcept { return values_.begin(); }
    iterator end() noexcept { return values_.end(); }
    const_iterator begin() const noexcept { return values_.begin(); }
    const_iterator end() const noexcept { return values_.end(); }
    const_iterator cbegin() const noexcept { return values_.cbegin(); }
    const_iterator cend() const noexcept { return values_.cend(); }
    void fill(const T& value) { std::fill(begin(), end(), value); }
    void reset(int height, int width, const T& value = T{}) {
        Grid fresh(height, width, value);
        swap(fresh);
    }
    void swap(Grid& other) noexcept {
        using std::swap;
        swap(shape_, other.shape_);
        values_.swap(other.values_);
    }
    friend void swap(Grid& a, Grid& b) noexcept { a.swap(b); }

private:
    GridShape shape_;
    std::vector<T> values_;
};

inline Grid<char> from_strings(const std::vector<std::string>& rows) {
    const auto max_id = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (rows.size() > max_id || (!rows.empty() && rows.front().size() > max_id)) {
        throw std::length_error("grid dimensions exceed int range");
    }
    const int height = static_cast<int>(rows.size());
    const int width = rows.empty() ? 0 : static_cast<int>(rows.front().size());
    for (const auto& row : rows) {
        if (row.size() != static_cast<std::size_t>(width)) {
            throw std::invalid_argument("ragged grid rows");
        }
    }
    Grid<char> out(height, width);
    auto next = out.begin();
    for (const auto& row : rows) next = std::copy(row.begin(), row.end(), next);
    return out;
}

inline std::vector<std::string> to_strings(const Grid<char>& grid) {
    std::vector<std::string> rows(static_cast<std::size_t>(grid.height()));
    for (int r = 0; r < grid.height(); ++r) {
        rows[r].resize(static_cast<std::size_t>(grid.width()));
        for (int c = 0; c < grid.width(); ++c) rows[r][c] = grid(r, c);
    }
    return rows;
}

}  // 名前空間 ahc
#endif  // AHC_GRID_HPP
