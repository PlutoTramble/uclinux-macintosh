/*
 * libm on a 68000 without FPU (software floating point): results are
 * compared with a tolerance, never as text.  The arguments come from a
 * table, so nothing is folded by the compiler.
 */
#include <stdio.h>
#include <math.h>

static int fails;

/* relative tolerance 1e-9 (the library works to about 1e-15) */
static void near(const char *what, int i, double got, double want)
{
    double err = got - want;

    if (err < 0.0)
        err = -err;
    if (want < 0.0)
        want = -want;
    if (!(err <= 0.000000001 * (1.0 + want))) {
        printf("FAIL %s %d\n", what, i);
        fails++;
    }
}

static void is(const char *what, int i, int ok)
{
    if (!ok) {
        printf("FAIL %s %d\n", what, i);
        fails++;
    }
}

struct sq { double x, root; };
static struct sq squares[] = {
    { 0.0, 0.0 }, { 1.0, 1.0 }, { 4.0, 2.0 }, { 9.0, 3.0 }, { 144.0, 12.0 },
    { 0.25, 0.5 }, { 1048576.0, 1024.0 }, { 2.0, 1.41421356237309505 },
    { 3.0, 1.73205080756887729 }, { 1e-6, 1e-3 }, { 1e10, 1e5 }
};

struct f1 { double x, sin, cos, atan, exp, log, log10; };
static struct f1 t1[] = {
    { 1.0, 0.841470984807896507, 0.540302305868139717,
      0.785398163397448310, 2.71828182845904524, 0.0, 0.0 },
    { 0.5, 0.479425538604203000, 0.877582561890372716,
      0.463647609000806116, 1.64872127070012815, -0.693147180559945309,
      -0.301029995663981195 },
    { 2.0, 0.909297426825681695, -0.416146836547142387,
      1.10714871779409050, 7.38905609893065023, 0.693147180559945309,
      0.301029995663981195 },
    { 10.0, -0.544021110889369813, -0.839071529076452453,
      1.47112767430373459, 22026.4657948067166, 2.30258509299404568, 1.0 }
};

int main(int argc, char **argv)
{
    int i, e;
    int z = argc - 1;
    double ip, fp, m;

    for (i = 0; i < (int)(sizeof squares / sizeof squares[0]); i++) {
        double x = squares[i].x + z;
        double r = sqrt(x);

        near("sqrt", i, r, squares[i].root);
        /* the root squared gives the argument back */
        near("sqrt^2", i, r * r, x);
    }

    for (i = 0; i < (int)(sizeof t1 / sizeof t1[0]); i++) {
        double x = t1[i].x + z;

        near("sin", i, sin(x), t1[i].sin);
        near("cos", i, cos(x), t1[i].cos);
        near("atan", i, atan(x), t1[i].atan);
        near("exp", i, exp(x), t1[i].exp);
        near("log", i, log(x), t1[i].log);
        near("log10", i, log10(x), t1[i].log10);
        near("sin^2+cos^2", i, sin(x) * sin(x) + cos(x) * cos(x), 1.0);
        near("exp(log)", i, exp(log(x)), x);
    }

    near("tan", 0, tan(0.5 + z), 0.546302489843790513);
    near("atan2 q1", 0, atan2(1.0 + z, 1.0 + z), 0.785398163397448310);
    near("atan2 q2", 0, atan2(1.0 + z, -1.0 - z), 2.35619449019234492);
    near("atan2 q3", 0, atan2(-1.0 - z, -1.0 - z), -2.35619449019234492);
    near("atan2 q4", 0, atan2(-1.0 - z, 1.0 + z), -0.785398163397448310);
    near("asin", 0, asin(0.5 + z), 0.523598775598298873);
    near("acos", 0, acos(0.5 + z), 1.04719755119659775);
    near("sinh", 0, sinh(1.0 + z), 1.17520119364380146);
    near("cosh", 0, cosh(1.0 + z), 1.54308063481524378);
    near("tanh", 0, tanh(1.0 + z), 0.761594155955764888);
    near("pow", 0, pow(2.0 + z, 10.0), 1024.0);
    near("pow frac", 0, pow(2.0 + z, 0.5), 1.41421356237309505);
    near("pow neg", 0, pow(2.0 + z, -2.0), 0.25);
    near("pow int", 0, pow(3 + z, 4), 81.0);
    near("hypot", 0, hypot(3.0 + z, 4.0), 5.0);
    near("cbrt", 0, cbrt(27.0 + z), 3.0);
    near("cbrt neg", 0, cbrt(-8.0 - z), -2.0);

    /* signs, rounding and the integer/fraction split */
    near("fabs neg", 0, fabs(-2.5 - z), 2.5);
    near("fabs pos", 0, fabs(2.5 + z), 2.5);
    near("floor +", 0, floor(2.5 + z), 2.0);
    near("floor -", 0, floor(-2.5 - z), -3.0);
    near("ceil +", 0, ceil(2.5 + z), 3.0);
    near("ceil -", 0, ceil(-2.5 - z), -2.0);
    near("floor big", 0, floor(4294967296.5 + z), 4294967296.0);
    near("fmod", 0, fmod(7.5 + z, 2.0), 1.5);
    near("fmod neg", 0, fmod(-7.5 - z, 2.0), -1.5);

    fp = modf(3.75 + z, &ip);
    near("modf ip", 0, ip, 3.0);
    near("modf fp", 0, fp, 0.75);
    fp = modf(-3.75 - z, &ip);
    near("modf ip neg", 0, ip, -3.0);
    near("modf fp neg", 0, fp, -0.75);

    m = frexp(48.0 + z, &e);
    near("frexp m", 0, m, 0.75);
    is("frexp e", 0, e == 6);
    near("ldexp", 0, ldexp(0.75 + z, 6), 48.0);
    near("ldexp neg", 0, ldexp(1.0 + z, -3), 0.125);

    is("isnan", 0, !isnan(1.0 + z));
    is("finite", 0, isfinite(1.0 + z));

    if (fails == 0)
        printf("libm ok\n");
    else
        printf("libm FAILED %d\n", fails);
    return fails != 0;
}
