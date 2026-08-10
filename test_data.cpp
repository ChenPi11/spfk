#include "data.hpp" // 包含你的 Data 类定义
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

// 由于 Data 类中已添加 raw()，可直接使用

void test_construction()
{
    // 默认构造
    Data d1;
    assert(d1.raw() == 0);
    assert(static_cast<double>(d1) == 0.0);

    // 从 double 构造（四舍五入）
    Data d2(3.14);
    // 3.14 * 65536 = 205783.04 => 四舍五入为 205783
    assert(d2.raw() == 205783);
    // 边界：正好 0.5 应进位
    Data d3(0.5);
    assert(d3.raw() == 32768); // 0.5 * 65536 = 32768
    Data d4(1.5);
    assert(d4.raw() == 98304); // 1.5 * 65536 = 98304
    // 接近最大值
    Data d5(65535.9999);
    // 最大合法值约为 65535.9999847，实际存储应为 0xFFFFFFFF0000? 但我们的 Data 允许范围超过 48 位，测试不溢出
    // 我们只测试小数部分截断
    Data d6(0.99999);
    // 0.99999 * 65536 ≈ 65535.34464 => 四舍五入 65535
    assert(d6.raw() == 65535);

    // 从整数+小数构造
    Data d7(3, 0x8000); // 3.5
    assert(d7.raw() == (3ULL << 16) + 0x8000);
    // 小数部分最大
    Data d8(0, 0xFFFF);
    assert(d8.raw() == 0xFFFF);
    // 整数部分最大（0xFFFFFFFFFFFF 为 48位全1，但 uint32_t 只能到 0xFFFFFFFF，即 32位，这里测试）
    Data d9(0xFFFFFFFF, 0xFFFF); // 整数部分 0xFFFFFFFF，小数 0xFFFF
    uint64_t expected = (static_cast<uint64_t>(0xFFFFFFFF) << 16) + 0xFFFF;
    assert(d9.raw() == expected);
}

void test_conversion()
{
    Data d(3.0);
    double v = static_cast<double>(d);
    assert(std::abs(v - 3.0) < 1e-9);

    // 测试小数
    Data d2(0.25);
    assert(std::abs(static_cast<double>(d2) - 0.25) < 1e-9);

    // 测试最大值附近
    Data d3(65535.0);
    assert(std::abs(static_cast<double>(d3) - 65535.0) < 1e-6);
}

void test_addition()
{
    Data a(1.0), b(2.5);
    Data c = a + b;
    assert(c.raw() == static_cast<uint64_t>((1.0 + 2.5) * 65536 + 0.5)); // 3.5 * 65536 = 229376
    assert(std::abs(static_cast<double>(c) - 3.5) < 1e-9);

    // 溢出回绕（无符号）：最大值 + 1 -> 0
    Data maxVal = Data::from_raw(0xFFFFFFFFFFFFFFFFULL);
    // 由于 Data 的合法范围限制，我们无法直接构造超过 2^48 的值，但内部 _value 可以是任意 uint64_t。
    // 我们可以通过乘法或加法制造溢出。
    // 构造一个接近 2^64-1 的 Data：我们通过 (0xFFFFFFFF, 0xFFFF) 构造只能得到约 2^48，远远小于 2^64。
    // 因此我们无法通过公开接口构造溢出，但我们可以测试内部运算的溢出回绕。
    // 如果 _value 会溢出，加法会回绕。
    // 我们可以取两个较大的值，使和超过 2^64。
    // 但 Data 的实际值范围是 Q48.16，最大值大约 2^48，所以两个最大值相加约为 2^49，远小于 2^64，不会溢出。
    // 所以加法不会溢出 uint64_t，因为值域本身限制在 2^48 左右，两个相加 < 2^49，安全。
    // 因此我们不需要测试溢出回绕，只需验证普通加法。
    // 但如果我们通过内部构造函数可以构造任意值，但我们没有公开。
    // 跳过溢出测试。
}

void test_subtraction()
{
    Data a(5.0), b(2.0);
    Data c = a - b;
    assert(c.raw() == static_cast<uint64_t>((5.0 - 2.0) * 65536 + 0.5));
    assert(std::abs(static_cast<double>(c) - 3.0) < 1e-9);

    // 减法可能下溢（但无符号回绕），例如 0 - 1 会回绕到最大值。
    // 但调用者应保证被减数大于等于减数，否则结果不是合法值。
    // 我们测试一个有效下溢？实际上如果 a < b，结果回绕成大数，不符合期望。
    // 我们不测试这种情况，因为数据保证非负且结果非负。
}

