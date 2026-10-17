// グリッドライブラリの単一ファイル版。C++17・標準ライブラリのみ。
// このファイルだけをコピー、または解答コードの先頭へ貼り付けて使える。
// 生成元: template/src/ の6ヘッダ。更新: python3 template/amalgamate.py
// 直接編集せず生成元を変更する。実装コメント・各ヘッダのガードを保持する。
#ifndef AHC_GRID_SINGLE_INCLUDE_HPP
#define AHC_GRID_SINGLE_INCLUDE_HPP

// ===== grid.hpp =====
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

// ===== grid_ops.hpp =====
#ifndef AHC_GRID_OPS_HPP
#define AHC_GRID_OPS_HPP

#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace ahc {

// 半開区間の矩形：[top, bottom) × [left, right)。
struct Rect {
    int top = 0;
    int left = 0;
    int bottom = 0;
    int right = 0;
};

inline Rect full_rect(const GridShape& shape) noexcept {
    return {0, 0, shape.height(), shape.width()};
}

namespace grid_ops_detail {

inline void check_rect(const GridShape& shape, Rect rect) {
    if (rect.top < 0 || rect.left < 0 || rect.bottom < rect.top ||
        rect.right < rect.left || rect.bottom > shape.height() ||
        rect.right > shape.width()) {
        throw std::out_of_range("rectangle is outside the grid or reversed");
    }
}

inline GridShape padded_shape(const GridShape& shape) {
    const int limit = std::numeric_limits<int>::max();
    if (shape.height() == limit || shape.width() == limit) {
        throw std::length_error("padded grid dimension exceeds INT_MAX");
    }
    return GridShape(shape.height() + 1, shape.width() + 1);
}

template <class Sum>
constexpr bool supported_sum =
    (std::is_integral<Sum>::value && std::is_signed<Sum>::value) ||
    std::is_floating_point<Sum>::value;

}  // 名前空間 grid_ops_detail

template <class T>
Grid<T> transpose(const Grid<T>& source) {
    Grid<T> result(source.width(), source.height());
    if (source.empty()) return result;
    for (int row = 0; row < source.height(); ++row) {
        for (int col = 0; col < source.width(); ++col) {
            result(col, row) = source(row, col);
        }
    }
    return result;
}

// 回転数が正なら時計回り、負なら反時計回り。
template <class T>
Grid<T> rotate_cw(const Grid<T>& source, int turns = 1) {
    const int normalized = (turns % 4 + 4) % 4;
    if (normalized == 0) {
        return source;
    }
    const bool swaps_axes = normalized % 2 != 0;
    Grid<T> result(swaps_axes ? source.width() : source.height(),
                   swaps_axes ? source.height() : source.width());
    if (source.empty()) return result;
    for (int row = 0; row < source.height(); ++row) {
        for (int col = 0; col < source.width(); ++col) {
            if (normalized == 1) {
                result(col, source.height() - 1 - row) = source(row, col);
            } else if (normalized == 2) {
                result(source.height() - 1 - row, source.width() - 1 - col) =
                    source(row, col);
            } else {
                result(source.width() - 1 - col, row) = source(row, col);
            }
        }
    }
    return result;
}

// horizontal は左右反転、vertical は上下反転。
template <class T>
Grid<T> flip_horizontal(const Grid<T>& source) {
    Grid<T> result(source.height(), source.width());
    if (source.empty()) return result;
    for (int row = 0; row < source.height(); ++row) {
        for (int col = 0; col < source.width(); ++col) {
            result(row, source.width() - 1 - col) = source(row, col);
        }
    }
    return result;
}

template <class T>
Grid<T> flip_vertical(const Grid<T>& source) {
    Grid<T> result(source.height(), source.width());
    if (source.empty()) return result;
    for (int row = 0; row < source.height(); ++row) {
        for (int col = 0; col < source.width(); ++col) {
            result(source.height() - 1 - row, col) = source(row, col);
        }
    }
    return result;
}

template <class T>
Grid<T> crop(const Grid<T>& source, Rect rect) {
    grid_ops_detail::check_rect(source.shape(), rect);
    Grid<T> result(rect.bottom - rect.top, rect.right - rect.left);
    if (result.empty()) return result;
    for (int row = 0; row < result.height(); ++row) {
        for (int col = 0; col < result.width(); ++col) {
            result(row, col) = source(rect.top + row, rect.left + col);
        }
    }
    return result;
}

template <class T>
void fill_rect(Grid<T>& grid, Rect rect, const T& value) {
    grid_ops_detail::check_rect(grid.shape(), rect);
    if (rect.top == rect.bottom || rect.left == rect.right) return;
    for (int row = rect.top; row < rect.bottom; ++row) {
        for (int col = rect.left; col < rect.right; ++col) {
            grid(row, col) = value;
        }
    }
}

