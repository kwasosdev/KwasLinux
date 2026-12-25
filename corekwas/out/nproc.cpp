#include "corekwas.hpp"

#include <cstdio>
#include <unistd.h>

int cmd_nproc(int argc, char** argv) {
    (void)argc;
    (void)argv;
    long n = ::sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 1) n = 1;
    std::printf("%ld\n", n);
    return 0;
}