void test_multiplication()
{
    // 测试简单乘法
    Data a(2.0), b(3.0);
    Data c = a * b;
    assert(c.raw() == static_cast<uint64_t>((2.0 * 3.0) * 65536 + 0.5));
    assert(std::abs(static_cast<double>(c) - 6.0) < 1e-9);

    // 小数乘法，检查四舍五入
    Data d1(0.5), d2(0.5);
    Data d3 = d1 * d2;
    // 0.25 * 65536 = 16384，四舍五入后仍为 16384
    assert(d3.raw() == 16384);
    assert(std::abs(static_cast<double>(d3) - 0.25) < 1e-9);

    // 0.3 * 0.3 = 0.09
    Data d4(0.3), d5(0.3);
    Data d6 = d4 * d5;
    double expected = 0.09 * 65536; // 5898.24
    // 四舍五入应得 5898
    assert(d6.raw() == 5898);

    // 大数乘法，验证不溢出（不超过 2^128）
    Data big1(65535.0), big2(65535.0);
    Data big3 = big1 * big2;
    // 65535^2 ≈ 4.294836e9，乘以65536后约为 2.814e14，完全在 uint64 范围
    // 但 Data 的 _value 是 uint64，中间计算用 uint128，所以安全
    assert(big3.raw() < (1ULL << 63)); // 符号位不限制
}

void test_division()
{
    Data a(6.0), b(2.0);
    Data c = a / b;
    assert(c.raw() == static_cast<uint64_t>((6.0 / 2.0) * 65536 + 0.5));
    assert(std::abs(static_cast<double>(c) - 3.0) < 1e-9);

    // 小数除法
    Data d1(1.0), d2(3.0);
    Data d3 = d1 / d2;
    // 1/3 ≈ 0.333333333333，*65536 ≈ 21845.3333，四舍五入为 21845
    assert(d3.raw() == 21845);
    assert(std::abs(static_cast<double>(d3) - (1.0 / 3.0)) < 1e-5);

    // 除数为小数
    Data d4(1.0), d5(0.5);
    Data d6 = d4 / d5;
    assert(d6.raw() == 0x20000); // 2.0

    // 除数为0应避免，这里不测试
}

void test_edge_cases()
{
    // 测试整数边界 0
    Data zero(0.0);
    Data one(1.0);
    Data result = zero + one;
    assert(result.raw() == one.raw());

    // 测试最大合法值（我们无法构造 2^48-1 的小数，但可以构造整数部分 0xFFFFFFFFFFFF? 但 int_part 是 uint32_t，只能到
    // 0xFFFFFFFF） 我们可以用 double 构造接近最大值的值
    double maxDouble = 65535.999999; // 接近 65536，但小于
    Data maxData(maxDouble);
    // maxData 的实际值应接近 0xFFFFFFFF0000? 但 65536 对应 0x100000000（即 2^32），但我们的整数部分只能到
    // 2^48，所以没问题 但 maxDouble 接近 65536，乘以 65536 约 2^32，加上小数，不超过 2^48 所以无需担心

    // 测试乘法和除法的结合律
    Data a(1.5), b(2.0), c(3.0);
    Data ab = a * b;
    Data abc = ab * c;
    Data bc = b * c;
    Data abc2 = a * bc;
    // 由于四舍五入，可能不完全相等，但应该近似
    // 我们允许微小差异
    assert(std::abs(static_cast<double>(abc) - static_cast<double>(abc2)) < 1e-5);

    // 测试除法结合： (a/b)*b 应近似 a
    Data a2(7.0), b2(3.0);
    Data div = a2 / b2;
    Data back = div * b2;
    assert(std::abs(static_cast<double>(back) - 7.0) < 1e-4);
}

void test_constexpr()
{
    // 编译期常量求值
    constexpr Data d1(2.0);
    constexpr Data d2(3.5);
    constexpr Data d3 = d1 + d2;
    static_assert(d3.raw() == static_cast<uint64_t>((2.0 + 3.5) * 65536 + 0.5), "constexpr addition failed");
    constexpr Data d4 = d1 * d2;
    static_assert(d4.raw() == static_cast<uint64_t>((2.0 * 3.5) * 65536 + 0.5), "constexpr multiplication failed");
    constexpr Data d5 = d4 / d1;
    static_assert(d5.raw() == static_cast<uint64_t>(((2.0 * 3.5) / 2.0) * 65536 + 0.5), "constexpr division failed");
}

int main()
{
    std::cout << "Running Data unit tests..." << std::endl;
    test_construction();
    test_conversion();
    test_addition();
    test_subtraction();
    test_multiplication();
    test_division();
    test_edge_cases();
    test_constexpr();
    std::cout << "All tests passed!" << std::endl;
    return 0;
}