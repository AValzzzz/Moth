#include <string.h>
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

static const struct {
    const char *names, *glyph;
    int color;
} icons[] = {
    {"c", "\xee\x98\x9e", COL_ACCENT},
    {"h", "\xef\x83\xbd", COL_KEYWORD},
    {"java", "\xee\x9c\xb8", COL_NUMBER},
    {"ml mli", "\xee\x99\xba", COL_NUMBER},
    {"py", "\xee\x9c\xbc", COL_TYPE},
    {"go", "\xee\x98\xa7", COL_ACCENT},
    {"rs", "\xee\x9e\xa8", COL_NUMBER},
    {"js", "\xee\x9d\x8e", COL_TYPE},
    {"ts", "\xee\x98\xa8", COL_ACCENT},
    {"html", "\xee\x9c\xb6", COL_NUMBER},
    {"css", "\xee\x9d\x89", COL_ACCENT},
    {"json", "\xee\x98\x8b", COL_TYPE},
    {"sh bash fish zsh", "\xef\x92\x89", COL_STRING},
    {"md README", "\xee\x9c\xbe", COL_ACCENT},
    {"Makefile makefile mk", "\xee\x99\xb3", COL_DIM},
    {"gitignore gitattributes gitmodules", "\xee\x9c\x82", COL_NUMBER},
    {"conf config toml yml yaml ini", "\xee\x98\x95", COL_DIM},
    {"LICENSE NOTICE", "\xef\x80\xad", COL_TYPE},
    {"pdf", "\xef\x87\x81", COL_WARNING},
    {"png jpg jpeg gif svg webp", "\xef\x87\x85", COL_KEYWORD},
    {"txt log", "\xef\x85\x9c", COL_DIM},
    {NULL, "\xef\x85\x9b", COL_DIM}
};

int icon_width(const struct editor *e) { return e->cfg.icons ? 2 : 0; }

int put_icon(const struct editor *e, struct fbuf *f, enum icon_kind kind, const char *path, int a, int b)
{
    const char *glyph = kind == ICON_DIR ? "\xef\x81\xbb" : "\xef\x81\xbc";
    int color = COL_ACCENT;
    if(!e->cfg.icons)
        return 0;
    if(kind == ICON_FILE) {
        const char *name = base_name(path), *ext = name + last_index(name, '.') + 1;
        int i = 0;
        while(icons[i].names != NULL && !in_list(icons[i].names, ext, strlen(ext))
              && !in_list(icons[i].names, name, strlen(name)))
            i++;
        glyph = icons[i].glyph;
        color = icons[i].color;
    }
    put_style(e, f, a, b, color);
    fbuf_puts(f, glyph);
    put_style(e, f, a, b, -1);
    fbuf_put(f, " ", 1);
    return 2;
}
