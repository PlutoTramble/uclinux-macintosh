/* 8x8 text console written straight into the screen (ScrnBase, 512x342, 1 bit per pixel: 64 columns by 42 rows).
 * black text on white. it only needs the ScrnBase low-memory global, nothing from the ROM. */
#include "../include/umacboot.h"

#define COLS        64
#define ROWS        42
#define ROW_BYTES   64
#define SCRN_HEIGHT 342
#define LM_SCRNBASE (*(volatile uint32_t *) 0x824)

extern const unsigned char fontdata_8x8[];

static unsigned char *screen;
static int cur_x, cur_y;

void console_init(void)
{
    uint32_t *p;
    uint32_t i;

    screen = (unsigned char *) LM_SCRNBASE;
    p = (uint32_t *) screen;
    for (i = 0; i < SCRN_HEIGHT * ROW_BYTES / 4; i++)
        p[i] = 0;
    cur_x = cur_y = 0;
}

static void scroll(void)
{
    uint32_t *d = (uint32_t *) screen;
    uint32_t *s = (uint32_t *) (screen + 8 * ROW_BYTES);
    uint32_t i, n = (ROWS - 1) * 8 * ROW_BYTES / 4;

    for (i = 0; i < n; i++)
        d[i] = s[i];
    d += n;
    for (i = 0; i < 8 * ROW_BYTES / 4; i++)
        d[i] = 0;
}

void console_putc(int c)
{
    if (c == '\n') {
        cur_x = 0;
        cur_y++;
    } else if (c == '\r') {
        cur_x = 0;
    } else {
        const unsigned char *glyph;
        unsigned char *p;
        int y;

        if (c < 32 || c > 126)
            c = '?';
        glyph = fontdata_8x8 + (c - 32) * 8;
        p = screen + cur_y * 8 * ROW_BYTES + cur_x;
        for (y = 0; y < 8; y++)
            p[y * ROW_BYTES] = glyph[y];
        if (++cur_x >= COLS) {
            cur_x = 0;
            cur_y++;
        }
    }
    if (cur_y >= ROWS) {
        scroll();
        cur_y = ROWS - 1;
    }
}

static void put_string(const char *s)
{
    while (*s)
        console_putc(*s++);
}

/* no 32-bit division on the 68000 and no libgcc here: hex uses shifts, decimal subtracts powers of ten */
static void put_number(uint32_t v, int base, int width, int zero)
{
    static const uint32_t pow10[] = { 1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1 };
    char buf[12];
    int n = 0, i;

    if (base == 16) {
        do {
            int d = v & 15;
            buf[n++] = d < 10 ? '0' + d : 'a' + d - 10;
            v >>= 4;
        } while (v);
    } else {
        char digits[10];
        int started = 0, k = 0;

        for (i = 0; i < 10; i++) {
            int d = 0;
            while (v >= pow10[i]) {
                v -= pow10[i];
                d++;
            }
            if (d || started || i == 9) {
                started = 1;
                digits[k++] = '0' + d;
            }
        }
        while (k)
            buf[n++] = digits[--k];
    }
    while (width > n) {
        console_putc(zero ? '0' : ' ');
        width--;
    }
    while (n)
        console_putc(buf[--n]);
}

/* %s %c %d %u %x with an optional 0 flag, a width and an l modifier (long and int are the same size here), and %% */
void console_vprintf(const char *fmt, va_list ap)
{
    for (; *fmt; fmt++) {
        int zero = 0, width = 0;

        if (*fmt != '%') {
            console_putc(*fmt);
            continue;
        }
        fmt++;
        if (*fmt == '0') {
            zero = 1;
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + *fmt++ - '0';
        if (*fmt == 'l')
            fmt++;
        switch (*fmt) {
        case 's': {
            const char *s = va_arg(ap, const char *);
            put_string(s ? s : "(null)");
            break;
        }
        case 'c':
            console_putc(va_arg(ap, int));
            break;
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0) {
                console_putc('-');
                v = -v;
            }
            put_number(v, 10, width, zero);
            break;
        }
        case 'u':
            put_number(va_arg(ap, uint32_t), 10, width, zero);
            break;
        case 'x':
            put_number(va_arg(ap, uint32_t), 16, width, zero);
            break;
        case '%':
            console_putc('%');
            break;
        case 0:
            return;
        default:
            console_putc('%');
            console_putc(*fmt);
        }
    }
}

void cprintf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    console_vprintf(fmt, ap);
    va_end(ap);
}
