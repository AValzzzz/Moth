#include <stdio.h>
#include "draw.h"
#include "highlight.h"
#include "tree.h"

int scol(const struct editor *e, const char *s, int len, int col)
{
    int sc = 0;
    for(int i = 0; i < col && i < len; i++) {
        if(s[i] == '\t')
            sc += e->tab_width - sc % e->tab_width;
        else if(!is_cont(s[i]))
            sc++;
    }
    return sc;
}

int byte_at(const struct editor *e, const char *s, int len, int sc)
{
    int c = 0, i = 0;
    while(i < len) {
        int w = s[i] == '\t' ? e->tab_width - c % e->tab_width : 1;
        if(c + w > sc)
            break;
        c += w;
        i = next_cp(s, len, i);
    }
    return i;
}

void set_want(struct editor *e)
{
    struct doc *d = doc(e);
    int len;
    const char *s = buffer_line(d->buf, d->cur.row, &len);
    d->want = scol(e, s, len, d->cur.col);
}

static void apply_lang(struct editor *e)
{
    struct doc *d = doc(e);
    const struct lang *l = config_lang(&e->cfg, d->path);
    int id = l != NULL ? l - e->cfg.langs : -1;
    if(id != d->hlang) {
        d->hlang = id;
        d->hvalid = d->avalid = 0;
    }
    e->lang = l;
    e->tab_width = config_tab_width(&e->cfg, l);
    e->use_spaces = config_use_spaces(&e->cfg, l);
}

static int margin(struct editor *e)
{
    return e->cfg.scroll_margin * 2 >= e->texth ? 0 : e->cfg.scroll_margin;
}

static void layout(struct editor *e)
{
    int digits = 1;
    e->tw = e->tree_visible ? e->cfg.tree_width : 0;
    if(e->tw > e->cols / 2)
        e->tw = e->cols / 2;
    for(int v = buffer_nlines(doc(e)->buf); v >= 10; v /= 10)
        digits++;
    e->gut = e->cfg.show_line_numbers ? (digits < 3 ? 3 : digits) + 2 : 0;
    e->textw = e->cols - e->tw - e->gut < 1 ? 1 : e->cols - e->tw - e->gut;
    e->helph = e->show_help && e->rows >= 12 ? HELP_ROWS : 0;
    e->texth = e->rows - 3 - e->helph;
}

static void scroll(struct editor *e)
{
    struct doc *d = doc(e);
    int len, sc, m = margin(e);
    const char *s = buffer_line(d->buf, d->cur.row, &len);
    if(d->cur.row < d->top + m)
        d->top = d->cur.row - m;
    if(d->cur.row > d->top + e->texth - 1 - m)
        d->top = d->cur.row - e->texth + 1 + m;
    if(d->top > buffer_nlines(d->buf) - 1)
        d->top = buffer_nlines(d->buf) - 1;
    if(d->top < 0)
        d->top = 0;
    sc = scol(e, s, len, d->cur.col);
    if(sc < d->left)
        d->left = sc;
    if(sc >= d->left + e->textw)
        d->left = sc - e->textw + 1;
}

static int over_at(struct editor *e, struct doc *d, int row, const char *s, int len, int i)
{
    struct pos p = {row, i}, a, z;
    if(sel_range(d, &a, &z) && !lt(p, a) && lt(p, z))
        return COL_SELECTION;
    for(int k = i - e->pat.len + 1 < 0 ? 0 : i - e->pat.len + 1; e->pat.len > 0 && k <= i; k++) {
        if(match_at(e, s, len, k))
            return row == d->cur.row && k == d->cur.col ? COL_MATCH_CUR : COL_MATCH;
    }
    for(int k = 0; k < e->nbr; k++) {
        if(e->br[k].row == row && e->br[k].col == i)
            return COL_BRACKET;
    }
    return -1;
}

static int hl_state(const struct editor *e, struct doc *d, int row)
{
    d->hstate = grow(d->hstate, &d->hcap, row + 1, sizeof(int));
    if(d->hvalid < 1) {
        d->hstate[0] = 0;
        d->hvalid = 1;
    }
    for(; d->hvalid <= row; d->hvalid++) {
        int len;
        const char *s = buffer_line(d->buf, d->hvalid - 1, &len);
        d->hstate[d->hvalid] = hl_line(e->lang, s, len, d->hstate[d->hvalid - 1], NULL);
    }
    return d->hstate[row];
}

static const unsigned char *row_roles(struct editor *e, struct doc *d, int row, const char *s, int len)
{
    if(e->lang == NULL || !e->cfg.highlight || len == 0)
        return NULL;
    e->hroles = grow(e->hroles, &e->hrcap, len, 1);
    hl_line(e->lang, s, len, hl_state(e, d, row), e->hroles);
    return e->hroles;
}

