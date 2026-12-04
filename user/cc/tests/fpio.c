/*
 * Floating point <-> text: atof, strtod, sscanf and printf with explicit
 * precision and width.  Parsing is checked with a tolerance; printing with
 * the exact text the C standard prescribes.  The default precision of %f is
 * left out on purpose (the test libc.c has it).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int fails;

static void near(const char *what, double got, double want)
{
    double err = got - want;

    if (err < 0.0)
        err = -err;
    if (want < 0.0)
        want = -want;
    if (!(err <= 0.000000001 * (1.0 + want))) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

static void text(const char *what, const char *got, const char *want)
{
    if (strcmp(got, want) != 0) {
        printf("FAIL %s: [%s] want [%s]\n", what, got, want);
        fails++;
    }
}

static void is(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

struct num { const char *s; double v; };
static struct num nums[] = {
    { "0", 0.0 }, { "1", 1.0 }, { "-1", -1.0 }, { "3.14159", 3.14159 },
    { "-2.5e3", -2500.0 }, { "  .5", 0.5 }, { "1e-3", 0.001 },
    { "+7.25", 7.25 }, { "123456789.125", 123456789.125 },
    { "4294967296", 4294967296.0 }, { "2147483648", 2147483648.0 },
    { "0.000001", 0.000001 }, { "1E3", 1000.0 }, { "65536.5", 65536.5 }
};

int main(int argc, char **argv)
{
    char buf[80];
    char *end;
    double a, b;
    int i, n, k;

    for (i = 0; i < (int)(sizeof nums / sizeof nums[0]); i++) {
        sprintf(buf, "atof %s", nums[i].s);
        near(buf, atof(nums[i].s), nums[i].v);
        sprintf(buf, "strtod %s", nums[i].s);
        near(buf, strtod(nums[i].s, &end), nums[i].v);
        is("strtod end", *end == '\0');
    }

    near("strtod tail", strtod("12.5abc", &end), 12.5);
    text("strtod end text", end, "abc");
    strtod("abc", &end);
    is("strtod none", end != NULL && *end == 'a');
    near("atof none", atof("xyz"), 0.0);

    /* printing with an explicit precision and width */
    a = 3.14159 + (argc - 1);
    sprintf(buf, "%.2f", a);
    text("%.2f", buf, "3.14");
    sprintf(buf, "%.3f", -1.5 - (argc - 1));
    text("%.3f neg", buf, "-1.500");
    sprintf(buf, "%8.2f|", a);
    text("%8.2f", buf, "    3.14|");
    sprintf(buf, "%-8.2f|", a);
    text("%-8.2f", buf, "3.14    |");
    sprintf(buf, "%.1f", 0.25 + (argc - 1));
    is("%.1f half", strcmp(buf, "0.3") == 0 || strcmp(buf, "0.2") == 0);
    sprintf(buf, "%.6f", 0.000123 + (argc - 1));
    text("%.6f small", buf, "0.000123");
    sprintf(buf, "%.3f", 1234567.891 + (argc - 1));
    text("%.3f large", buf, "1234567.891");
    sprintf(buf, "%.2f", 4294967296.0 + (argc - 1));
    text("%.2f 2^32", buf, "4294967296.00");
    sprintf(buf, "%.2f", 2147483648.0 + (argc - 1));
    text("%.2f 2^31", buf, "2147483648.00");
    sprintf(buf, "%.2f", 0.0 + (argc - 1));
    text("%.2f zero", buf, "0.00");
    sprintf(buf, "%.2f", 99.999 + (argc - 1));
    text("%.2f carry", buf, "100.00");

    /* several doubles with other arguments between them */
    sprintf(buf, "%d:%.1f:%s:%.2f:%c", argc, 1.5 * argc, "x", 0.25 * argc, 'y');
    text("mixed", buf, "1:1.5:x:0.25:y");

    /* a number printed and read back */
    for (i = 1; i <= 9; i++) {
        double v = (double)i / 7.0;

        sprintf(buf, "%.9f", v);
        near("round trip", atof(buf), v);
    }

    /* sscanf */
    n = sscanf("3.5 -2.25e1 7", "%lf %lf %d", &a, &b, &k);
    is("sscanf count", n == 3);
    near("sscanf a", a, 3.5);
    near("sscanf b", b, -22.5);
    is("sscanf int", k == 7);
    n = sscanf("x", "%lf", &a);
    is("sscanf none", n == 0);

    if (fails == 0)
        printf("fpio ok\n");
    else
        printf("fpio FAILED %d\n", fails);
    return fails != 0;
}
