/*
 * What a 68000 (no 32 bit multiply or divide, no FPU, big endian, 16 bit
 * alignment) asks of the compiler and of the libgcc it is linked with:
 * struct and many-argument calls, variable arguments, library arithmetic,
 * shifts, signedness and memory layout.  Every input depends on argc, so
 * nothing is folded; z is always 0 when the test is run without arguments.
 * Prints "abi ok", or one line per failed check.
 */
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

static int fails;

static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

/* ---- structs by value ---- */
struct small { char c; short s; long l; };
struct big { long a[10]; double d; };

static struct small mk_small(int z)
{
    struct small r;

    r.c = (char)(-5 + z);
    r.s = (short)(-300 + z);
    r.l = 0x12345678L + z;
    return r;
}

static long sum_small(struct small s)
{
    return s.c + s.s + s.l;
}

static struct big mk_big(int z)
{
    struct big b;
    int i;

    for (i = 0; i < 10; i++)
        b.a[i] = i * i + z;
    b.d = 2.5 + z;
    return b;
}

static double sum_big(struct big b)
{
    int i;
    double t = b.d;

    for (i = 0; i < 10; i++)
        t += b.a[i];
    return t;
}

/* ---- arguments of every size, on the stack ---- */
static double many(char c, short s, long l, float f, double d, long long ll,
                   unsigned char uc, unsigned short us)
{
    return c + s + l + f + d + (double)ll + uc + us;
}

static long long wide_args(long long a, int b, long long c, char d)
{
    return a + b + c + d;
}

/* ---- variable arguments: char/short promote to int, float to double ---- */
static double vsum(const char *fmt, ...)
{
    va_list ap;
    double t = 0.0;

    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        switch (*fmt) {
        case 'i': t += va_arg(ap, int); break;
        case 'l': t += (double)va_arg(ap, long long); break;
        case 'd': t += va_arg(ap, double); break;
        case 's': t += strlen(va_arg(ap, char *)); break;
        }
    }
    va_end(ap);
    return t;
}

/* ---- function pointers and recursion ---- */
static int fib(int n)
{
    return n < 2 ? n : fib(n - 1) + fib(n - 2);
}

static int twice(int x) { return 2 * x; }
static int neg(int x) { return -x; }
static int (*ops[2])(int) = { twice, neg };

