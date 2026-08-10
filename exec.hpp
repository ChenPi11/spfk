#pragma once

#include "mem.hpp"

#include <format>

struct ExecContext
{
    Memory &mem;
    Prob base_probability;
    Data pointer; // 当前指令的指针位置

    std::string repr() const noexcept
    {
        return std::format("<{} ({:.5f})>", double(pointer), double(base_probability));
    }
};

constexpr Prob get_closeness(Data x, Data y) noexcept
{
    Data d;
    d = (x > y) ? x - y : y - x;

    return Prob(1.0) - d / DATA_MAX;
}

constexpr bool nearly_equal(Prob x, Prob y, Prob epsilon = MINCONST) noexcept
{
    return (x > y) ? (x - y) < epsilon : (y - x) < epsilon;
}

constexpr Superposition read_next(ExecContext &ctx, Memory &mem) noexcept
{
    auto value = mem.get(ctx.pointer);
    ctx.pointer += Data(1.0);
    return value;
}

constexpr ExecContext exec_fork(ExecContext &ctx, Prob adv_probability) noexcept
{
    ExecContext new_ctx = ctx;
    new_ctx.base_probability = ctx.base_probability * adv_probability;
    return new_ctx;
}

constexpr void extend(std::vector<ExecContext> &dst, std::vector<ExecContext> &&src) noexcept
{
    dst.reserve(dst.size() + src.size());
    for (auto &ctx : src)
    {
        dst.push_back(std::move(ctx));
    }
}

// 终止重载
template <typename F, typename... Processed>
constexpr std::vector<ExecContext> _sextract(F f, ExecContext ctx, std::tuple<Processed...> processed) noexcept
{
    auto args = std::tuple_cat(std::make_tuple(ctx), processed);
    return std::apply(f, args);
}

// 递归重载
template <typename F, typename... Processed, typename Arg1, typename... Args>
constexpr std::vector<ExecContext> _sextract(F f, ExecContext ctx,
                                             std::tuple<Processed...> processed,
                                             Arg1&& arg1, Args&&... args) noexcept
{
    if constexpr (std::is_same_v<std::decay_t<Arg1>, Superposition>)
    {
        std::vector<ExecContext> results;
        for (const auto& b : arg1.states)
        {
            auto processed_new = std::tuple_cat(processed, std::tuple(b.value));
            auto res = _sextract(f, exec_fork(ctx, b.probability), processed_new,
                                 std::forward<Args>(args)...);
            extend(results, std::move(res));
        }
        return results;
    }
    else
    {
        auto processed_new = std::tuple_cat(processed, std::tuple(arg1));
        return _sextract(f, ctx, processed_new, std::forward<Args>(args)...);
    }
}

template <typename F, typename... Args>
constexpr std::vector<ExecContext> sextract(F f, ExecContext ctx, Args&&... args) noexcept
{
    return _sextract(f, ctx, std::tuple<>{}, std::forward<Args>(args)...);
}

static Prob g_hlt_delta = Prob(0.0); // 全局变量，用于记录因 HLT 指令而损失的概率质量

constexpr std::vector<ExecContext> exec_hlt(ExecContext ctx, Memory &, Prob closeness,
                                            Data continue_prob // ARG1: 继续概率
                                            ) noexcept
{
    ExecContext new_ctx = exec_fork(ctx, closeness * (continue_prob / DATA_MAX));
    Prob delta = ctx.base_probability * closeness - new_ctx.base_probability;
    g_hlt_delta += delta;
    if (nearly_equal(new_ctx.base_probability, Prob(0.0)))
    {
        return {};
    }

    return {new_ctx};
}

constexpr std::vector<ExecContext> exec_deal_hlt(ExecContext ctx, Memory &mem, Prob closeness) noexcept
{
    Superposition c_prob = read_next(ctx, mem); // 读取 HLT 指令
    return sextract(exec_hlt, ctx, std::ref(mem), closeness, c_prob);
}

constexpr std::vector<ExecContext> exec_add(ExecContext ctx, Memory &mem, Prob closeness,
                                            Data to,   // ARG1: 目标地址
                                            Data value // ARG2: 要添加的值
                                            ) noexcept
{
    ExecContext new_ctx = exec_fork(ctx, closeness);
    if (nearly_equal(new_ctx.base_probability, Prob(0.0)))
    {
        return {};
    }
    mem.add(to, value * new_ctx.base_probability);
    return {new_ctx};
}

constexpr std::vector<ExecContext> exec_deal_add(ExecContext ctx, Memory &mem, Prob closeness) noexcept
{
    Superposition to = read_next(ctx, mem);    // 读取目标地址
    Superposition value = read_next(ctx, mem); // 读取要添加的值
    return sextract(exec_add, ctx, std::ref(mem), closeness, to, value);
}

