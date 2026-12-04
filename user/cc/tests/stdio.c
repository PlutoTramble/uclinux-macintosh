#include <stdio.h>
#include <string.h>

static int bad = 0;

static void expect(const char *got, const char *want)
{
    if (strcmp(got, want) != 0) {
        printf("BAD [%s] want [%s]\n", got, want);
        bad = 1;
    }
}

int main(void)
{
    char buf[80];
    char word[32];
    char ch;
    int a;
    int b;
    unsigned int x;
    unsigned int y;
    unsigned int z;
    unsigned int w;
    int n;

    sprintf(buf, "%d|%5d|%-5d|%05d|%+d", 42, 42, 42, 42, 42);
    puts(buf);
    expect(buf, "42|   42|42   |00042|+42");

    /* a '+' or ' ' sign is one more column, it must not eat a digit */
    sprintf(buf, "% d|%+5d|%+05d|%+d|%+.3d|% d", 42, 42, 42, -42, 7, 0);
    puts(buf);
    expect(buf, " 42|  +42|+0042|-42|+007| 0");

    sprintf(buf, "%-+5d|%5d|%05d|%.3d|%5.3d|%-5.3d|", 42, -42, -42, -7, 7, 7);
    puts(buf);
    expect(buf, "+42  |  -42|-0042|-007|  007|007  |");

    sprintf(buf, "%d %d %i", -7, 0, -2147483647);
    puts(buf);
    expect(buf, "-7 0 -2147483647");

    sprintf(buf, "%u %ld %lu", 4000000000U, -123456L, 3000000000UL);
    puts(buf);
    expect(buf, "4000000000 -123456 3000000000");

    sprintf(buf, "%x %X %o %x", 255, 255, 8, 0);
    puts(buf);
    expect(buf, "ff FF 10 0");

    sprintf(buf, "%c%c%c", 'a', 'b', 'c');
    puts(buf);
    expect(buf, "abc");

    sprintf(buf, "[%s][%-8s][%8s][%.3s]", "str", "left", "right", "truncate");
    puts(buf);
    expect(buf, "[str][left    ][   right][tru]");

    sprintf(buf, "100%% %s", "done");
    puts(buf);
    expect(buf, "100% done");

    n = sprintf(buf, "%s=%d", "len", 12345);
    printf("%d\n", n);
    if (n != 9)
        bad = 1;

    n = snprintf(buf, sizeof(buf), "%s-%d", "fits", 7);
    printf("%d %s\n", n, buf);
    expect(buf, "fits-7");

    a = 0;
    b = 0;
    x = 0;
    word[0] = 0;
    ch = 0;
    n = sscanf("12 hello 0x1f Z", "%d %s %x %c", &a, word, &x, &ch);
    printf("%d %d %s %x %c\n", n, a, word, x, ch);
    if (n != 4 || a != 12 || strcmp(word, "hello") != 0 || x != 0x1f
        || ch != 'Z')
        bad = 1;

    /* %x takes an optional 0x or 0X in front of the digits */
    x = y = z = w = 99;
    n = sscanf("0X1F 1f 0 0x10", "%x %x %x %x", &x, &y, &z, &w);
    printf("%d %x %x %x %x\n", n, x, y, z, w);
    if (n != 4 || x != 0x1f || y != 0x1f || z != 0 || w != 0x10)
        bad = 1;

    n = sscanf("-5,77", "%d,%d", &a, &b);
    printf("%d %d %d\n", n, a, b);
    if (n != 2 || a != -5 || b != 77)
        bad = 1;

    n = sscanf("abc", "%d", &a);
    printf("%d\n", n);
    if (n != 0)
        bad = 1;

    fputs("fputs line\n", stdout);
    fputs("no newline", stdout);
    putchar('\n');
    putchar('x');
    putchar('\n');
    fprintf(stdout, "%s %d\n", "fprintf", 3);
    printf("%s\n", "");

    if (bad)
        return 1;
    puts("stdio done");
    return 0;
}
