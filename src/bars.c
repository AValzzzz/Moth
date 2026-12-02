#include <stdio.h>
#include <string.h>
#include "draw.h"

enum { MAX_SEGS = 16 };

struct seg {
    char text[300];
    int color;
};

static int make_seg(struct editor *e, const char *s, int n, struct seg *g)
{
    const struct doc *d = doc(e);
    int len, size = sizeof(g->text);
    const char *line = buffer_line(d->buf, d->cur.row, &len);
    g->text[0] = 0;
    g->color = -1;
    if(in_list("file", s, n)) {
        snprintf(g->text, size, "%s%s%s", d->path != NULL ? rel_path(e, d->path) : "[no name]",
                 buffer_modified(d->buf) ? " ●" : "", buffer_readonly(d->buf) ? " [read-only]" : "");
        g->color = COL_TEXT;
    } else if(in_list("indent", s, n)) {
        snprintf(g->text, size, "%s %d", e->use_spaces ? "Spaces" : "Tabs", e->tab_width);
    } else if(in_list("eol", s, n)) {
        snprintf(g->text, size, "%s", buffer_eol(d->buf) == EOL_CRLF ? "CRLF" : "LF");
    } else if(in_list("position", s, n)) {
        snprintf(g->text, size, "%d:%d", d->cur.row + 1, scol(e, line, len, d->cur.col) + 1);
        g->color = COL_TEXT;
    } else if(in_list("lines", s, n)) {
        snprintf(g->text, size, "%d lines", buffer_nlines(d->buf));
    }
    return g->text[0] != 0;
}

static int make_segs(struct editor *e, const char *list, struct seg *g)
{
    int n = 0, len;
    while(list != NULL && *list != 0 && n < MAX_SEGS) {
        while(is_blank(*list))
            list++;
        for(len = 0; list[len] != 0 && !is_blank(list[len]); len++)
            ;
        n += len > 0 && make_seg(e, list, len, &g[n]);
        list += len;
    }
    return n;
}

static int segs_width(const struct seg *g, int n)
{
    int w = 0;
    for(int i = 0; i < n; i++)
        w += text_width(g[i].text, strlen(g[i].text)) + 2;
    return w;
}

static int put_segs(const struct editor *e, struct fbuf *f, const struct seg *g, int n, int width)
{
    int w = 0;
    for(int i = 0; i < n && w < width; i++) {
        put_style(e, f, COL_STATUS, g[i].color, -1);
        w += put_ell(f, g[i].text, strlen(g[i].text), width - w);
        w += put_fit(f, "  ", 2, width - w);
    }
    return w;
}

void draw_status(struct editor *e, struct fbuf *f)
{
    struct seg l[MAX_SEGS], r[MAX_SEGS];
    int nl = make_segs(e, e->cfg.status_left, l), nr = make_segs(e, e->cfg.status_right, r), from = 0;
    int width = e->cols - 1, lw = segs_width(l, nl), rw = segs_width(r, nr), w;
    while(from < nr && rw > width - (lw < width / 2 ? lw : width / 2))
        rw -= segs_width(&r[from++], 1);
    put_style(e, f, COL_STATUS, -1, -1);
    fbuf_put(f, " ", 1);
    w = put_segs(e, f, l, nl, width - rw);
    put_style(e, f, COL_STATUS, -1, -1);
    put_spaces(f, width - rw - w);
    put_segs(e, f, r + from, nr - from, rw);
    term_sgr(f, "0");
}

int draw_message(struct editor *e, struct fbuf *f)
{
    const char *msg = e->msg, *hint = e->prompting ? e->hint : "";
    int width = e->cols - 1, skip = 0, w, len, hw;
    len = strlen(msg);
    w = put_fit(f, " ", 1, width);
    for(int k = e->prompting ? text_width(msg, len) - (width - w) : 0; k > 0; k--)
        skip = next_cp(msg, len, skip);
    if(skip < e->label) {
        put_style(e, f, COL_ACCENT, -1, -1);
        w += put_fit(f, msg + skip, e->label - skip, width - w);
        skip = e->label;
    }
    put_style(e, f, e->asking ? COL_WARNING : COL_TEXT, -1, -1);
    w += e->prompting ? put_fit(f, msg + skip, len - skip, width - w) : put_ell(f, msg, len, width - w);
    hw = text_width(hint, strlen(hint));
    put_style(e, f, COL_DIM, -1, -1);
    if(e->prompting && w + 3 + hw <= width) {
        put_spaces(f, width - w - hw);
        fbuf_puts(f, hint);
    }
    term_sgr(f, "0");
    return w;
}