constexpr std::vector<ExecContext> exec_sub(ExecContext ctx, Memory &mem, Prob closeness,
                                            Data to,   // ARG1: 目标地址
                                            Data value // ARG2: 要减去的值
                                            ) noexcept
{
    ExecContext new_ctx = exec_fork(ctx, closeness);
    if (nearly_equal(new_ctx.base_probability, Prob(0.0)))
    {
        return {};
    }
    mem.sub(to, value * new_ctx.base_probability);
    return {new_ctx};
}

constexpr std::vector<ExecContext> exec_deal_sub(ExecContext ctx, Memory &mem, Prob closeness) noexcept
{
    Superposition to = read_next(ctx, mem);    // 读取目标地址
    Superposition value = read_next(ctx, mem); // 读取要减去的值
    return sextract(exec_sub, ctx, std::ref(mem), closeness, to, value);
}

constexpr std::vector<ExecContext> exec_jmp(ExecContext ctx, Memory &mem, Prob closeness,
                                            Data value, // ARG1: 跳转地址
                                            Data prob   // ARG2: 跳转概率
                                            ) noexcept
{
    ExecContext new_ctx = exec_fork(ctx, closeness);
    if (nearly_equal(new_ctx.base_probability, Prob(0.0)))
    {
        return {};
    }

    // 计算跳转概率和继续概率
    Prob jump_prob = prob / DATA_MAX;
    Prob continue_prob = Prob(1.0) - jump_prob;

    // ---------- 分支 1：跳转 ----------
    ExecContext jump_ctx = exec_fork(new_ctx, jump_prob);
    jump_ctx.pointer = value;

    // ---------- 分支 2：不跳转（继续） ----------
    ExecContext cont_ctx = exec_fork(new_ctx, continue_prob);
    cont_ctx.pointer = new_ctx.pointer + Data(1.0); // 进入下一个指令槽

    return {std::move(jump_ctx), std::move(cont_ctx)};
}

constexpr std::vector<ExecContext> exec_deal_jmp(ExecContext ctx, Memory &mem, Prob closeness) noexcept
{
    Superposition value = read_next(ctx, mem); // 读取跳转地址
    Superposition prob = read_next(ctx, mem);  // 读取跳转概率
    return sextract(exec_jmp, ctx, std::ref(mem), closeness, value, prob);
}

/*
ADD (value to); *to += value * 执行度
SUB (value from); *from -= value * 执行度

CND:
JMP (ptr <跳跃度>); if (<跳跃度>) { goto ptr; 执行度 = <跳跃度> } else { continue; 执行度 = 1 - <跳跃度> }
HLT (<执行度>); if (!<执行度>) { halt; } else { continue; 执行度 = <执行度> }

IOP: (TODO)
INT id args...
GNT id args_ptr
*/

constexpr static size_t command_types = 5; // 0, HLT, ADD, SUB, JMP

constexpr static Data HLT = average<command_types>()[1];
constexpr static Data ADD = average<command_types>()[2];
constexpr static Data SUB = average<command_types>()[3];
constexpr static Data JMP = average<command_types>()[4];

constexpr void canonicalize_closeness(Prob &c1, Prob &c2, Prob &c3, Prob &c4) noexcept
{
    uint64_t total = static_cast<uint64_t>(c1.raw()) + c2.raw() + c3.raw() + c4.raw();
    constexpr uint64_t ONE = Prob::PROB_ONE;
    if (total == ONE)
        return;

    // 使用 128 位避免乘法溢出
    auto scale = [&](Prob &c) {
        uint128_t val = static_cast<uint128_t>(c.raw()) * ONE;
        uint32_t new_raw = static_cast<uint32_t>((val + total / 2) / total); // 四舍五入
        c = Prob::from_raw(new_raw);
    };
    scale(c1);
    scale(c2);
    scale(c3);
    scale(c4);

    // 由于舍入误差，再次微调（保证总和精确等于 ONE）
    uint64_t new_total = static_cast<uint64_t>(c1.raw()) + c2.raw() + c3.raw() + c4.raw();
    if (new_total == ONE)
        return;

    Prob *max_ptr = &c1;
    if (c2.raw() > max_ptr->raw())
        max_ptr = &c2;
    if (c3.raw() > max_ptr->raw())
        max_ptr = &c3;
    if (c4.raw() > max_ptr->raw())
        max_ptr = &c4;

    if (new_total < ONE)
    {
        uint32_t diff = static_cast<uint32_t>(ONE - new_total);
        uint32_t new_raw = max_ptr->raw() + diff;
        if (new_raw < max_ptr->raw())
            new_raw = ONE; // 饱和保护
        *max_ptr = Prob::from_raw(new_raw);
    }
    else
    {
        uint32_t diff = static_cast<uint32_t>(new_total - ONE);
        uint32_t new_raw = max_ptr->raw() - diff;
        if (new_raw > max_ptr->raw())
            new_raw = 0; // 保护
        *max_ptr = Prob::from_raw(new_raw);
    }
}

