#include "exec.hpp"

int main()
{
    std::vector<Data> dt(8192 * 1024);
    printf("Reading random data from /dev/urandom...\n");
    FILE *fp = fopen("/dev/urandom", "rb");
    if (!fp)
    {
        perror("fopen");
        return 1;
    }
    size_t read = fread(dt.data(), sizeof(Data), 8192 * 1024, fp);
    if (read != 8192 * 1024)
    {
        perror("fread");
        return 1;
    }
    fclose(fp);
    getchar();
    Memory mem = Memory(std::move(dt));
    boot(mem);
    return 0;
}
