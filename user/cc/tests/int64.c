#include <stdio.h>

long long mix(long long a, long long b, int n)
{
    return (a * b) / 3 + (a % b) + (a << n) + (b >> n);
}

/* an initialised long long: the high word has to come first in memory */
long long g = 0x123456789LL;
unsigned long long ug = 0xfedcba9876543210ULL;

/* a constant wider than 32 bits, built at run time and in a register */
long long wide(int n)
{
    long long c = 0x1ffffffffLL;
    return c + n;
}

/* (int) of a long long takes the low word, whether it comes from a
   register, from memory or from a library call */
int low(long long x)
{
    return (int)x;
}

int main(void)
{
    unsigned long long u = 123456789012ULL;
    long long r = mix(1000000007LL, 998244353LL, 5);
    printf("%d %d\n", (int)(r % 1000), (int)(u % 97));
    printf("%x %x\n", (unsigned)g, (unsigned)(g >> 32));
    printf("%x %x\n", (unsigned)ug, (unsigned)(ug >> 32));
    printf("%x %x\n", (unsigned)wide(1), (unsigned)(wide(1) >> 32));
    printf("%d %d\n", low(g), (int)(g / 7));
    printf("%d\n", (int)(g % 1000000007LL));
    return 0;
}
