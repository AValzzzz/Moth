#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "widgets.h"

void nlist_add(struct nlist *l, const char *label, const char *val, int line)
{
    l->a = grow(l->a, &l->cap, l->n + 1, sizeof(struct item));
    l->a[l->n].label = str_dup(label);
    l->a[l->n].val = val;
    l->a[l->n++].line = line;
}

static void nlist_clear(struct nlist *l)
{
    for(int i = 0; i < l->n; i++)
        free(l->a[i].label);
    l->n = 0;
}

void nlist_free(struct nlist *l)
{
    nlist_clear(l);
    free(l->a);
    memset(l, 0, sizeof(struct nlist));
}

void clamp_view(int *sel, int *top, int n, int h)
{
    if(*sel >= n)
        *sel = n - 1;
    if(*sel < 0)
        *sel = 0;
    if(*sel < *top)
        *top = *sel;
    if(*sel > *top + h - 1)
        *top = *sel - h + 1;
}

static int edit_text(const struct editor *e, struct fbuf *t, struct key k)
{
    if(k.code == KEY_BACKSPACE) {
        if(t->len > 0)
            t->len = prev_cp(t->data, t->len);
    } else if(k.code == KEY_PASTE) {
        for(int i = 0; i < e->paste.len; i++) {
            if(e->paste.data[i] != '\n' && e->paste.data[i] != '\r')
                fbuf_put(t, e->paste.data + i, 1);
        }
    } else if(k.code >= 32 && k.code < KEY_NONE && !(k.mods & (MOD_CTRL | MOD_ALT))) {
        char u[4];
        int n = utf8_encode(k.code, u);
        fbuf_put(t, u, n);
    } else {
        return 0;
    }
    return 1;
}

int prompt(struct editor *e, const char *label, struct fbuf *text,
           void (*cb)(struct editor *, struct key, void *), void *ctx)
{
    int ok = -1;
    e->prompting = 1;
    e->label = strlen(label);
    snprintf(e->hint, sizeof(e->hint), "Enter accept   Esc cancel");
    while(ok < 0) {
        struct key k;
        int room = (int)sizeof(e->msg) - (int)strlen(label) - 1, from = text->len > room ? text->len - room : 0;
        while(from < text->len && is_cont(text->data[from]))
            from++;
        snprintf(e->msg, sizeof(e->msg), "%s%s", label, prompt_cstr(text) + from);
        e->dirty = 1;
        editor_refresh(e);
        k = term_read_key(&e->paste);
        if(k.code == KEY_ENTER || k.code == KEY_ESC) {
            ok = k.code == KEY_ENTER;
        } else if(k.code != KEY_NONE && k.code != KEY_MOUSE) {
            edit_text(e, text, k);
            if(cb != NULL)
                cb(e, k, ctx);
        }
    }
    e->prompting = e->label = 0;
    e->msg[0] = 0;
    e->dirty = 1;
    return ok;
}

const char *prompt_cstr(struct fbuf *text)
{
    fbuf_put(text, "", 1);
    text->len--;
    return text->data;
}

int confirm(struct editor *e, const char *question)
{
    struct key k = {KEY_NONE, 0};
    editor_msg(e, question);
    e->asking = 1;
    while(k.code == KEY_NONE || k.code == KEY_MOUSE) {
        editor_refresh(e);
        k = term_read_key(&e->paste);
    }
    e->msg[0] = 0;
    e->asking = 0;
    e->dirty = 1;
    return k.code == 'y';
}

struct box {
    int x, y, w, h, vis;
};

enum { LIST_ROWS = 14 };

static struct box finder_box(const struct editor *e, const struct finder *fd)
{
    struct box b;
    b.w = e->cols * 4 / 5 > 100 ? 100 : e->cols * 4 / 5 < 50 ? 50 : e->cols * 4 / 5;
    if(b.w > e->cols)
        b.w = e->cols;
    b.vis = fd->rows > 0 && fd->rows < LIST_ROWS ? fd->rows : LIST_ROWS;
    if(b.vis > e->rows - 6)
        b.vis = e->rows - 6 < 1 ? 1 : e->rows - 6;
    b.h = b.vis + 4;
    b.x = (e->cols - b.w) / 2;
    b.y = e->rows > b.h ? (e->rows - b.h) / 3 : 0;
    return b;
}

static int name_len(const char *label)
{
    int n = 0;
    while(label[n] != 0 && label[n] != '\037')
        n++;
    return n;
}

