#pragma once

#include <cassert>

#include "data.hpp"
#include "superposition.hpp"

template <size_t N> consteval std::array<Data, N> average()
{
    Data delta = DATA_MAX.div_data(Data(N));
    std::array<Data, N> res;
    for (size_t i = 0; i < N; ++i)
    {
        res[i] = Data(i) * delta;
    }
    return res;
}

constexpr Prob div_data_to_prob(Data numerator, Data denominator) noexcept
{
    assert(denominator != 0);
    assert(numerator < denominator); // Must [0, 1]

    uint128_t num = static_cast<uint128_t>(numerator.raw()) << 32; // 乘以 2^32
    uint128_t den = static_cast<uint128_t>(denominator.raw());

    // 四舍五入：加 den/2
    uint64_t result_raw = static_cast<uint64_t>((num + den / 2) / den);

    // result_raw 保证在 [0, 2^32-1] 内（因为 numerator < denominator）
    return Prob::from_raw(static_cast<uint32_t>(result_raw));
}

struct Memory
{
    // std::map<uint64_t, Data> mem;
    std::vector<Data> mem;

    Memory(const Memory &) = delete;
    Memory &operator=(const Memory &) = delete;
    Memory(Memory &&other) noexcept = default;
    Memory &operator=(Memory &&other) noexcept = default;

    Memory() : mem(8192 * 1024, Data(0.0F)) // 初始化为 2^16 个 Data，初始值为 0
    {
    }

    Memory(std::vector<Data> &&data) : mem(std::move(data)) {}

    constexpr static Memory init(const std::vector<Data> &data)
    {
        return Memory(std::vector<Data>(data));
    }

    constexpr Superposition get(Data ptr) const noexcept
    {
        if (ptr < 0.0F || ptr > Data(8192 * 1024))
        {
            return Superposition{};
        }
        uint64_t floor_ptr = ptr.floor();
        uint64_t ceil_ptr = ptr.ceil();

        Prob ceil_closeness = div_data_to_prob(ptr - ptr.floor_data(), Data(1.0F));
        Prob floor_closeness = Prob(1.0F) - ceil_closeness;
        return Superposition{{
            Bit{mem[floor_ptr], floor_closeness},
            Bit{mem[ceil_ptr], ceil_closeness},
        }};
    }

    constexpr void add(Data ptr, Data value) noexcept
    {
        if (ptr < 0.0F || ptr > Data(8192 * 1024)) // TODO
        {
            return;
        }
        Prob floor_closeness = div_data_to_prob(ptr - ptr.floor_data(), Data(1.0F));
        Prob ceil_closeness = Prob(1.0F) - floor_closeness;

        mem[ptr.floor()] += value * floor_closeness;
        mem[ptr.ceil()] += value * ceil_closeness;
    }

    constexpr void add(Data ptr, Superposition values) noexcept
    {
        add(ptr, values.expectation());
    }

    constexpr void sub(Data ptr, Data value) noexcept
    {
        if (ptr < 0.0F || ptr > Data(8192 * 1024)) // TODO
        {
            return;
        }
        Prob floor_closeness = div_data_to_prob(ptr - ptr.floor_data(), Data(1.0F));
        Prob ceil_closeness = Prob(1.0F) - floor_closeness;

        mem[ptr.floor()] -= value * floor_closeness;
        mem[ptr.ceil()] -= value * ceil_closeness;
    }

    constexpr void sub(Data ptr, Superposition values) noexcept
    {
        sub(ptr, values.expectation());
    }

    constexpr void set(Data ptr, Data value) noexcept
    {
        Prob floor_closeness = div_data_to_prob(ptr - ptr.floor_data(), Data(1.0F));
        Prob ceil_closeness = Prob(1.0F) - floor_closeness;

        mem[ptr.floor()] = value * floor_closeness;
        mem[ptr.ceil()] = value * ceil_closeness;
    }
};