// 自己貼り付けで範囲が重なる場合も、呼び出し前のコピー元を読み取る。
// 貼り付け先を変更する前に、すべての範囲を検査する。
template <class T>
void paste(const Grid<T>& source, Rect rect, Grid<T>& destination, Cell origin) {
    grid_ops_detail::check_rect(source.shape(), rect);
    const int height = rect.bottom - rect.top;
    const int width = rect.right - rect.left;
    if (height > destination.height() || width > destination.width() ||
        origin.row < 0 || origin.col < 0 ||
        origin.row > destination.height() - height ||
        origin.col > destination.width() - width) {
        throw std::out_of_range("pasted rectangle is outside the destination");
    }
    if (height == 0 || width == 0) {
        return;
    }
    if (std::addressof(source) == std::addressof(destination)) {
        if (origin.row == rect.top && origin.col == rect.left) {
            return;
        }
        const Grid<T> snapshot = crop(source, rect);
        paste(snapshot, full_rect(snapshot.shape()), destination, origin);
        return;
    }
    for (int row = 0; row < height; ++row) {
        for (int col = 0; col < width; ++col) {
            destination(origin.row + row, origin.col + col) =
                source(rect.top + row, rect.left + col);
        }
    }
}

template <class T>
void paste(const Grid<T>& source, Grid<T>& destination, Cell origin) {
    paste(source, full_rect(source.shape()), destination, origin);
}

// 作成時点の値を保持する。型変換と中間の計算結果はすべて Sum に収めること。
template <class Sum = std::int64_t>
class PrefixSum2D {
    static_assert(grid_ops_detail::supported_sum<Sum>,
                  "Sum must be a signed integer or floating-point type");

public:
    PrefixSum2D() = default;

    template <class T>
    explicit PrefixSum2D(const Grid<T>& grid)
        : shape_(grid.shape()),
          prefix_(grid_ops_detail::padded_shape(shape_), Sum{}) {
        for (int row = 0; row < grid.height(); ++row) {
            Sum row_sum{};
            for (int col = 0; col < grid.width(); ++col) {
                row_sum += static_cast<Sum>(grid(row, col));
                prefix_(row + 1, col + 1) = prefix_(row, col + 1) + row_sum;
            }
        }
    }

    PrefixSum2D(const PrefixSum2D&) = default;
    PrefixSum2D& operator=(const PrefixSum2D& other) {
        if (this != &other) {
            prefix_ = other.prefix_;
            shape_ = other.shape_;
        }
        return *this;
    }
    PrefixSum2D(PrefixSum2D&& other) noexcept
        : shape_(other.shape_), prefix_(std::move(other.prefix_)) {
        other.shape_ = GridShape{};
    }
    PrefixSum2D& operator=(PrefixSum2D&& other) noexcept {
        if (this != &other) {
            prefix_ = std::move(other.prefix_);
            shape_ = other.shape_;
            other.shape_ = GridShape{};
        }
        return *this;
    }

    const GridShape& shape() const noexcept { return shape_; }

    Sum sum(Rect rect) const {
        grid_ops_detail::check_rect(shape_, rect);
        if (rect.top == rect.bottom || rect.left == rect.right) {
            return Sum{};
        }
        return ((prefix_(rect.bottom, rect.right) -
                 prefix_(rect.top, rect.right)) -
                prefix_(rect.bottom, rect.left)) +
               prefix_(rect.top, rect.left);
    }

private:
    GridShape shape_;
    Grid<Sum> prefix_;
};

// 矩形への加算をまとめて処理する。materialize() 後も未適用の更新を保持する。
template <class Sum = std::int64_t>
class GridDifference2D {
    static_assert(grid_ops_detail::supported_sum<Sum>,
                  "Sum must be a signed integer or floating-point type");

public:
    GridDifference2D() = default;
    explicit GridDifference2D(GridShape shape)
        : shape_(shape), difference_(grid_ops_detail::padded_shape(shape), Sum{}) {}
    GridDifference2D(int height, int width)
        : GridDifference2D(GridShape(height, width)) {}

    GridDifference2D(const GridDifference2D&) = default;
    GridDifference2D& operator=(const GridDifference2D& other) {
        if (this != &other) {
            difference_ = other.difference_;
            shape_ = other.shape_;
        }
        return *this;
    }
    GridDifference2D(GridDifference2D&& other) noexcept
        : shape_(other.shape_), difference_(std::move(other.difference_)) {
        other.shape_ = GridShape{};
    }
    GridDifference2D& operator=(GridDifference2D&& other) noexcept {
        if (this != &other) {
            difference_ = std::move(other.difference_);
            shape_ = other.shape_;
            other.shape_ = GridShape{};
        }
        return *this;
    }

    const GridShape& shape() const noexcept { return shape_; }

    void add(Rect rect, Sum delta) {
        grid_ops_detail::check_rect(shape_, rect);
        if (rect.top == rect.bottom || rect.left == rect.right) {
            return;
        }
        difference_(rect.top, rect.left) += delta;
        difference_(rect.top, rect.right) -= delta;
        difference_(rect.bottom, rect.left) -= delta;
        difference_(rect.bottom, rect.right) += delta;
    }

