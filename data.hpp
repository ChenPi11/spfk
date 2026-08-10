#pragma once

#include <bits/stdc++.h>

#include <cassert>

using uint128_t = __uint128_t;

// using Data = uint64_t; // Q48.16 (FFFFFFFFFFFF.FFFF)，1.0 = 65536
// using Prob = uint32_t; // Q0.32，1.0 = 0xFFFFFFFF (4294967295)

// Q0.32，1.0 = 0xFFFFFFFF (4294967295)
class Data
{
  public:
    static constexpr uint64_t DATA_ONE = 1 << 16; // 65536

  private:
    uint64_t _value;

    constexpr uint64_t _make_data(double x)
    {
        return static_cast<uint64_t>(x * static_cast<double>(DATA_ONE) + 0.5);
    }

  public:
    constexpr Data() : _value(0)
    {
    }

    constexpr explicit Data(double p) : _value(_make_data(p))
    {
    }

    constexpr explicit Data(uint32_t int_part, uint32_t frac_part)
        : _value(static_cast<uint64_t>(frac_part) + (static_cast<uint64_t>(int_part) << 16))
    {
    }

    constexpr static Data from_raw(uint64_t raw_value) noexcept
    {
        Data d;
        d._value = raw_value;
        return d;
    }

    constexpr operator double() const noexcept
    {
        return static_cast<double>(_value) / static_cast<double>(DATA_ONE);
    }

    constexpr Data operator+(Data other) const noexcept
    {
        return from_raw(this->_value + other._value);
    }

    constexpr Data operator-(Data other) const noexcept
    {
        return from_raw(this->_value - other._value);
    }

    constexpr Data operator*(Data other) const noexcept
    {
        uint128_t product = static_cast<uint128_t>(this->_value) * static_cast<uint128_t>(other._value);
        return from_raw(static_cast<uint64_t>((product + (uint128_t)(1 << 15)) >> 16));
    }

    constexpr Data div_data(Data other) const noexcept
    {
        assert(other._value != 0); // 防止除以零
        uint128_t dividend = (static_cast<uint128_t>(this->_value) << 16);
        uint128_t divisor = other._value;
        return from_raw(static_cast<uint64_t>((dividend + divisor / 2) / divisor));
    }

    constexpr Data &operator=(Data other) noexcept
    {
        _value = other._value;
        return *this;
    }

    constexpr Data &operator+=(Data other) noexcept
    {
        _value += other._value;
        return *this;
    }

    constexpr Data &operator-=(Data other) noexcept
    {
        _value -= other._value;
        return *this;
    }

    constexpr Data &operator*=(Data other) noexcept
    {
        _value *= other._value;
        return *this;
    }

    constexpr Data &operator/=(Data other) noexcept
    {
        _value /= other._value;
        return *this;
    }

    constexpr Data &operator++() noexcept
    {
        _value += DATA_ONE;
        return *this;
    }

    constexpr Data operator++(int) noexcept
    {
        Data temp = *this;
        _value += DATA_ONE;
        return temp;
    }

    constexpr Data &operator--() noexcept
    {
        _value -= DATA_ONE;
        return *this;
    }

    constexpr Data operator--(int) noexcept
    {
        Data temp = *this;
        _value -= DATA_ONE;
        return temp;
    }

    constexpr uint64_t raw() const noexcept
    {
        return _value;
    }

    constexpr Data floor_data() const noexcept
    {
        return from_raw(_value & 0xFFFFFFFFFFFF0000);
    }

    constexpr uint64_t floor() const noexcept
    {
        uint64_t dt = _value & 0xFFFFFFFFFFFF0000;
        return static_cast<uint64_t>(dt >> 16);
    }

    constexpr Data ceil_data() const noexcept
    {
        return from_raw((_value + 0x000000000000FFFF) & 0xFFFFFFFFFFFF0000);
    }

    constexpr uint64_t ceil() const noexcept
    {
        uint64_t dt = (_value + 0x000000000000FFFF) & 0xFFFFFFFFFFFF0000;
        return static_cast<uint64_t>(dt >> 16);
    }
};

static constexpr Data DATA_MAX = Data::from_raw(0xFFFFFFFFFFFFFFFF);