static void box_border(const struct editor *e, struct fbuf *f, const struct box *b, int row, const char *left,
                       const char *right, const char *text, int color)
{
    int w = 0, n = strlen(text);
    term_move(f, b->y + row, b->x);
    put_style(e, f, COL_POPUP, COL_BORDER, -1);
    fbuf_puts(f, left);
    if(n > 0 && b->w > 8) {
        put_hline(f, 1);
        put_style(e, f, COL_POPUP, color, -1);
        fbuf_put(f, " ", 1);
        w = 3 + put_ell(f, text, n, b->w - 6);
        fbuf_put(f, " ", 1);
        put_style(e, f, COL_POPUP, COL_BORDER, -1);
    }
    put_hline(f, b->w - 2 - w);
    fbuf_puts(f, right);
}

static int draw_item(const struct editor *e, struct fbuf *f, const struct finder *fd, const struct item *it,
                     const struct fbuf *text, int bg, int width)
{
    const char *s = it->label, *det;
    int n = name_len(s), w = 1, dw, nw = text_width(s, n), hit, room;
    det = s[n] != 0 ? s + n + 1 : "";
    fbuf_put(f, " ", 1);
    if(fd->items != ITEM_PLAIN)
        w += put_icon(e, f, fd->items == ITEM_DIRS ? ICON_DIR : ICON_FILE, it->val, COL_POPUP, bg);
    room = width - w - 1;
    dw = text_width(det, strlen(det));
    if(dw > 0 && nw + 2 + dw > room)
        dw = room - nw - 2 > room / 2 ? room - nw - 2 : dw < room / 2 ? dw : room / 2;
    room -= dw > 0 ? dw + 2 : 0;
    hit = text->len > 0 ? find_icase(s, text->data, text->len) : -1;
    if(hit >= 0 && hit + text->len <= n && nw <= room) {
        w += put_fit(f, s, hit, room);
        put_style(e, f, COL_POPUP, bg, COL_ACCENT);
        w += put_fit(f, s + hit, text->len, room);
        put_style(e, f, COL_POPUP, bg, -1);
        w += put_fit(f, s + hit + text->len, n - hit - text->len, room);
    } else {
        w += put_ell(f, s, n, room);
    }
    put_spaces(f, width - 1 - dw - w);
    put_style(e, f, COL_POPUP, bg, COL_DIM);
    put_ell(f, det, strlen(det), dw);
    put_spaces(f, 1);
    return width;
}

static void finder_draw(const struct editor *e, struct fbuf *f, const struct finder *fd, const struct fbuf *text,
                        int sel, int top, const char *note, int trunc)
{
    struct box b = finder_box(e, fd);
    char keys[160], count[48] = "";
    int in = b.w - 2, skip = 0, cx;
    term_hide_cursor(f);
    box_border(e, f, &b, 0, "╭", "╮", fd->title, COL_ACCENT);
    term_move(f, b.y + 1, b.x);
    fbuf_puts(f, "│");
    put_style(e, f, COL_POPUP, COL_ACCENT, -1);
    cx = put_fit(f, " ❯ ", strlen(" ❯ "), in);
    put_style(e, f, COL_POPUP, -1, -1);
    for(int k = text_width(text->data, text->len) - (in - cx - 1); k > 0 && skip < text->len; k--)
        skip = next_cp(text->data, text->len, skip);
    cx += put_fit(f, text->data + skip, text->len - skip, in - cx - 1);
    put_spaces(f, in - cx);
    put_style(e, f, COL_POPUP, COL_BORDER, -1);
    fbuf_puts(f, "│");
    box_border(e, f, &b, 2, "├", "┤", "", -1);
    for(int r = 0; r < b.vis; r++) {
        int i = top + r, bg = i == sel ? COL_POPUP_SEL : -1, w = 0;
        term_move(f, b.y + 3 + r, b.x);
        put_style(e, f, COL_POPUP, COL_BORDER, -1);
        fbuf_puts(f, "│");
        put_style(e, f, COL_POPUP, i < fd->list.n ? bg : COL_DIM, -1);
        if(i < fd->list.n) {
            w = draw_item(e, f, fd, &fd->list.a[i], text, bg, in);
        } else if(r == 0) {
            w = put_fit(f, " ", 1, in);
            w += put_ell(f, note, strlen(note), in - w);
        }
        put_spaces(f, in - w);
        put_style(e, f, COL_POPUP, COL_BORDER, -1);
        fbuf_puts(f, "│");
    }
    if(fd->list.n > 0)
        snprintf(count, sizeof(count), "%d/%d%s   ", sel + 1, fd->list.n, trunc ? "+" : "");
    snprintf(keys, sizeof(keys), "%sEnter %s%s   Esc cancel", count, fd->verb, fd->tab ? "   Tab complete" : "");
    box_border(e, f, &b, 3 + b.vis, "╰", "╯", keys, COL_DIM);
    term_sgr(f, "0");
    term_move(f, b.y + 1, b.x + 1 + cx);
    term_show_cursor(f);
    term_flush(f);
}

