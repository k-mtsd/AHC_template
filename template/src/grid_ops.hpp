#ifndef AHC_GRID_OPS_HPP
#define AHC_GRID_OPS_HPP

#include "grid.hpp"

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
