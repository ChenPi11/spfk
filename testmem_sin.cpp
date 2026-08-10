#include "mem.hpp"
#include <iomanip>

int main()
{
    Memory mem;

    for (int i = 0; i < 100; ++i)
    {
        double x = static_cast<double>(i);
        mem.mem[i] = Data(std::abs(std::sin(x / 10)));
    }

    for (int i = 0; i < 1000; i++)
    {
        double x = static_cast<double>(i) / 10; // 用更细的粒度测试读取
        Data ptr = Data(x);
        auto sp = mem.get(ptr);
        double exp_val = sp.expectation();
        double true_val = std::abs(std::sin(x / 10));
        std::cout << std::setprecision(10) << exp_val << " " << true_val << "\n";
    }
}