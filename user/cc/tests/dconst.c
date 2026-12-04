/*
 * Double constants as 32 bit word pairs.
 *
 * cc1 splits a double into two words when it is an immediate operand
 * (config/out-m68k.c:output_move_double); with -O that is every constant that
 * is returned, used as an operand, passed as an argument or assigned to a
 * local, and without -O it is the 2^32 / 2^64 correction of the unsigned to
 * double conversion.  The split depends on the host word order of the
 * machine that runs cc1: a cc1 built with the wrong host configuration swaps
 * the two words, and the program then sees a denormal in place of the
 * constant.
 *
 * The results are compared word by word with big endian bit patterns written
 * as integers, so the check does not rely on the constants it tests.  The
 * inputs come from argc, so nothing is folded.  Run with and without -O.
 */
#include <stdio.h>
#include <stdlib.h>

union dw {
    double d;
    unsigned long w[2];
};

static int fails;

static void words(const char *what, double d, unsigned long hi, unsigned long lo)
{
    union dw u;

    u.d = d;
    if (u.w[0] != hi || u.w[1] != lo) {
        printf("FAIL %s: %08lx %08lx want %08lx %08lx\n", what,
               u.w[0], u.w[1], hi, lo);
        fails++;
    }
}

static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

double ret25(void) { return 2.5; }
double ret01(void) { return 0.1; }
double ret15(void) { return 1.5; }
double addc(double x) { return x + 1.5; }
double mulc(double x) { return x * 0.25; }
double sub(double a, double b) { return a - b; }
double callc(double x) { return sub(3.25, x); }

double loc(int z)
{
    double d = 6.75;

    if (z)
        d = 1.0;
    return d;
}

double u2d(unsigned long u) { return u; }
double ull2d(unsigned long long u) { return u; }

int main(int argc, char **argv)
{
    int z = argc - 1;               /* 0, but not known to the compiler */
    double x = (double)(argc + 1);  /* 2.0 */
    unsigned long u;
    unsigned long long v;
    union dw l;

    /* constants returned in d0/d1 */
    words("return 2.5", ret25(), 0x40040000UL, 0UL);
    words("return 1.5", ret15(), 0x3ff80000UL, 0UL);
    /* a non-zero low word: a swap cannot hide behind a zero half */
    words("return 0.1", ret01(), 0x3fb99999UL, 0x9999999aUL);

    /* immediate operands */
    words("x + 1.5", addc(x), 0x400c0000UL, 0UL);
    words("x * 0.25", mulc(x), 0x3fe00000UL, 0UL);

    /* constant argument */
    words("sub(3.25, x)", callc(x), 0x3ff40000UL, 0UL);

    /* local initialised to a constant and conditionally reassigned */
    words("local 6.75", loc(z), 0x401b0000UL, 0UL);
    words("local 1.0", loc(z + 1), 0x3ff00000UL, 0UL);

    /* the same results as whole doubles, from integer arithmetic only */
    check("ret1.5 whole", ret15() == (double)(argc + 2) / (double)(argc + 1));
    check("x+1.5 whole", addc(x) == (double)(argc * 5 + 2) / (double)(argc + 1));

    /* unsigned to double: the 2^32 correction for the values >= 2^31 */
    u = 0x80000000UL + z;
    words("u2d 0x80000000", u2d(u), 0x41e00000UL, 0UL);
    u = 0xffffffffUL - z;
    words("u2d 0xffffffff", u2d(u), 0x41efffffUL, 0xffe00000UL);
    u = 0x7fffffffUL + z;
    words("u2d 0x7fffffff", u2d(u), 0x41dfffffUL, 0xffc00000UL);

    /* unsigned long long: the 2^64 correction goes through __floatdidf */
    v = 1ULL << (63 + z);
    words("ull2d 2^63", ull2d(v), 0x43e00000UL, 0UL);
    v = 1ULL << (32 + z);
    words("ull2d 2^32", ull2d(v), 0x41f00000UL, 0UL);

    /* literals above 2^53: cc1 reads them with the libc atof, on the Mac
       that is the libc of the machine itself */
    words("literal 2^63", 9223372036854775808.0, 0x43e00000UL, 0UL);
    words("literal 2^64", 18446744073709551616.0, 0x43f00000UL, 0UL);
    words("atof 2^63", atof("9223372036854775808.0"), 0x43e00000UL, 0UL);
    words("atof 2^63 int", atof("9223372036854775808"), 0x43e00000UL, 0UL);
    words("atof 2^32+.5", atof("4294967296.5"), 0x41f00000UL, 0x00080000UL);
    words("atof 0.1", atof("0.1"), 0x3fb99999UL, 0x9999999aUL);

    /* big endian layout of a double in memory: high word first */
    l.d = ret15();
    check("layout hi", l.w[0] == 0x3ff80000UL);
    check("layout lo", l.w[1] == 0UL);

    if (fails == 0)
        printf("dconst ok\n");
    else
        printf("dconst FAILED %d\n", fails);
    return fails != 0;
}
