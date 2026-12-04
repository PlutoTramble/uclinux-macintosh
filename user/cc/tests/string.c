#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad = 0;

static int sgn(int x)
{
    return x < 0 ? -1 : x > 0 ? 1 : 0;
}

static void check(const char *what, int got, int want)
{
    if (got != want) {
        printf("BAD %s: %d (want %d)\n", what, got, want);
        bad = 1;
    }
}

int main(void)
{
    char buf[32];
    char dst[16];
    char *p;
    char *q;
    char *t;
    int i;

    check("strlen", (int)strlen("hello"), 5);
    check("strlen0", (int)strlen(""), 0);

    strcpy(buf, "abc");
    printf("%s\n", buf);
    strcat(buf, "def");
    printf("%s %d\n", buf, (int)strlen(buf));
    strncat(buf, "ghijkl", 2);
    printf("%s\n", buf);

    memset(dst, 'x', sizeof(dst));
    strncpy(dst, "hi", 5);
    check("strncpy1", dst[0], 'h');
    check("strncpy2", dst[1], 'i');
    check("strncpy3", dst[2], 0);
    check("strncpy4", dst[4], 0);
    check("strncpy5", dst[5], 'x');

    printf("%d %d %d\n", sgn(strcmp("abc", "abd")), sgn(strcmp("abc", "abc")),
           sgn(strcmp("abd", "abc")));
    printf("%d %d %d\n", sgn(strcmp("ab", "abc")), sgn(strcmp("abc", "ab")),
           sgn(strcmp("", "")));
    printf("%d %d\n", sgn(strncmp("abcd", "abcf", 3)),
           sgn(strncmp("abcd", "abcf", 4)));

    p = strchr("hello world", 'o');
    printf("%s\n", p);
    p = strrchr("hello world", 'o');
    printf("%s\n", p);
    check("strchr none", strchr("hello", 'z') == NULL, 1);
    check("strrchr none", strrchr("hello", 'z') == NULL, 1);
    p = "hello";
    check("strchr nul", strchr(p, 0) == p + 5, 1);

    p = strstr("one two three", "two");
    printf("%s\n", p);
    check("strstr none", strstr("one two", "xyz") == NULL, 1);
    p = "abc";
    check("strstr empty", strstr(p, "") == p, 1);

    strcpy(buf, "a,b;;c d");
    t = strtok(buf, ",; ");
    while (t != NULL) {
        printf("[%s]", t);
        t = strtok(NULL, ",; ");
    }
    printf("\n");

    q = strdup("duplicate");
    if (q == NULL) {
        printf("BAD strdup\n");
        return 1;
    }
    printf("%s\n", q);
    check("strdup copy", q != NULL && strcmp(q, "duplicate"), 0);
    free(q);

    for (i = 0; i < 10; i++)
        buf[i] = '0' + i;
    buf[10] = 0;
    memcpy(dst, buf, 6);
    dst[6] = 0;
    printf("%s\n", dst);

    memmove(buf + 2, buf, 6);
    buf[10] = 0;
    printf("%s\n", buf);
    for (i = 0; i < 10; i++)
        buf[i] = '0' + i;
    memmove(buf, buf + 3, 6);
    printf("%s\n", buf);

    memset(dst, 'z', 4);
    dst[4] = 0;
    printf("%s\n", dst);

    check("memcmp eq", memcmp("abcd", "abcd", 4), 0);
    printf("%d %d\n", sgn(memcmp("abcd", "abce", 4)),
           sgn(memcmp("abce", "abcd", 4)));
    check("memcmp prefix", memcmp("abcd", "abce", 3), 0);

    p = (char *)memchr("hello world", 'w', 11);
    printf("%s\n", p);
    check("memchr none", memchr("hello", 'z', 5) == NULL, 1);

    if (bad)
        return 1;
    printf("string done\n");
    return 0;
}
