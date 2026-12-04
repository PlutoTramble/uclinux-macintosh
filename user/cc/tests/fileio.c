#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>

#define FNAME "/var/tmp/t_fio.txt"

struct rec {
    int id;
    long value;
    char name[8];
};

static int bad = 0;

static void check(const char *what, long got, long want)
{
    if (got != want) {
        printf("BAD %s: %ld (want %ld)\n", what, got, want);
        bad = 1;
    }
}

int main(void)
{
    FILE *f;
    char line[64];
    struct rec out;
    struct rec in;
    const char *s = "Ab1 z9_F\t!";
    int c;
    int na, nd, ns, nu, nl, nx;
    int i;

    f = fopen(FNAME, "w");
    if (f == NULL) {
        printf("BAD fopen w\n");
        return 1;
    }
    fprintf(f, "line %d\n", 1);
    fputs("second line\n", f);
    fputc('x', f);
    fputc('\n', f);
    fclose(f);

    f = fopen(FNAME, "a");
    if (f == NULL) {
        printf("BAD fopen a\n");
        return 1;
    }
    fputs("appended\n", f);
    fclose(f);

    f = fopen(FNAME, "r");
    if (f == NULL) {
        printf("BAD fopen r\n");
        return 1;
    }
    while (fgets(line, sizeof(line), f) != NULL)
        fputs(line, stdout);
    check("eof", feof(f) != 0, 1);

    rewind(f);
    check("rewind", ftell(f), 0);
    c = fgetc(f);
    printf("%c\n", c);
    ungetc('Q', f);
    c = fgetc(f);
    printf("%c\n", c);
    c = fgetc(f);
    printf("%c\n", c);
    check("ftell", ftell(f), 2);

    fseek(f, 5, SEEK_SET);
    fgets(line, sizeof(line), f);
    fputs(line, stdout);
    fseek(f, -9, SEEK_END);
    fgets(line, sizeof(line), f);
    fputs(line, stdout);
    check("end", ftell(f), 30);
    fseek(f, 2, SEEK_SET);
    fseek(f, 3, SEEK_CUR);
    check("seek cur", ftell(f), 5);
    fclose(f);

    out.id = 7;
    out.value = 123456L;
    strcpy(out.name, "record");
    f = fopen(FNAME, "wb");
    if (f == NULL) {
        printf("BAD fopen wb\n");
        return 1;
    }
    check("fwrite", (long)fwrite(&out, sizeof(out), 1, f), 1);
    check("fwrite2", (long)fwrite(&out, sizeof(out), 1, f), 1);
    fclose(f);

    memset(&in, 0, sizeof(in));
    f = fopen(FNAME, "rb");
    if (f == NULL) {
        printf("BAD fopen rb\n");
        return 1;
    }
    check("fread", (long)fread(&in, sizeof(in), 1, f), 1);
    check("fread2", (long)fread(&in, sizeof(in), 1, f), 1);
    check("fread3", (long)fread(&in, sizeof(in), 1, f), 0);
    fclose(f);
    printf("%d %ld %s\n", in.id, in.value, in.name);
    check("struct", memcmp(&in, &out, sizeof(in)), 0);

    check("unlink", unlink(FNAME), 0);
    check("gone", fopen(FNAME, "r") == NULL, 1);
    check("unlink again", unlink(FNAME), -1);

    na = nd = ns = nu = nl = nx = 0;
    for (i = 0; s[i] != 0; i++) {
        if (isalpha((unsigned char)s[i])) na++;
        if (isdigit((unsigned char)s[i])) nd++;
        if (isspace((unsigned char)s[i])) ns++;
        if (isupper((unsigned char)s[i])) nu++;
        if (islower((unsigned char)s[i])) nl++;
        if (isxdigit((unsigned char)s[i])) nx++;
    }
    printf("%d %d %d %d %d %d\n", na, nd, ns, nu, nl, nx);

    for (i = 0; s[i] != 0; i++)
        putchar(toupper((unsigned char)s[i]));
    putchar('\n');
    for (i = 0; s[i] != 0; i++)
        putchar(tolower((unsigned char)s[i]));
    putchar('\n');

    if (bad)
        return 1;
    printf("fileio done\n");
    return 0;
}
