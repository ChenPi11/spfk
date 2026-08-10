#include "mem.hpp" // 假设 Memory 定义在此
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>

// 近似比较容差
const double EPS = 1e-5;

bool approx(double a, double b, double eps = EPS)
{
    return std::abs(a - b) < eps;
}

// 打印内存内容（前几个）
void print_memory(const Memory &mem, size_t n = 10)
{
    std::cout << "Memory (first " << n << " entries):\n";
    for (size_t i = 0; i < std::min(n, mem.mem.size()); ++i)
    {
        std::cout << "  mem[" << i << "] = " << static_cast<double>(mem.mem[i]) << "\n";
    }
    if (mem.mem.size() > n)
        std::cout << "  ...\n";
}

// 测试2: add/get 逆操作
void test_add_get_inverse()
{
    std::cout << "=== test_add_get_inverse ===\n";
    const size_t N = 50;
    std::vector<Data> grid(N, Data(0.0));
    Memory mem = Memory::init(grid);

    std::mt19937 rng(5678);
    std::uniform_real_distribution<double> pos_dist(0.0, static_cast<double>(N - 1) - 1e-9);
    std::uniform_real_distribution<double> val_dist(-100.0, 100.0);

    for (int i = 0; i < 500; ++i)
    {
        double pos = pos_dist(rng);
        double val = val_dist(rng);
        mem.add(Data(pos), Data(val));
        auto sp = mem.get(Data(pos));
        double retrieved = 0.0;
        for (const auto &b : sp.states)
        {
            retrieved += static_cast<double>(b.value) * static_cast<double>(b.probability);
        }
        // 由于网格离散，retrieved 应近似
        // val，但受其他add干扰（因为之前可能有add），这里选择重新初始化或测试单次add后立即get
        // 为了隔离，我们每轮都重置内存
        // 重新初始化一次？这里简单起见，每轮都重置内存，并只做一次add，然后验证get
        // 但测试中多次add会累积，我们改为每轮重置
        std::fill(mem.mem.begin(), mem.mem.end(), Data(0.0));
        mem.add(Data(pos), Data(val));
        auto sp2 = mem.get(Data(pos));
        double retrieved2 = 0.0;
        for (const auto &b : sp2.states)
        {
            retrieved2 += static_cast<double>(b.value) * static_cast<double>(b.probability);
        }
        if (!approx(retrieved2, val))
        {
            std::cout << "Inverse mismatch at pos " << pos << ": added=" << val << ", got=" << retrieved2 << "\n";
        }
        assert(approx(retrieved2, val));
    }
    std::cout << "PASS\n";
}

// 测试3: 能量守恒（多个add累积）
void test_energy_conservation()
{
    std::cout << "=== test_energy_conservation ===\n";
    const size_t N = 50;
    std::vector<Data> grid(N, Data(0.0));
    Memory mem = Memory::init(grid);

    std::mt19937 rng(9012);
    std::uniform_real_distribution<double> pos_dist(0.0, static_cast<double>(N - 1) - 1e-9);
    std::uniform_real_distribution<double> val_dist(-10.0, 10.0);

    double total_added = 0.0;
    for (int i = 0; i < 100; ++i)
    {
        double pos = pos_dist(rng);
        double val = val_dist(rng);
        mem.add(Data(pos), Data(val));
        total_added += val;
    }

    double grid_sum = 0.0;
    for (const auto &v : mem.mem)
    {
        grid_sum += static_cast<double>(v);
    }

    if (!approx(grid_sum, total_added))
    {
        std::cout << "Energy conservation failed: sum_added=" << total_added << ", grid_sum=" << grid_sum << "\n";
    }
    assert(approx(grid_sum, total_added));

    // 同时测试 sub 操作：减去相同值后应恢复为0
    // 重置内存
    std::fill(mem.mem.begin(), mem.mem.end(), Data(0.0));
    total_added = 0.0;
    for (int i = 0; i < 50; ++i)
    {
        double pos = pos_dist(rng);
        double val = val_dist(rng);
        mem.add(Data(pos), Data(val));
        total_added += val;
    }
    // 现在减去一半的值
    double total_sub = 0.0;
    for (int i = 0; i < 25; ++i)
    {
        double pos = pos_dist(rng);
        double val = val_dist(rng);
        mem.sub(Data(pos), Data(val));
        total_sub += val;
    }
    grid_sum = 0.0;
    for (const auto &v : mem.mem)
        grid_sum += static_cast<double>(v);
    double expected = total_added - total_sub;
    if (!approx(grid_sum, expected))
    {
        std::cout << "After sub: expected=" << expected << ", got=" << grid_sum << "\n";
    }
    assert(approx(grid_sum, expected));

    std::cout << "PASS\n";
}

// 测试4: 边界情况（整数点、小数部分为0、接近1）
void test_edge_cases()
{
    std::cout << "=== test_edge_cases ===\n";
    const size_t N = 10;
    std::vector<Data> grid(N);
    for (size_t i = 0; i < N; ++i)
        grid[i] = Data(static_cast<double>(i * 2)); // 0,2,4,...,18
    Memory mem = Memory::init(grid);

    // 整数点（小数部分为0）
    auto sp0 = mem.get(Data(3.0));
    assert(sp0.states.size() == 1);
    assert(approx(static_cast<double>(sp0.states[0].value), 6.0)); // index 3 -> value 6
    assert(approx(static_cast<double>(sp0.states[0].probability), 1.0));

    // 小数部分接近0（0.0001）
    auto sp1 = mem.get(Data(3.0001));
    assert(sp1.states.size() == 2);
    double exp1 = static_cast<double>(sp1.states[0].value) * static_cast<double>(sp1.states[0].probability) +
                  static_cast<double>(sp1.states[1].value) * static_cast<double>(sp1.states[1].probability);
    // 真实值应为 6.0002
    assert(approx(exp1, 6.0002, 1e-4));

    // 小数部分接近1（0.9999）
    auto sp2 = mem.get(Data(3.9999));
    assert(sp2.states.size() == 2);
    double exp2 = static_cast<double>(sp2.states[0].value) * static_cast<double>(sp2.states[0].probability) +
                  static_cast<double>(sp2.states[1].value) * static_cast<double>(sp2.states[1].probability);
    // 真实值应为 3.9999*2 ≈ 7.9998（因为网格是均匀的）
    assert(approx(exp2, 7.9998, 1e-4));

    std::cout << "PASS\n";
}

int main()
{
    test_add_get_inverse();
    test_energy_conservation();
    test_edge_cases();
    std::cout << "All memory tests passed!\n";
    return 0;
}
