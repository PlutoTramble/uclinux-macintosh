/*
 * Integer <-> floating point conversions and double arguments, checked with
 * numeric comparisons (never through printf of a float, except the one
 * check on purpose).  The inputs come from tables, so the compiler cannot
 * fold anything.
 *
 * The first bug this test is for: math.h declared nothing, sqrt() was
 * "int sqrt()" and printf ("%f %f", sqrt (2.0), x) lost half of the first
 * double.
 */
#include <stdio.h>
#include <string.h>
#include <math.h>

static unsigned long uv[] = { 0, 1, 7, 0x7fffffffUL, 0x80000000UL,
                              0x80000001UL, 0xfffffffeUL, 0xffffffffUL };
static long sv[] = { 0, 7, -7, 0x7fffffffL, -0x7fffffffL, -0x7fffffffL - 1 };

static int fails;

static void check(const char *what, int i, int ok)
{
    if (!ok) {
        printf("FAIL %s %d\n", what, i);
        fails++;
    }
}

/* a value from 16 bit halves: only small, signed conversions are used */
static double from_u(unsigned long u)
{
    return (double)(long)(u >> 16) * 65536.0 + (double)(long)(u & 0xffff);
}

static double from_s(long s)
{
    return (double)(s >> 16) * 65536.0 + (double)(long)(s & 0xffff);
}

/* the double after one more argument that is not a double */
static int mixed(int argc)
{
    char buf[80];
    unsigned long u = 7 + (argc - 1);

    sprintf(buf, "%d %f %d %f %d", argc, sqrt(6.25), argc + 1,
            (double)u / 4, argc + 2);
    return strcmp(buf, "1 2.50000 2 1.75000 3") == 0;
}

int main(int argc, char **argv)
{
    int i;
    int nu = sizeof uv / sizeof uv[0];
    int ns = sizeof sv / sizeof sv[0];

    for (i = 0; i < nu; i++) {
        unsigned long u = uv[i] + (argc - 1);
        double ref = from_u(u);
        double d = (double)u;
        float f = (float)u;
        double fd = f;
        double err = fd - ref;

        check("u2d", i, d == ref);
        check("u2d cmp", i, d >= 0.0);
        check("d2u", i, (unsigned long)d == u);
        if (err < 0.0)
            err = -err;
        check("u2f", i, err <= ref / 8388608.0);
        check("u/3", i, d / 3.0 == ref / 3.0);
        check("u*2", i, d * 2.0 == ref + ref);
        check("u<", i, (d < 2147483648.0) == (u < 0x80000000UL));
    }

    for (i = 0; i < ns; i++) {
        long s = sv[i] + (argc - 1);
        double ref = from_s(s);
        double d = (double)s;
        float f = (float)s;
        double fd = f;
        double err = fd - ref;

        check("s2d", i, d == ref);
        check("d2s", i, (long)d == s);
        if (err < 0.0)
            err = -err;
        check("s2f", i, err <= (ref < 0.0 ? -ref : ref) / 8388608.0);
        check("s<", i, (d < 0.0) == (s < 0));
    }

    /* int arguments of a prototyped libm function become doubles */
    check("sqrt(int)", 0, fabs(sqrt(4) - 2.0) < 0.000001);
    check("sqrt", 0, fabs(sqrt(2.0) * sqrt(2.0) - 2.0) < 0.000001);
    check("pow(int)", 0, pow(2, 10) == 1024.0);

    check("printf mixed", 0, mixed(argc));

    if (fails == 0)
        printf("uconv ok\n");
    else
        printf("uconv FAILED %d\n", fails);
    return fails != 0;
}
