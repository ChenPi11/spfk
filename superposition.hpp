#pragma once

#include "data.hpp"
#include "prob.hpp"
#include <bits/stdc++.h>
#include <cassert>

constexpr Data operator*(Data d, Prob p) noexcept
{
    uint128_t prod = static_cast<uint128_t>(d.raw()) * static_cast<uint128_t>(p.raw());
    uint64_t result_raw = static_cast<uint64_t>((prod + (uint128_t)(1ULL << 31)) >> 32);
    return Data::from_raw(result_raw);
}

constexpr Data &operator*=(Data &d, Prob p) noexcept
{
    return d = d * p;
}

constexpr Data operator*(Prob p, Data d) noexcept
{
    return d * p;
}

constexpr Data operator/(Data d, Prob p) noexcept
{
    uint128_t numerator = (static_cast<uint128_t>(d.raw()) << 32);
    uint128_t divisor = static_cast<uint128_t>(p.raw());

    // 四舍五入
    uint64_t result_raw = static_cast<uint64_t>((numerator + divisor / 2) / divisor);

    return Data::from_raw(result_raw);
}

constexpr Prob operator/(Data d, Data p) noexcept
{
    uint128_t numerator = static_cast<uint128_t>(d.raw()) << 32;
    uint128_t divisor = static_cast<uint128_t>(p.raw());
    uint32_t result_raw = static_cast<uint32_t>((numerator + divisor / 2) / divisor);
    return Prob::from_raw(result_raw);
}

constexpr Prob &operator/=(Prob &p, uint32_t d) noexcept
{
    return p = Prob::from_raw(p.raw() / d);
}

template <typename T> consteval std::pair<T, T> get_range()
{
    return {std::numeric_limits<T>::min(), std::numeric_limits<T>::max()};
}

struct Bit
{
    Data value;
    Prob probability;
};

struct DySuperposition // 随机变量分布列
{
    using T = Data;

    std::vector<Bit> states;

    DySuperposition() = default;

    DySuperposition(const std::initializer_list<Bit> &init) : states(init)
    {
    }

    void normalize()
    {
        if (states.empty())
            return;

        // 1. 使用 uint64_t 累加，避免溢出
        uint64_t total = 0;
        for (const auto &s : states)
            total += static_cast<uint64_t>(s.probability.raw());

        // 2. 如果已经归一化，直接返回（注意 total 可能等于 PROB_ONE）
        if (total == Prob::PROB_ONE) [[unlikely]]
            return;

        // 3. 若 total 为 0，说明所有概率为 0（极不正常），可置为均匀分布或报错
        assert(total != 0 && "Total probability is zero, cannot normalize");

        // 4. 找到概率最大的状态（用于吸收误差）
        auto max_it = std::max_element(states.begin(), states.end(), [](const Bit &a, const Bit &b) {
            return a.probability.raw() < b.probability.raw();
        });

        // 5. 将偏差全部调整到最大项上（避免均匀缩放引入多个误差）
        uint64_t new_raw = static_cast<uint64_t>(max_it->probability.raw());
        if (total < Prob::PROB_ONE)
        {
            // 补上缺失的部分
            new_raw += (Prob::PROB_ONE - total);
        }
        else
        {
            // 减去多余的部分
            new_raw -= (total - Prob::PROB_ONE);
        }

        // 安全钳位（防止溢出）
        if (new_raw > Prob::PROB_ONE)
            new_raw = Prob::PROB_ONE;
        // 如果 new_raw 变为 0 且还有其他状态，会导致最大项消失，但这种情况仅在 total 远大于 ONE 时发生，通常不会。
        // 为防止，可做保护：
        if (new_raw == 0 && states.size() > 1)
        {
            new_raw = 1;
        }

        max_it->probability = Prob::from_raw(static_cast<uint32_t>(new_raw));
    }

    Data expectation() const noexcept
    {
        if (states.empty())
            return Data(0.0F); // 空分布期望为0

        uint128_t weighted_acc = 0;
        for (const auto &b : states)
            weighted_acc += static_cast<uint128_t>(b.value.raw()) * static_cast<uint128_t>(b.probability.raw());

        uint64_t result_raw = static_cast<uint64_t>((weighted_acc + Prob::PROB_ONE / 2) / Prob::PROB_ONE);
        return Data::from_raw(result_raw);
    }

