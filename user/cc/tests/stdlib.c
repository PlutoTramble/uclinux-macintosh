#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad = 0;

static void check(const char *what, long got, long want)
{
    if (got != want) {
        printf("BAD %s: %ld (want %ld)\n", what, got, want);
        bad = 1;
    }
}

static int cmpint(const void *a, const void *b)
{
    int x = *(const int *)a;
    int y = *(const int *)b;

    return x < y ? -1 : x > y ? 1 : 0;
}

int main(void)
{
    int v[8];
    int key;
    int i;
    int *found;
    char *end;
    char *p;
    char *q;
    long *lp;

    printf("%d %d %d\n", atoi("123"), atoi("  -45"), atoi("12abc"));
    printf("%ld %ld\n", atol("1234567"), atol("-89"));
    check("atoi junk", atoi("abc"), 0);

    printf("%ld %ld %ld\n", strtol("777", NULL, 10), strtol("-ff", NULL, 16),
           strtol("0x1A", NULL, 0));
    printf("%ld %ld\n", strtol("0755", NULL, 0), strtol("101", NULL, 2));
    end = NULL;
    printf("%ld ", strtol("42rest", &end, 10));
    printf("%s\n", end);
    end = NULL;
    strtol("nothing", &end, 10);
    printf("%s\n", end);
    printf("%lu %lu\n", strtoul("4000000000", NULL, 10),
           strtoul("ff", &end, 16));
    check("strtoul end", *end, 0);

    printf("%d %d %ld %ld\n", abs(-5), abs(5), labs(-70000L), labs(70000L));

    v[0] = 5; v[1] = 3; v[2] = 9; v[3] = 1;
    v[4] = 7; v[5] = 3; v[6] = 0; v[7] = 8;
    qsort(v, 8, sizeof(int), cmpint);
    for (i = 0; i < 8; i++)
        printf("%d ", v[i]);
    printf("\n");
    for (i = 1; i < 8; i++)
        check("sorted", v[i - 1] <= v[i], 1);

    key = 7;
    found = (int *)bsearch(&key, v, 8, sizeof(int), cmpint);
    printf("%d %d\n", found != NULL, found != NULL ? (int)(found - v) : -1);
    key = 4;
    found = (int *)bsearch(&key, v, 8, sizeof(int), cmpint);
    printf("%d\n", found != NULL);

    p = (char *)malloc(100);
    if (p == NULL) {
        printf("BAD malloc\n");
        return 1;
    }
    memset(p, 'a', 100);
    p[99] = 0;
    check("malloc len", (long)strlen(p), 99);
    free(p);

    lp = (long *)calloc(10, sizeof(long));
    if (lp == NULL) {
        printf("BAD calloc\n");
        return 1;
    }
    for (i = 0; i < 10; i++)
        check("calloc zero", lp[i], 0);
    lp[9] = 99;
    free(lp);

    p = (char *)malloc(8);
    if (p == NULL) {
        printf("BAD malloc 8\n");
        return 1;
    }
    strcpy(p, "grow me");
    q = (char *)realloc(p, 200);
    if (q == NULL) {
        printf("BAD realloc\n");
        return 1;
    }
    printf("%s\n", q);
    q[7] = '!';
    memset(q + 8, 'b', 191);
    q[199] = 0;
    check("realloc len", (long)strlen(q), 199);
    check("realloc keep", strncmp(q, "grow me!", 8), 0);
    free(q);

    check("getenv missing", getenv("NO_SUCH_VARIABLE_XYZ") == NULL, 1);

    if (bad)
        return 1;
    printf("stdlib done\n");
    return 0;
}