constexpr std::vector<ExecContext> exec(Memory &mem, ExecContext ctx) noexcept
{
    std::vector<ExecContext> res;

    auto cmd = read_next(ctx, mem);

    for (const auto &b : cmd.states)
    {
        ExecContext new_ctx = exec_fork(ctx, b.probability);
        Prob c_hlt, c_add, c_sub, c_jmp;
        c_hlt = get_closeness(b.value, HLT);
        c_add = get_closeness(b.value, ADD);
        c_sub = get_closeness(b.value, SUB);
        c_jmp = get_closeness(b.value, JMP);
        canonicalize_closeness(c_hlt, c_add, c_sub, c_jmp);
        // if (c_hlt + c_add + c_sub + c_jmp != Prob(1.0))
        // {
        //     printf("Warning: closeness sum != 1.0, sum = %f\n", double(c_hlt + c_add + c_sub + c_jmp));
        //     printf("\tHLT: %f, ADD: %f, SUB: %f, JMP: %f\n", double(c_hlt), double(c_add), double(c_sub),
        //            double(c_jmp));
        // }

        if (!nearly_equal(c_hlt, MINCONST))
        {
            auto new_ctxs = exec_deal_hlt(new_ctx, mem, c_hlt);
            extend(res, std::move(new_ctxs));
            // for (const auto &ctx : new_ctxs)
            // {
            //     printf("\tHLT: %s\n", ctx.repr().c_str());
            // }
        }

        if (!nearly_equal(c_add, MINCONST))
        {
            auto new_ctxs = exec_deal_add(new_ctx, mem, c_add);
            extend(res, std::move(new_ctxs));
            // for (const auto &ctx : new_ctxs)
            // {
            //     printf("\tADD: %s\n", ctx.repr().c_str());
            // }
        }

        if (!nearly_equal(c_sub, MINCONST))
        {
            auto new_ctxs = exec_deal_sub(new_ctx, mem, c_sub);
            extend(res, std::move(new_ctxs));
            // for (const auto &ctx : new_ctxs)
            // {
            //     printf("\tSUB: %s\n", ctx.repr().c_str());
            // }
        }

        if (!nearly_equal(c_jmp, MINCONST))
        {
            auto new_ctxs = exec_deal_jmp(new_ctx, mem, c_jmp);
            extend(res, std::move(new_ctxs));
            // for (const auto &ctx : new_ctxs)
            // {
            //     printf("\tJMP: %s\n", ctx.repr().c_str());
            // }
        }
    }

    return res;
}

constexpr std::vector<ExecContext> exec(Memory &mem, const std::vector<ExecContext> &ctxs) noexcept
{
    std::vector<ExecContext> res;
    for (const auto &ctx : ctxs)
    {
        auto new_ctxs = exec(mem, ctx);
        extend(res, std::move(new_ctxs));
    }
    return res;
}

constexpr void exec_all(Memory &mem, ExecContext ctx, size_t max_steps = (size_t)(-1)) noexcept
{
    std::vector<ExecContext> ping, pong;

    ping.push_back(ctx);

    for (int step = 0; step < max_steps; ++step)
    {
        pong = exec(mem, ping);
        {
            Prob total_prob = Prob(0.0);
            // for (const auto &ctx : pong)
            // {
            //     printf("Step %d: pointer = %f, probability = %f\n", step, double(ctx.pointer),
            //            double(ctx.base_probability));
            //     total_prob += ctx.base_probability;
            // }
            // printf("Step %d: current probability = %f, hlt delta = %f, total probability = %f\n", step,
            //        double(total_prob), double(g_hlt_delta), double(total_prob) + double(g_hlt_delta));
        }
        ping.clear();
        ping.swap(pong);
        if (ping.empty())
        {
            printf("All contexts halted at step %d\n", step);
            return;
        }
    }
}

constexpr void boot(Memory &mem, size_t max_steps = (size_t)(-1)) noexcept
{
    ExecContext ctx{mem, Prob(1.0), Data(0.0)};
    exec_all(mem, ctx, max_steps);
}