    DySuperposition operator+(const DySuperposition &other) const
    {
        if (other.states.empty()) [[unlikely]]
            return *this;

        if (states.empty()) [[unlikely]]
            return other;
        DySuperposition result = *this;
        const size_t original_size = result.states.size(); // 记录 this 的大小
        std::vector<bool> processed(original_size, false);

        // 处理 other 中的每个状态
        for (const auto &s : other.states)
        {
            auto it = std::find_if(result.states.begin(), result.states.end(),
                                   [&](const Bit &b) { return b.value == s.value; });
            if (it != result.states.end())
            {
                uint64_t sum =
                    static_cast<uint64_t>(it->probability.raw()) + static_cast<uint64_t>(s.probability.raw());
                it->probability = Prob::from_raw(static_cast<uint32_t>(sum / 2));
                processed[it - result.states.begin()] = true;
            }
            else
            {
                // 新插入的状态，概率已除以2，无需后续处理
                result.states.push_back({s.value, Prob::from_raw(s.probability.raw() / 2)});
            }
        }

        // 只处理 this 原始状态中未被 other 匹配的
        for (size_t i = 0; i < original_size; ++i)
        {
            if (!processed[i])
            {
                result.states[i].probability = Prob::from_raw(result.states[i].probability.raw() / 2);
            }
        }

        result.normalize();
        return result;
    }
};

template <std::size_t N>
struct StSuperposition
{
    using T = Data;

    std::array<Bit, N> states;

    StSuperposition() = default;

    StSuperposition(std::initializer_list<Bit> &&init)
    {
        assert(init.size() <= N && "Initializer list size exceeds StSuperposition capacity");
        std::copy(init.begin(), init.end(), states.begin());
    }

    void normalize()
    {
        if (states.empty())
            return;

        // 1. 使用 uint64_t 累加，避免溢出
        uint64_t total = 0;
        for (const auto &s : states)
            total += static_cast<uint64_t>(s.probability.raw());

        // 2. 如果已经归一化，直接返回（注意 total 可能等于 PROB_ONE）
        if (total == Prob::PROB_ONE) [[unlikely]]
            return;

        // 3. 若 total 为 0，说明所有概率为 0（极不正常），可置为均匀分布或报错
        assert(total != 0 && "Total probability is zero, cannot normalize");

        // 4. 找到概率最大的状态（用于吸收误差）
        auto max_it = std::max_element(states.begin(), states.end(), [](const Bit &a, const Bit &b) {
            return a.probability.raw() < b.probability.raw();
        });

        // 5. 将偏差全部调整到最大项上（避免均匀缩放引入多个误差）
        uint64_t new_raw = static_cast<uint64_t>(max_it->probability.raw());
        if (total < Prob::PROB_ONE)
        {
            // 补上缺失的部分
            new_raw += (Prob::PROB_ONE - total);
        }
        else
        {
            // 减去多余的部分
            new_raw -= (total - Prob::PROB_ONE);
        }

        // 安全钳位（防止溢出）
        if (new_raw > Prob::PROB_ONE)
            new_raw = Prob::PROB_ONE;
        // 如果 new_raw 变为 0 且还有其他状态，会导致最大项消失，但这种情况仅在 total 远大于 ONE 时发生，通常不会。
        // 为防止，可做保护：
        if (new_raw == 0 && states.size() > 1)
        {
            new_raw = 1;
        }

        max_it->probability = Prob::from_raw(static_cast<uint32_t>(new_raw));
    }

    Data expectation() const noexcept
    {
        if (states.empty())
            return Data(0.0F); // 空分布期望为0

        uint128_t weighted_acc = 0;
        for (const auto &b : states)
            weighted_acc += static_cast<uint128_t>(b.value.raw()) * static_cast<uint128_t>(b.probability.raw());

        uint64_t result_raw = static_cast<uint64_t>((weighted_acc + Prob::PROB_ONE / 2) / Prob::PROB_ONE);
        return Data::from_raw(result_raw);
    }

    DySuperposition operator+(const DySuperposition &other) const
    {
        for (const auto &s : other.states)
        {
            states[s.value].probability += s.probability;
        }
        normalize();
        return *this;
    }
};

using Superposition = StSuperposition<2>; // 固定大小的超位置