int main(int argc, char **argv)
{
    int z = argc - 1;
    long x, y;
    unsigned long ux, uy;
    long long a, b;
    unsigned long long ua;
    char sc;
    unsigned char uc;
    short ss;
    unsigned short us;
    union { long l; unsigned char b[4]; } ul;
    union { short s; unsigned char b[2]; } us2;
    union { long long q; unsigned char b[8]; } uq;
    int n;

    /* structs */
    check("small", sum_small(mk_small(z)) == -5 - 300 + 0x12345678L);
    check("big", sum_big(mk_big(z)) == 287.5);

    /* many arguments */
    check("many", many(-1 + z, -2, 3, 0.5f, 1.25, -4LL, 200, 60000) == 60197.75);
    check("wide_args", wide_args(0x100000000LL + z, -1, -0x200000000LL, 'A')
                       == -0x100000000LL + 64);

    /* variable arguments */
    check("vsum", vsum("ildis", 1 + z, 0x200000000LL, 2.5, 'A', "abc")
                  == 1 + 8589934592.0 + 2.5 + 65 + 3);

    /* 32 bit multiply, divide and remainder by library calls */
    x = -7 + z;
    y = 2;
    check("div", x / y == -3);
    check("mod", x % y == -1);
    check("mul", x * y == -14);
    check("mul big", (long)(65537L * (65537L + z)) == 131073L);
    ux = 0xfffffff9UL + z;
    uy = 10;
    check("udiv", ux / uy == 429496728UL);
    check("umod", ux % uy == 9);
    check("udiv 2", ux / 2 == 0x7ffffffcUL);
    check("umul", (unsigned long)(ux * 3) == 0xffffffebUL);
    check("div by neg", 100 / (-7 + z) == -14);
    check("mod by neg", 100 % (-7 + z) == 2);

    /* shifts by a count that is not known */
    n = 31 + z;
    check("shl", (unsigned long)(1UL << n) == 0x80000000UL);
    check("shr signed", (-16L >> (2 + z)) == -4);
    check("shr unsigned", (0x80000000UL >> n) == 1);
    n = 0 + z;
    check("shift 0", (5L << n) == 5 && (5L >> n) == 5);
    n = 40 + z;
    check("shl ll", (int)((1LL << n) >> 32) == 0x100);
    check("shr ll", (-(1LL << 40) >> n) == -1);
    check("ushr ll", ((unsigned long long)1 << 63 >> (63 + z)) == 1);

    /* signedness and promotion */
    sc = (char)(0xff - z);
    uc = (unsigned char)(0xff - z);
    ss = (short)(0xffff - z);
    us = (unsigned short)(0xffff - z);
    check("char signed", sc < 0 && (int)sc == -1);
    check("uchar", uc == 255 && (int)uc == 255);
    check("short signed", ss < 0 && (long)ss == -1);
    check("ushort + 1", (long)us + 1 == 0x10000L);
    check("ushort promote", us > 0 && (us + 1) > 0);
    check("unsigned cmp", (unsigned long)(-1L + z) > 1UL);
    check("signed cmp", (-1L + z) < 1L);
    check("mixed cmp", (-1L + z) > 1UL);
    check("char arith", (char)(sc + 2) == 1);
    check("uchar wrap", (unsigned char)(uc + 2) == 1);

    /* memory layout: big endian */
    ul.l = 0x01020304L + z;
    check("long bytes", ul.b[0] == 1 && ul.b[1] == 2 && ul.b[2] == 3 && ul.b[3] == 4);
    us2.s = 0x0102 + z;
    check("short bytes", us2.b[0] == 1 && us2.b[1] == 2);
    uq.q = 0x0102030405060708LL + z;
    check("ll bytes", uq.b[0] == 1 && uq.b[3] == 4 && uq.b[4] == 5 && uq.b[7] == 8);

    /* 64 bit */
    a = 0x123456789abcdefLL + z;
    b = 1000003LL;
    check("ll add", a + b == 0x123456789abcdefLL + 1000003LL);
    check("ll sub", a - b == 0x123456789abcdefLL - 1000003LL);
    check("ll mul", (a * 3) == 0x369d0369d0369cdLL);
    check("ll div", a / b == 0x123456789abcdefLL / 1000003LL);
    check("ll mod", a % b == 0x123456789abcdefLL % 1000003LL);
    check("ll cmp", (-1LL + z) < 0 && (unsigned long long)(-1LL + z) > 1ULL);
    check("ll cmp hi", (a >> 32) == 0x1234567);
    check("ll neg", -a == -(0x123456789abcdefLL));
    ua = 0xffffffffffffffffULL - z;
    check("ull max", ua + 1 == 0 && ua > 0xffffffff00000000ULL);
    check("ll to double", (double)(1LL << (40 + z)) == 1099511627776.0);
    check("double to ll", (long long)(1099511627776.5 + z) == 1099511627776LL);
    check("neg ll to double", (double)(-(1LL << 40)) == -1099511627776.0);
    check("ull to double", (double)(1ULL << (63 + z)) == 9223372036854775808.0);
    check("double to ll neg", (long long)(-4294967296.5 - z) == -4294967296LL);

    /* calls */
    check("fib", fib(20 + z) == 6765);
    check("fn ptr", ops[0](21 + z) == 42 && ops[1](5 + z) == -5);

    if (fails == 0)
        printf("abi ok\n");
    else
        printf("abi FAILED %d\n", fails);
    return fails != 0;
}
