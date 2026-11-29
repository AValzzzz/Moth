#include <string.h>
#include "editor.h"

static int line_len(const struct buffer *b, int row)
{
    int len;
    buffer_line(b, row, &len);
    return len;
}

void start_sel(struct doc *d, int extend)
{
    if(extend && !d->sel)
        d->anchor = d->cur;
    d->sel = extend;
}

static void word_move(struct doc *d, int dir)
{
    int len, i = d->cur.col;
    const char *s = buffer_line(d->buf, d->cur.row, &len);
    if(dir > 0 && i >= len && d->cur.row + 1 < buffer_nlines(d->buf)) {
        d->cur.row++;
        d->cur.col = 0;
    } else if(dir < 0 && i == 0 && d->cur.row > 0) {
        d->cur.row--;
        d->cur.col = line_len(d->buf, d->cur.row);
    } else if(dir > 0) {
        while(i < len && !is_word(s[i]))
            i++;
        while(i < len && is_word(s[i]))
            i++;
        d->cur.col = i;
    } else {
        while(i > 0 && !is_word(s[i - 1]))
            i--;
        while(i > 0 && is_word(s[i - 1]))
            i--;
        d->cur.col = i;
    }
}

static void vertical(struct editor *e, int delta)
{
    struct doc *d = doc(e);
    int n = buffer_nlines(d->buf), len, r = d->cur.row + delta;
    if(r < 0) {
        d->cur.row = d->cur.col = 0;
    } else if(r >= n) {
        d->cur.row = n - 1;
        d->cur.col = line_len(d->buf, n - 1);
    } else {
        const char *s = buffer_line(d->buf, r, &len);
        d->cur.row = r;
        d->cur.col = byte_at(e, s, len, d->want);
    }
}

static void move(struct editor *e, int code, int mods)
{
    struct doc *d = doc(e);
    struct pos *c = &d->cur;
    int n = buffer_nlines(d->buf), len;
    const char *s = buffer_line(d->buf, c->row, &len);
    start_sel(d, (mods & MOD_SHIFT) != 0);
    if((code == KEY_LEFT || code == KEY_RIGHT) && (mods & MOD_CTRL)) {
        word_move(d, code == KEY_LEFT ? -1 : 1);
    } else if(code == KEY_LEFT && c->col > 0) {
        c->col = prev_cp(s, c->col);
    } else if(code == KEY_LEFT && c->row > 0) {
        c->row--;
        c->col = line_len(d->buf, c->row);
    } else if(code == KEY_RIGHT && c->col < len) {
        c->col = next_cp(s, len, c->col);
    } else if(code == KEY_RIGHT && c->row + 1 < n) {
        c->row++;
        c->col = 0;
    } else if(code == KEY_UP || code == KEY_DOWN) {
        vertical(e, code == KEY_UP ? -1 : 1);
    }
}

static struct pos advance(struct pos p, const char *s, int n)
{
    for(int i = 0; i < n; i++) {
        p.col = s[i] == '\n' ? 0 : p.col + 1;
        p.row += s[i] == '\n';
    }
    return p;
}

static void delete_sel(struct editor *e)
{
    struct doc *d = doc(e);
    struct pos a, z;
    if(sel_range(d, &a, &z)) {
        buffer_delete(d->buf, a, z);
        d->cur = a;
    }
    d->sel = 0;
}

static void insert_text(struct editor *e, const char *s, int n)
{
    struct doc *d = doc(e);
    struct pos a, z;
    int group = sel_range(d, &a, &z);
    if(n == 0 || readonly(e))
        return;
    if(group)
        buffer_group_begin(d->buf);
    delete_sel(e);
    buffer_insert(d->buf, d->cur, s, n);
    if(group)
        buffer_group_end(d->buf);
    d->cur = advance(d->cur, s, n);
}

static void do_enter(struct editor *e)
{
    const struct doc *d = doc(e);
    struct fbuf t = {NULL, 0, 0};
    int len;
    const char *s = buffer_line(d->buf, d->cur.row, &len);
    fbuf_put(&t, "\n", 1);
    if(e->cfg.auto_indent) {
        int ind = 0;
        while(ind < d->cur.col && is_blank(s[ind]))
            ind++;
        fbuf_put(&t, s, ind);
    }
    insert_text(e, t.data, t.len);
    fbuf_free(&t);
}

static void do_backspace(struct editor *e, int forward)
{
    struct doc *d = doc(e);
    struct pos a, z;
    if(readonly(e))
        return;
    if(sel_range(d, &a, &z))
        delete_sel(e);
    else if(forward)
        buffer_delete_char(d->buf, d->cur);
    else
        buffer_backspace(d->buf, &d->cur);
    d->sel = 0;
}

static void indent_lines(struct editor *e, int r1, int r2)
{
    struct doc *d = doc(e);
    char unit[16] = "\t";
    int ul = e->use_spaces ? e->tab_width : 1;
    if(readonly(e))
        return;
    if(e->use_spaces)
        memset(unit, ' ', ul);
    buffer_group_begin(d->buf);
    for(int r = r1; r <= r2; r++) {
        struct pos a = {r, 0};
        if(line_len(d->buf, r) == 0)
            continue;
        buffer_insert(d->buf, a, unit, ul);
        d->cur.col += d->cur.row == r ? ul : 0;
        d->anchor.col += d->anchor.row == r ? ul : 0;
    }
    buffer_group_end(d->buf);
    doc_clamp(d);
}

static void do_tab(struct editor *e)
{
    struct doc *d = doc(e);
    struct pos a, z;
    if(sel_range(d, &a, &z)) {
        indent_lines(e, a.row, z.col == 0 && z.row > a.row ? z.row - 1 : z.row);
    } else {
        char sp[16] = "\t";
        int n = 1, len;
        const char *s = buffer_line(d->buf, d->cur.row, &len);
        if(e->use_spaces) {
            n = e->tab_width - scol(e, s, len, d->cur.col) % e->tab_width;
            memset(sp, ' ', n);
        }
        insert_text(e, sp, n);
    }
}

void edit_key(struct editor *e, struct key k)
{
    if(k.code >= KEY_UP && k.code <= KEY_RIGHT) {
        move(e, k.code, k.mods);
    } else if(k.code == KEY_ENTER) {
        do_enter(e);
    } else if(k.code == KEY_TAB && k.mods == 0) {
        do_tab(e);
    } else if(k.code == KEY_BACKSPACE || k.code == KEY_DELETE) {
        do_backspace(e, k.code == KEY_DELETE);
    } else if(k.code == KEY_ESC) {
        doc(e)->sel = 0;
    } else if(k.code >= 32 && k.code < KEY_NONE && !(k.mods & (MOD_CTRL | MOD_ALT))) {
        char u[4];
        int n = utf8_encode(k.code, u);
        insert_text(e, u, n);
    }
}

int edit_action(struct editor *e, int act)
{
    struct doc *d = doc(e);
    int n = buffer_nlines(d->buf);
    if(act == ACT_SELALL) {
        d->anchor.row = d->anchor.col = 0;
        d->sel = 1;
        d->cur.row = n - 1;
        d->cur.col = line_len(d->buf, n - 1);
        return 1;
    }
    return 0;
}