static int finder_mouse(const struct editor *e, const struct finder *fd, int top, int *sel)
{
    struct box b = finder_box(e, fd);
    struct mouse m = term_mouse();
    int i = top + m.y - b.y - 3;
    if(m.btn >= 64)
        *sel += m.btn == 65 ? 1 : m.btn == 64 ? -1 : 0;
    if(m.btn != 0 || !m.down || m.drag)
        return -2;
    if(m.x < b.x || m.x >= b.x + b.w || m.y < b.y || m.y >= b.y + b.h)
        return -1;
    return m.y >= b.y + 3 && m.y < b.y + 3 + b.vis && i < fd->list.n ? i : -2;
}

int finder(struct editor *e, struct finder *fd, struct fbuf *text)
{
    struct fbuf f = {NULL, 0, 0};
    int sel = 0, top = 0, trunc = 0, stale = 1, idle = 1, redraw = 1, result = -2;
    text->len = 0;
    e->dirty = 1;
    while(result == -2) {
        struct key k;
        int vis;
        redraw |= editor_refresh(e);
        vis = finder_box(e, fd).vis;
        if(stale && (idle || !fd->lazy)) {
            if(fd->lazy && text->len > 0) {
                nlist_clear(&fd->list);
                finder_draw(e, &f, fd, text, 0, 0, "searching…", 0);
            }
            nlist_clear(&fd->list);
            trunc = fd->update(e, prompt_cstr(text), fd->ctx, &fd->list);
            if(trunc < 0)
                break;
            stale = 0;
            redraw = 1;
            sel = top = 0;
        }
        clamp_view(&sel, &top, fd->list.n, vis);
        if(redraw) {
            finder_draw(e, &f, fd, text, sel, top, text->len == 0 ? "type to search" : stale ? "" : "no match", trunc);
            redraw = 0;
        }
        k = term_read_key(&e->paste);
        idle = k.code == KEY_NONE;
        if(idle)
            continue;
        redraw = 1;
        if(k.code == KEY_MOUSE) {
            result = finder_mouse(e, fd, top, &sel);
        } else if(k.code == KEY_ESC) {
            result = -1;
        } else if(k.code == KEY_ENTER) {
            if(stale && fd->lazy)
                idle = 1;
            else
                result = fd->list.n > 0 ? sel : -1;
        } else if(k.code == KEY_UP || k.code == KEY_DOWN) {
            sel += k.code == KEY_UP ? -1 : 1;
        } else if(k.code == KEY_PGUP || k.code == KEY_PGDN) {
            sel += k.code == KEY_PGUP ? -vis : vis;
        } else if(k.code == KEY_TAB && fd->tab && fd->list.n > 0) {
            const char *s = fd->list.a[sel].label;
            int len = name_len(s);
            text->len = 0;
            fbuf_put(text, s, len);
            if(len > 0 && s[len - 1] != '/')
                fbuf_put(text, "/", 1);
            stale = 1;
        } else if(edit_text(e, text, k)) {
            stale = 1;
        }
    }
    fbuf_free(&f);
    e->dirty = 1;
    return result < 0 ? -1 : result;
}

struct pick {
    char **items;
    int n;
};

static int pick_update(struct editor *e, const char *text, void *ctx, struct nlist *list)
{
    const struct pick *p = ctx;
    (void)e;
    for(int i = 0; i < p->n; i++) {
        if(find_icase(p->items[i], text, strlen(text)) >= 0)
            nlist_add(list, p->items[i], NULL, i);
    }
    return 0;
}

int picker(struct editor *e, const char *title, const char *verb, char **items, int n)
{
    struct pick p = {items, n};
    struct finder fd = {title, verb, pick_update, 0, 0, ITEM_PLAIN, n, &p, {NULL, 0, 0}};
    struct fbuf t = {NULL, 0, 0};
    int r = finder(e, &fd, &t);
    r = r >= 0 ? fd.list.a[r].line : -1;
    nlist_free(&fd.list);
    fbuf_free(&t);
    return r;
}
