#pragma once

#include <bits/stdc++.h>

// Q0.32，1.0 = 0xFFFFFFFF (4294967295)
class Prob
{
  public:
    static constexpr uint32_t PROB_ONE = std::numeric_limits<uint32_t>::max(); // 4294967295

  private:
    uint32_t _value;

    constexpr uint32_t _make_prob(double x)
    {
        return static_cast<uint32_t>(x * static_cast<double>(PROB_ONE) + 0.5);
    }

  public:
    constexpr Prob() : _value(0)
    {
    }

    constexpr explicit Prob(double p) : _value(_make_prob(p))
    {
    }

    constexpr static Prob from_raw(uint32_t raw_value) noexcept
    {
        Prob p;
        p._value = raw_value;
        return p;
    }

    constexpr operator double() const noexcept
    {
        return static_cast<double>(_value) / static_cast<double>(PROB_ONE);
    }

    constexpr Prob operator+(Prob other) const noexcept
    {
        return from_raw(this->_value + other._value);
    }

    constexpr Prob operator-(Prob other) const noexcept
    {
        return from_raw(this->_value - other._value);
    }

    constexpr Prob operator*(Prob other) const noexcept
    {
        uint64_t product = static_cast<uint64_t>(this->_value) * static_cast<uint64_t>(other._value);
        return from_raw(static_cast<uint32_t>((product + (1ULL << 31)) >> 32));
    }

    constexpr Prob operator/(Prob other) const noexcept
    {
        uint64_t dividend = (static_cast<uint64_t>(this->_value) << 32);
        uint64_t divisor = other._value;
        return from_raw(static_cast<uint32_t>((dividend + divisor / 2) / divisor));
    }

    constexpr Prob &operator=(Prob other) noexcept
    {
        _value = other._value;
        return *this;
    }

    constexpr Prob &operator+=(Prob other) noexcept
    {
        _value += other._value;
        return *this;
    }

    constexpr Prob &operator-=(Prob other) noexcept
    {
        _value -= other._value;
        return *this;
    }

    constexpr Prob &operator*=(Prob other) noexcept
    {
        _value *= other._value;
        return *this;
    }

    constexpr Prob &operator/=(Prob other) noexcept
    {
        _value /= other._value;
        return *this;
    }

    constexpr Prob operator/(uint32_t other) const noexcept
    {
        return from_raw(this->_value / other);
    }

    constexpr Prob &operator++(int) noexcept = delete ("Prob is not incrementable in [0, 1].");

    constexpr Prob &operator--(int) noexcept = delete ("Prob is not decrementable in [0, 1].");

    constexpr Prob &operator++() noexcept = delete ("Prob is not incrementable in [0, 1].");

    constexpr Prob &operator--() noexcept = delete ("Prob is not decrementable in [0, 1].");

    constexpr uint32_t raw() const noexcept
    {
        return _value;
    }
};

constexpr static Prob MINCONST = Prob(1e-5);