static int in_code(const unsigned char *roles, int i)
{
    return roles == NULL || (roles[i] != HL_STRING && roles[i] != HL_COMMENT);
}

static void find_brackets(struct editor *e, struct doc *d)
{
    static const char br[] = "()[]{}";
    int len, col = d->cur.col, b = -1, depth = 0, dir;
    const char *s = buffer_line(d->buf, d->cur.row, &len);
    const unsigned char *roles = row_roles(e, d, d->cur.row, s, len);
    e->nbr = 0;
    for(int k = 0; e->cfg.match_brackets && k < 2 && b < 0; k++) {
        col = d->cur.col - k;
        for(int i = 0; i < 6 && col >= 0 && col < len && in_code(roles, col); i++) {
            if(s[col] == br[i])
                b = i;
        }
    }
    if(b < 0)
        return;
    dir = b % 2 == 0 ? 1 : -1;
    for(int n = 0, r = d->cur.row; n < 1000 && r >= 0 && r < buffer_nlines(d->buf); n++, r += dir) {
        s = buffer_line(d->buf, r, &len);
        roles = row_roles(e, d, r, s, len);
        for(int i = n == 0 ? col : dir > 0 ? 0 : len - 1; i >= 0 && i < len; i += dir) {
            if((s[i] != br[b] && s[i] != br[b ^ 1]) || !in_code(roles, i))
                continue;
            depth += s[i] == br[b] ? 1 : -1;
            if(depth == 0) {
                struct pos p = {d->cur.row, col}, q = {r, i};
                e->br[0] = p;
                e->br[1] = q;
                e->nbr = 2;
                return;
            }
        }
    }
}

static int unused_at(const struct doc *d, int di, int row, int i)
{
    for(int k = di; d->avalid && k < d->dg.n && d->dg.a[k].row == row; k++) {
        if(i >= d->dg.a[k].col && i < d->dg.a[k].col + d->dg.a[k].len)
            return 1;
    }
    return 0;
}

static void draw_line(struct editor *e, struct fbuf *f, struct doc *d, int row)
{
    struct pos a, z;
    int len, sc = 0, di = d->avalid ? diags_row(&d->dg, row) : 0, right = d->left + e->textw;
    int sel = sel_range(d, &a, &z), line = row == d->cur.row && !sel && e->cfg.current_line ? COL_CURLINE : -1;
    int syn = -1, over = -1, un = 0, trail;
    const char *s = buffer_line(d->buf, row, &len);
    const unsigned char *roles = row_roles(e, d, row, s, len);
    for(trail = len; trail > 0 && is_blank(s[trail - 1]); trail--)
        ;
    if(!e->cfg.show_trailing || row == d->cur.row)
        trail = len;
    if(e->gut > 0) {
        char num[24];
        int n = snprintf(num, sizeof(num), "%*d  ", e->gut - 2, row + 1);
        put_style(e, f, line, row == d->cur.row ? COL_GUTTER_CUR : COL_GUTTER, -1);
        put_fit(f, num, n, e->cols - e->tw);
    }
    put_style(e, f, COL_TEXT, line, -1);
    for(int i = 0; i < len && sc < right; i = next_cp(s, len, i)) {
        int w = s[i] == '\t' ? e->tab_width - sc % e->tab_width : 1;
        int from = sc < d->left ? d->left : sc, to = sc + w > right ? right : sc + w, nsyn, nover, nun;
        sc += w;
        if(to <= from)
            continue;
        nsyn = i >= trail ? COL_TRAILING : roles != NULL && roles[i] != HL_NONE ? COL_KEYWORD + roles[i] - 1 : -1;
        nover = over_at(e, d, row, s, len, i);
        nun = unused_at(d, di, row, i);
        if(nsyn != syn || nover != over || nun != un) {
            put_style(e, f, COL_TEXT, line, nsyn);
            if(nover >= 0)
                term_sgr(f, e->cfg.colors[nover]);
            if(nun)
                term_sgr(f, e->cfg.colors[COL_UNUSED]);
            syn = nsyn;
            over = nover;
            un = nun;
        }
        if(i >= trail) {
            for(int k = from; k < to; k++)
                fbuf_puts(f, "·");
        } else if(s[i] == '\t') {
            put_spaces(f, to - from);
        } else {
            put_fit(f, s + i, len - i, 1);
        }
    }
    if(sc < d->left)
        sc = d->left;
    if(sel && row >= a.row && row < z.row && sc < right) {
        put_style(e, f, COL_SELECTION, -1, -1);
        put_spaces(f, 1);
    } else if(line >= 0) {
        put_style(e, f, line, -1, -1);
        put_spaces(f, right - sc);
    }
    term_sgr(f, "0");
}

