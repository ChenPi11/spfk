#include "superposition.hpp" // 假设头文件名为 superposition.hpp
#include <cassert>
#include <cmath>
#include <iomanip>
#include <iostream>

// 辅助函数：打印分布
void print_superposition(const Superposition &sp, const std::string &name = "")
{
    if (!name.empty())
        std::cout << name << ":\n";
    for (const auto &b : sp.states)
    {
        std::cout << "  value = " << std::fixed << std::setprecision(4) << static_cast<double>(b.value)
                  << ", prob = " << static_cast<double>(b.probability) << "\n";
    }
    std::cout << std::defaultfloat;
}

// 辅助：检查两个 double 是否近似相等
bool approx_equal(double a, double b, double eps = 1e-4)
{
    return std::abs(a - b) < eps;
}

void test_construction()
{
    std::cout << "=== test_construction ===\n";
    // 默认构造
    Superposition sp1;
    assert(sp1.states.empty());

    // 初始化列表构造
    Superposition sp2{{Data(1.0), Prob(0.3)}, {Data(2.0), Prob(0.7)}};
    assert(sp2.states.size() == 2);
    assert(approx_equal(static_cast<double>(sp2.states[0].value), 1.0));
    assert(approx_equal(static_cast<double>(sp2.states[0].probability), 0.3));
    assert(approx_equal(static_cast<double>(sp2.states[1].value), 2.0));
    assert(approx_equal(static_cast<double>(sp2.states[1].probability), 0.7));
    std::cout << "PASS\n";
}

void test_normalize()
{
    std::cout << "=== test_normalize ===\n";
    // 情况1：已经归一化
    Superposition sp1{{Data(1.0), Prob(0.4)}, {Data(2.0), Prob(0.6)}};
    sp1.normalize();
    uint64_t sum = 0;
    for (auto &b : sp1.states)
        sum += b.probability.raw();
    assert(sum == Prob::PROB_ONE);
    print_superposition(sp1, "sp1 normalized");

    // 情况2：总和小于1（浮点舍入导致）
    Superposition sp2{{Data(1.0), Prob(0.333)}, {Data(2.0), Prob(0.333)}, {Data(3.0), Prob(0.333)}};
    // 打印归一化前的概率和
    uint64_t sum_before = 0;
    for (auto &b : sp2.states)
        sum_before += b.probability.raw();
    std::cout << "sum before normalize = " << sum_before << " (should be less than PROB_ONE)\n";
    sp2.normalize();
    uint64_t sum_after = 0;
    for (auto &b : sp2.states)
        sum_after += b.probability.raw();
    assert(sum_after == Prob::PROB_ONE);
    print_superposition(sp2, "sp2 normalized");

    // 情况3：总和大于1（例如两个0.8）
    Superposition sp3{{Data(1.0), Prob(0.8)}, {Data(2.0), Prob(0.8)}};
    sp3.normalize();
    uint64_t sum_after3 = 0;
    for (auto &b : sp3.states)
        sum_after3 += b.probability.raw();
    assert(sum_after3 == Prob::PROB_ONE);
    print_superposition(sp3, "sp3 normalized (sum > 1)");

    // 空分布会触发断言，测试中跳过
    std::cout << "PASS\n";
}

void test_expectation()
{
    std::cout << "=== test_expectation ===\n";
    // 确定性分布
    Superposition sp1{{Data(5.0), Prob(1.0)}};
    Data exp1 = sp1.expectation();
    assert(approx_equal(static_cast<double>(exp1), 5.0));
    std::cout << "Deterministic expectation = " << static_cast<double>(exp1) << "\n";

    // 两点分布
    Superposition sp2{{Data(1.0), Prob(0.3)}, {Data(2.0), Prob(0.7)}};
    sp2.normalize();
    Data exp2 = sp2.expectation();
    double expected2 = 1.0 * 0.3 + 2.0 * 0.7; // 1.7
    assert(approx_equal(static_cast<double>(exp2), expected2));
    std::cout << "Two-point expectation = " << static_cast<double>(exp2) << "\n";

    // 三点的等概率分布
    Superposition sp3{{Data(10.0), Prob(1.0 / 3.0)}, {Data(20.0), Prob(1.0 / 3.0)}, {Data(30.0), Prob(1.0 / 3.0)}};
    sp3.normalize();
    Data exp3 = sp3.expectation();
    double expected3 = (10.0 + 20.0 + 30.0) / 3.0; // 20.0
    assert(approx_equal(static_cast<double>(exp3), expected3));
    std::cout << "Uniform 3-point expectation = " << static_cast<double>(exp3) << "\n";

    // 空分布期望为0
    Superposition sp4;
    Data exp4 = sp4.expectation();
    assert(static_cast<double>(exp4) == 0.0);
    std::cout << "PASS\n";
}

void test_addition()
{
    std::cout << "=== test_addition ===\n";
    // 两个分布等权重混合
    Superposition sp1{{Data(1.0), Prob(0.8)}, {Data(2.0), Prob(0.2)}};
    Superposition sp2{{Data(1.0), Prob(0.5)}, {Data(3.0), Prob(0.5)}};
    // 先归一化（确保总和为1）
    sp1.normalize();
    sp2.normalize();

    Superposition result = sp1 + sp2;
    print_superposition(result, "result of sp1 + sp2");

    // 验证概率总和为1
    uint64_t sum = 0;
    for (auto &b : result.states)
        sum += b.probability.raw();
    assert(sum == Prob::PROB_ONE);

    // 验证期望：E[result] = (E[sp1] + E[sp2]) / 2
    Data e1 = sp1.expectation();
    Data e2 = sp2.expectation();
    Data er = result.expectation();
    double expected_e = (static_cast<double>(e1) + static_cast<double>(e2)) / 2.0;
    assert(approx_equal(static_cast<double>(er), expected_e));

    // 测试其中一个为空的情况
    Superposition sp3; // 空
    Superposition sp4{{Data(3.0), Prob(0.5)}, {Data(4.0), Prob(0.5)}};
    sp4.normalize();
    Superposition res_empty = sp3 + sp4;
    // 应该与 sp4 相同（但概率减半），因为混合时空分布贡献为零
    // 但我们的加法实现：当 this 为空，other 非空时，result = this 拷贝空，然后处理 other
    // 所有状态（未匹配），各概率除以2 所以结果概率变为原来的一半，总概率为0.5，然后 normalize 会将其归一化回1。
    // 这意味着概率会重新归一化，因此结果不是简单的 sp4 减半，而是归一化后与 sp4 相同。
    // 验证：期望应不变
    print_superposition(res_empty, "res_empty (sp3 + sp4)");
    Data e4 = sp4.expectation();
    Data er_empty = res_empty.expectation();
    std::cout << "er_empty = " << static_cast<double>(er_empty) << ", expected = " << static_cast<double>(e4) << "\n";
    assert(approx_equal(static_cast<double>(er_empty), static_cast<double>(e4)));
    std::cout << "Empty + sp4 expectation = " << static_cast<double>(er_empty) << "\n";

    // 测试两个空分布相加
    Superposition res_empty2 = sp3 + sp3;
    assert(res_empty2.states.empty());
    std::cout << "PASS\n";
}

int main()
{
    try
    {
        test_construction();
        test_normalize();
        test_expectation();
        test_addition();
        std::cout << "\nAll tests passed!\n";
    }
    catch (const std::exception &e)
    {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}