#include "draw.h"

int text_width(const char *s, int len)
{
    int n = 0;
    for(int i = 0; i < len; i = next_cp(s, len, i))
        n++;
    return n;
}

int put_fit(struct fbuf *f, const char *s, int len, int width)
{
    int i = 0, w = 0;
    for(; i < len && w < width; w++) {
        int j = next_cp(s, len, i);
        if((unsigned char)s[i] < 32 || s[i] == 127)
            fbuf_put(f, "?", 1);
        else
            fbuf_put(f, s + i, j - i);
        i = j;
    }
    return w;
}

int put_ell(struct fbuf *f, const char *s, int len, int width)
{
    if(width <= 0 || text_width(s, len) <= width)
        return put_fit(f, s, len, width);
    put_fit(f, s, len, width - 1);
    fbuf_puts(f, "…");
    return width;
}

void put_spaces(struct fbuf *f, int n)
{
    for(int i = 0; i < n; i++)
        fbuf_put(f, " ", 1);
}

void put_hline(struct fbuf *f, int n)
{
    for(int i = 0; i < n; i++)
        fbuf_puts(f, "─");
}

void put_style(const struct editor *e, struct fbuf *f, int a, int b, int c)
{
    const int cols[3] = {a, b, c};
    term_sgr(f, "0");
    for(int i = 0; i < 3; i++) {
        if(cols[i] >= 0)
            term_sgr(f, e->cfg.colors[cols[i]]);
    }
}
