/* Host test for the Mac Plus fixes in uClinux/lib/libc (see the header of
   stdio2/printf.c and stdio2/scanf.c): runs the real stdio2/printf.c and
   stdio2/scanf.c against glibc.
   Built and run by libc-patch-check.sh.  */
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* the libc under test (this file sees the host <stdio.h>) */
struct ufile { int mode; char *out; const char *in; char *bufwrite; char *bufstart; };
extern int shim_vfnprintf(struct ufile *, size_t, const char *, va_list);
extern int shim_vfscanf(struct ufile *, const char *, va_list);

static int fails;

static int ulib_printf(char *out, const char *fmt, ...)
{
    struct ufile f;
    va_list ap;
    int n;

    f.mode = 0; f.out = out; f.in = 0;
    va_start(ap, fmt);
    n = shim_vfnprintf(&f, (size_t) -1, fmt, ap);
    va_end(ap);
    out[n < 0 ? 0 : n] = 0;
    return n;
}

static int ulib_sscanf(const char *in, const char *fmt, ...)
{
    struct ufile f;
    va_list ap;
    int n;

    f.mode = 0; f.out = 0; f.in = in;
    va_start(ap, fmt);
    n = shim_vfscanf(&f, fmt, ap);
    va_end(ap);
    return n;
}

static void check_printf(const char *fmt, int v)
{
    char want[128], got[128];
    int wn = snprintf(want, sizeof want, fmt, v);
    int gn = ulib_printf(got, fmt, v);

    if (wn != gn || strcmp(want, got)) {
        printf("FAIL printf(\"%s\", %d): want \"%s\" (%d), got \"%s\" (%d)\n",
               fmt, v, want, wn, got, gn);
        fails++;
    }
}

static void check_scanf(const char *in, const char *fmt)
{
    long a = -1, b = -1;
    unsigned wa = 0xdead, wb = 0xdead;
    char wc = 0, gc = 0;
    long ga = -1, gb = -1;
    int wn = sscanf(in, fmt, &wa, &wb, &wc);
    int gn = ulib_sscanf(in, fmt, &ga, &gb, &gc);

    (void) a; (void) b;
    /* the same number of conversions and the same values */
    if (wn != gn || (wn >= 1 && wa != (unsigned) ga)
        || (wn >= 2 && wb != (unsigned) gb)) {
        printf("FAIL sscanf(\"%s\", \"%s\"): want %d (%x %x), got %d (%lx %lx)\n",
               in, fmt, wn, wa, wb, gn, ga, gb);
        fails++;
    }
}

int main(void)
{
    /* the flags the libc supports; no 0 together with a precision or '-' */
    static const char *pf[] = {
        "%d", "%+d", "% d", "%5d", "%-5d|", "%05d", "%+5d", "%-+5d|",
        "%+05d", "% 05d", "% 5d", "%.3d", "%+.3d", "% .3d", "%5.3d",
        "%+8.3d", "%-6.3d|", "%-+8.3d|", "%x", "%X", "%5x", "%-5x|",
        "%05x", "%.4x", "%8.4x", "%o", "%5o", "%u", "%7u", "%-7u|",
        "x%dy", "%3d|", 0
    };
    static const int pv[] = { 0, 1, 7, 42, -7, -42, 12345, -12345, 99999 };
    static const char *si[] = {
        "0x1f", "0X1F", "1f", "0", "00x1", "0x0", "  0x1f",
        "ff 0x10", "12 34", "0x1f 0X1F 1f 0", 0
    };
    /* not checked: a bare "0x" at the end of the input (the libc reports
       end of input, glibc a failed match) */
    static const char *sf[] = { "%x", "%x %x", "%x%x", 0 };
    int i, j;

    for (i = 0; pf[i]; i++)
        for (j = 0; j < (int) (sizeof pv / sizeof pv[0]); j++) {
            /* unsigned conversions of negative values are not interesting */
            if (pv[j] < 0 && strpbrk(pf[i], "xXou"))
                continue;
            check_printf(pf[i], pv[j]);
        }
    for (i = 0; si[i]; i++)
        for (j = 0; sf[j]; j++)
            check_scanf(si[i], sf[j]);

    /* glibc versions differ on a 0x without a hex digit after it; the libc
       reads the 0 and stops after the x */
    {
        long v = -1;
        char c = 0;
        int n = ulib_sscanf("0xg", "%x%c", &v, &c);

        if (n != 2 || v != 0 || c != 'g') {
            printf("FAIL sscanf(\"0xg\", \"%%x%%c\"): got %d %lx %c\n", n, v, c);
            fails++;
        }
    }

    printf("%s\n", fails ? "libc-patch-check FAILED" : "libc-patch-check ok");
    return fails != 0;
}