    Grid<Sum> materialize() const {
        Grid<Sum> result(shape_, Sum{});
        if (result.empty()) return result;
        for (int row = 0; row < shape_.height(); ++row) {
            Sum row_sum{};
            for (int col = 0; col < shape_.width(); ++col) {
                row_sum += difference_(row, col);
                result(row, col) = row_sum;
                if (row > 0) {
                    result(row, col) += result(row - 1, col);
                }
            }
        }
        return result;
    }

    void clear() { difference_.fill(Sum{}); }

private:
    GridShape shape_;
    Grid<Sum> difference_;
};

}  // 名前空間 ahc

#endif  // AHC_GRID_OPS_HPP

// ===== grid_search.hpp =====
#ifndef AHC_GRID_SEARCH_HPP
#define AHC_GRID_SEARCH_HPP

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

// ===== shortest_path.hpp =====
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

// ===== search_noise.hpp =====
#ifndef AHC_SEARCH_NOISE_HPP
#define AHC_SEARCH_NOISE_HPP

#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace ahc {

// seed と辺の両端だけで決まる非負ノイズ。呼び出し順や回数に依存しない。
// 同じ探索中は値を固定し、別の経路候補を作るときに seed を変える。
class EdgeNoise {
public:
    explicit EdgeNoise(double amplitude, std::uint64_t seed, bool symmetric = false)
        : amplitude_(amplitude), seed_(seed), symmetric_(symmetric) {
        if (!std::isfinite(amplitude) || amplitude < 0.0) {
            throw std::invalid_argument("noise amplitude must be nonnegative and finite");
        }
    }

    double operator()(int from, int to) const noexcept {
        if (amplitude_ == 0.0) return 0.0;
        if (symmetric_ && from > to) std::swap(from, to);
        const auto a = static_cast<std::uint32_t>(from);
        const auto b = static_cast<std::uint32_t>(to);
        const std::uint64_t edge = (static_cast<std::uint64_t>(a) << 32) | b;
        const std::uint64_t bits = mix(edge ^ mix(seed_));
        // 上位53ビットを [0, 1) へ写す。厳密な独立性や暗号学的性質は保証しない。
        const double unit = static_cast<double>(bits >> 11) * 0x1.0p-53;
        return amplitude_ * unit;
    }

    double amplitude() const noexcept { return amplitude_; }
    std::uint64_t seed() const noexcept { return seed_; }
    bool symmetric() const noexcept { return symmetric_; }

private:
    static std::uint64_t mix(std::uint64_t value) noexcept {
        value += UINT64_C(0x9e3779b97f4a7c15);
        value = (value ^ (value >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
        value = (value ^ (value >> 27)) * UINT64_C(0x94d049bb133111eb);
        return value ^ (value >> 31);
    }

    double amplitude_;
    std::uint64_t seed_;
    bool symmetric_;
};

namespace search_noise_detail {

template <class Value>
double add_noise(Value value, double noise) {
    static_assert(std::is_arithmetic<Value>::value, "edge cost must be arithmetic");
    const long double wide = static_cast<long double>(value);
    if (!std::isfinite(wide) || wide < 0.0L) {
        throw std::invalid_argument("base edge cost must be nonnegative and finite");
    }
    if (wide > static_cast<long double>(std::numeric_limits<double>::max())) {
        throw std::overflow_error("base edge cost does not fit double");
    }
    // 整数費用も double に変換するため、大きい整数の厳密性は保証しない。
    const double result = static_cast<double>(value) + noise;
    if (!std::isfinite(result)) {
        throw std::overflow_error("noisy edge cost overflow");
    }
    return result;
}

template <class EdgeCost>
class NoisyEdgeCost {
public:
    NoisyEdgeCost(EdgeCost edge_cost, EdgeNoise noise)
        : edge_cost_(std::move(edge_cost)), noise_(noise) {}

    double operator()(int from, int to) {
        return add_noise(std::invoke(edge_cost_, from, to), noise_(from, to));
    }

    template <class F = EdgeCost,
              std::enable_if_t<std::is_invocable<const F&, int, int>::value, int> = 0>
    double operator()(int from, int to) const {
        return add_noise(std::invoke(edge_cost_, from, to), noise_(from, to));
    }

private:
    EdgeCost edge_cost_;
    EdgeNoise noise_;
};

}  // 名前空間 search_noise_detail

// 基礎費用へ [0, amplitude] の固定ノイズを加えた double 費用を返す。
// 元の費用だけの最短路は保証しない。同距離だけを乱択する用途とは分けて使う。
// コールバックは値で保持する。参照キャプチャ先の寿命と費用の不変性は利用者が守る。
template <class EdgeCost>
auto with_edge_noise(EdgeCost edge_cost, double amplitude, std::uint64_t seed,
                     bool symmetric = false) {
    return search_noise_detail::NoisyEdgeCost<EdgeCost>(
        std::move(edge_cost), EdgeNoise(amplitude, seed, symmetric));
}

}  // 名前空間 ahc

#endif  // AHC_SEARCH_NOISE_HPP

// ===== grid_path.hpp =====
#ifndef AHC_GRID_PATH_HPP
#define AHC_GRID_PATH_HPP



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

#endif  // AHC_GRID_SINGLE_INCLUDE_HPP