int editor_refresh(struct editor *e)
{
    struct fbuf f = {NULL, 0, 0};
    struct doc *d = doc(e);
    const char *s;
    int rows = 24, cols = 80, len, w;
    term_size(&rows, &cols);
    if(rows != e->rows || cols != e->cols) {
        e->rows = rows;
        e->cols = cols;
        e->dirty = 1;
    }
    apply_lang(e);
    if(!e->dirty)
        return 0;
    e->dirty = 0;
    layout(e);
    scroll(e);
    find_brackets(e, d);
    term_hide_cursor(&f);
    term_move(&f, 0, 0);
    draw_tabs(e, &f);
    for(int r = 0; r < e->texth; r++) {
        term_move(&f, 1 + r, 0);
        term_clear_line(&f);
        if(e->tw > 0)
            tree_draw(e, &f, r, e->tw);
        if(d->top + r < buffer_nlines(d->buf))
            draw_line(e, &f, d, d->top + r);
    }
    term_move(&f, e->rows - 2 - e->helph, 0);
    draw_status(e, &f);
    term_move(&f, e->rows - 1 - e->helph, 0);
    term_clear_line(&f);
    w = draw_message(e, &f);
    if(e->helph > 0)
        draw_help(e, &f, e->rows - e->helph);
    s = buffer_line(d->buf, d->cur.row, &len);
    if(e->prompting)
        term_move(&f, e->rows - 1 - e->helph, w);
    else if(e->focus == FOCUS_EDITOR)
        term_move(&f, 1 + d->cur.row - d->top, e->tw + e->gut + scol(e, s, len, d->cur.col) - d->left);
    if(e->prompting || (e->focus == FOCUS_EDITOR && !e->asking))
        term_show_cursor(&f);
    term_flush(&f);
    fbuf_free(&f);
    return 1;
}

static struct pos pos_at(struct editor *e, int x, int y)
{
    const struct doc *d = doc(e);
    struct pos p = {d->top + y - 1, 0};
    int len;
    const char *s;
    clamp_pos(d->buf, &p);
    s = buffer_line(d->buf, p.row, &len);
    p.col = byte_at(e, s, len, x - e->tw - e->gut + d->left);
    return p;
}

static void wheel(struct editor *e, int dir)
{
    struct doc *d = doc(e);
    int n = buffer_nlines(d->buf), m = margin(e), lo, hi, r = d->cur.row, len;
    d->top += 3 * dir;
    if(d->top > n - 1)
        d->top = n - 1;
    if(d->top < 0)
        d->top = 0;
    lo = d->top == 0 ? 0 : d->top + m;
    hi = d->top + e->texth - 1 - m;
    if(hi > n - 1)
        hi = n - 1;
    if(lo > n - 1)
        lo = n - 1;
    if(hi < lo)
        hi = lo;
    r = r < lo ? lo : r > hi ? hi : r;
    if(r != d->cur.row) {
        const char *s = buffer_line(d->buf, r, &len);
        d->cur.row = r;
        d->cur.col = byte_at(e, s, len, d->want);
    }
}

void do_mouse(struct editor *e, struct key k)
{
    struct mouse m = term_mouse();
    struct doc *d = doc(e);
    if(m.btn >= 64) {
        if(e->tw > 0 && m.x < e->tw)
            tree_wheel(e, m.btn == 65 ? 1 : -1);
        else
            wheel(e, m.btn == 65 ? 1 : -1);
    } else if(!m.down) {
        e->mdrag = 0;
    } else if(m.drag) {
        if(e->mdrag && m.btn == 0) {
            d->sel = 1;
            d->cur = pos_at(e, m.x, m.y);
            set_want(e);
        }
    } else if(m.y == 0) {
        int close = 0, idx = tab_at(e, m.x, &close);
        if(idx >= 0 && (m.btn == 1 || (m.btn == 0 && close)))
            close_doc(e, idx);
        else if(idx >= 0 && m.btn == 0)
            e->active = idx;
    } else if(m.btn == 2 && m.y <= e->texth && e->tw > 0 && m.x < e->tw) {
        tree_new_file(e, m.y - 1);
    } else if(m.btn == 0 && m.y <= e->texth && e->tw > 0 && m.x < e->tw) {
        tree_click(e, m.y - 1);
    } else if(m.btn == 0 && m.y <= e->texth) {
        start_sel(d, k.mods & MOD_SHIFT);
        d->cur = pos_at(e, m.x, m.y);
        if(!(k.mods & MOD_SHIFT))
            d->anchor = d->cur;
        e->focus = FOCUS_EDITOR;
        e->mdrag = 1;
        set_want(e);
    }
}
