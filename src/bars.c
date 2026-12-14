#include <stdio.h>
#include <string.h>
#include "draw.h"

enum { TAB_NAME = 24 };

static const char *doc_name(const struct doc *d) { return d->path != NULL ? base_name(d->path) : "[no name]"; }

static int tab_width(const struct editor *e, int i)
{
    const char *name = doc_name(&e->docs[i]);
    int w = text_width(name, strlen(name));
    return 1 + icon_width(e) + (w < TAB_NAME ? w : TAB_NAME) + 1 + (buffer_modified(e->docs[i].buf) ? 2 : 0) + 2;
}

static int first_tab(const struct editor *e)
{
    int first = e->active, sum = 0;
    for(int i = e->active; i >= 0; i--) {
        sum += tab_width(e, i);
        if(i < e->active && sum > e->cols)
            break;
        first = i;
    }
    return first;
}

int tab_at(const struct editor *e, int x, int *close)
{
    int used = 0;
    for(int i = first_tab(e); i < e->ndocs && used < e->cols; i++) {
        int w = tab_width(e, i);
        if(x >= used && x < used + w) {
            *close = x >= used + w - 3;
            return i;
        }
        used += w;
    }
    return -1;
}

static void draw_tab(const struct editor *e, struct fbuf *f, int i, int first)
{
    const struct doc *d = &e->docs[i];
    const char *name = doc_name(d);
    int on = i == e->active, base = on ? COL_TAB : COL_TAB_OFF;
    put_style(e, f, base, on ? COL_ACCENT : COL_BORDER, -1);
    fbuf_puts(f, on ? "▎" : first || i == e->active + 1 ? " " : "│");
    put_style(e, f, base, -1, -1);
    put_icon(e, f, ICON_FILE, name, base, -1);
    put_ell(f, name, strlen(name), TAB_NAME);
    if(buffer_modified(d->buf)) {
        put_style(e, f, base, COL_WARNING, -1);
        fbuf_puts(f, " ●");
    }
    put_style(e, f, base, on ? -1 : COL_DIM, -1);
    fbuf_puts(f, " × ");
}

void draw_tabs(const struct editor *e, struct fbuf *f)
{
    int used = 0, first = first_tab(e);
    for(int i = first; i < e->ndocs; i++) {
        int w = tab_width(e, i);
        if(used + w > e->cols) {
            const char *name = doc_name(&e->docs[i]);
            put_style(e, f, i == e->active ? COL_TAB : COL_TAB_OFF, -1, -1);
            used += put_fit(f, " ", 1, e->cols - used);
            used += put_ell(f, name, strlen(name), e->cols - used);
            break;
        }
        draw_tab(e, f, i, i == first);
        used += w;
    }
    put_style(e, f, COL_TAB_OFF, -1, -1);
    put_spaces(f, e->cols - used);
    term_sgr(f, "0");
}

enum { MAX_SEGS = 16 };

struct seg {
    char text[300];
    int color;
};

static int make_seg(struct editor *e, const char *s, int n, struct seg *g)
{
    const struct doc *d = doc(e);
    char key[40];
    int len, size = sizeof(g->text);
    const char *line = buffer_line(d->buf, d->cur.row, &len);
    g->text[0] = 0;
    g->color = -1;
    if(in_list("file", s, n)) {
        snprintf(g->text, size, "%s%s%s", d->path != NULL ? rel_path(e, d->path) : "[no name]",
                 buffer_modified(d->buf) ? " ●" : "", buffer_readonly(d->buf) ? " [read-only]" : "");
        g->color = COL_TEXT;
    } else if(in_list("language", s, n)) {
        snprintf(g->text, size, "%s", e->lang != NULL ? e->lang->name : "text");
        g->color = COL_ACCENT;
    } else if(in_list("indent", s, n)) {
        snprintf(g->text, size, "%s %d", e->use_spaces ? "Spaces" : "Tabs", e->tab_width);
    } else if(in_list("eol", s, n)) {
        snprintf(g->text, size, "%s", buffer_eol(d->buf) == EOL_CRLF ? "CRLF" : "LF");
    } else if(in_list("position", s, n)) {
        snprintf(g->text, size, "%d:%d", d->cur.row + 1, scol(e, line, len, d->cur.col) + 1);
        g->color = COL_TEXT;
    } else if(in_list("lines", s, n)) {
        snprintf(g->text, size, "%d lines", buffer_nlines(d->buf));
    } else if(in_list("unused", s, n) && d->avalid && d->dg.n > 0) {
        snprintf(g->text, size, "%d unused", d->dg.n);
        g->color = COL_WARNING;
    } else if(in_list("help", s, n) && keys_text(&e->cfg.keys, ACT_PALETTE, key, sizeof(key))) {
        snprintf(g->text, size, "%s Commands", key);
        g->color = COL_DIM;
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
    const struct doc *d = doc(e);
    const char *msg = e->msg, *hint = e->prompting ? e->hint : "";
    int width = e->cols - 1, skip = 0, w, len, hw;
    if(msg[0] == 0 && e->focus == FOCUS_TREE)
        hint = "Enter open   ←/→ fold/unfold   h hidden files   right click: new file   Esc close";
    else if(msg[0] == 0 && !e->prompting && d->avalid && diags_at(&d->dg, d->cur.row, d->cur.col) != NULL)
        msg = diags_at(&d->dg, d->cur.row, d->cur.col)->msg;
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
    if(!e->prompting) {
        put_ell(f, hint, strlen(hint), width - w);
    } else if(w + 3 + hw <= width) {
        put_spaces(f, width - w - hw);
        fbuf_puts(f, hint);
    }
    term_sgr(f, "0");
    return w;
}

void draw_help(const struct editor *e, struct fbuf *f, int row)
{
    static const struct {
        int act;
        const char *text;
    } help[] = {
        {ACT_PALETTE, "Commands"}, {ACT_SAVE, "Save"}, {ACT_OPENFILE, "Open"}, {ACT_SEARCH, "Find"},
        {ACT_QUIT, "Quit"}, {ACT_TREE, "Tree"}, {ACT_UNDO, "Undo"}, {ACT_REDO, "Redo"}, {ACT_CLOSE, "Close"},
        {ACT_NEWFILE, "New"}, {ACT_SAVE_AS, "Rename"}, {ACT_PSEARCH, "Find in project"}, {ACT_COPY, "Copy"},
        {ACT_CUT, "Cut"}, {ACT_PASTE, "Paste"}, {ACT_OPENPROJ, "Open project"}
    };
    enum { CELL = 18 };
    int n = sizeof(help) / sizeof(help[0]), per = e->cols / CELL < 1 ? 1 : e->cols / CELL, i = 0;
    int cell = e->cols / per;
    for(int r = 0; r < HELP_ROWS; r++) {
        term_move(f, row + r, 0);
        put_style(e, f, COL_STATUS, -1, -1);
        put_spaces(f, e->cols);
        for(int c = 0; c < per && i < n; i++) {
            char key[40];
            int w;
            if(!keys_text(&e->cfg.keys, help[i].act, key, sizeof(key)))
                continue;
            term_move(f, row + r, c++ * cell + 1);
            put_style(e, f, COL_STATUS, COL_ACCENT, -1);
            w = put_fit(f, key, strlen(key), cell - 2);
            put_style(e, f, COL_STATUS, -1, -1);
            w += put_fit(f, " ", 1, cell - 2 - w);
            put_ell(f, help[i].text, strlen(help[i].text), cell - 2 - w);
        }
    }
    term_sgr(f, "0");
}
