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
