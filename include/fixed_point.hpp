#pragma once
#include <cstdint>
#include <compare>
#include <concepts>
#include <type_traits>

namespace hft {

/**
 * @brief High-frequency trading safe fixed-point numeric type.
 * Eliminates all floating point operations to ensure deterministic, nanosecond latency
 * arithmetic for price levels.
 *
 * @tparam T Underlying integer type (e.g., uint32_t, uint64_t)
 * @tparam Scale Implied decimal places scale factor
 */
template <std::integral T, size_t Scale>
class FixedPoint {
public:
    constexpr FixedPoint() noexcept : value_(0) {}
    constexpr explicit FixedPoint(T raw_value) noexcept : value_(raw_value) {}

    // Expose raw network value (useful for direct wire injection/extraction)
    [[nodiscard]] constexpr T raw() const noexcept { return value_; }

    // Overload arithmetic operators securely without floating point logic
    [[nodiscard]] constexpr FixedPoint operator+(const FixedPoint& other) const noexcept {
        return FixedPoint(value_ + other.value_);
    }

    [[nodiscard]] constexpr FixedPoint operator-(const FixedPoint& other) const noexcept {
        return FixedPoint(value_ - other.value_);
    }

    constexpr FixedPoint& operator+=(const FixedPoint& other) noexcept {
        value_ += other.value_;
        return *this;
    }

    constexpr FixedPoint& operator-=(const FixedPoint& other) noexcept {
        value_ -= other.value_;
        return *this;
    }

    // Default C++20/C++23 three-way comparison operators
    [[nodiscard]] constexpr auto operator<=>(const FixedPoint& other) const noexcept = default;
    [[nodiscard]] constexpr bool operator==(const FixedPoint& other) const noexcept = default;

private:
    T value_;
};

// NASDAQ ITCH 5.0 explicitly encodes prices as a 4-byte integer with 4 implied decimal places.
using Price4 = FixedPoint<uint32_t, 10000>;

} // namespace hft
