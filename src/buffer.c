#include <string.h>
#include "buffer.h"

struct op {
    int insert, row, col;
    char *text;
    int len, group;
};

struct history {
    struct op *a;
    int len, cap;
};

struct buffer {
    struct fbuf *lines;
    int nlines, cap;
    enum eol eol;
    int modified, readonly;
    struct history undo, redo;
    int group, depth, limit;
};

static void hist_push(struct history *h, const struct op *o)
{
    h->a = grow(h->a, &h->cap, h->len + 1, sizeof(struct op));
    h->a[h->len++] = *o;
}

static void hist_clear(struct history *h)
{
    while(h->len > 0)
        free(h->a[--h->len].text);
}

static void split(struct buffer *b, int row, int col)
{
    struct fbuf nl = {NULL, 0, 0}, *l;
    b->lines = grow(b->lines, &b->cap, b->nlines + 1, sizeof(struct fbuf));
    l = &b->lines[row];
    fbuf_put(&nl, l->data + col, l->len - col);
    memmove(l + 2, l + 1, (b->nlines - row - 1) * sizeof(struct fbuf));
    l[1] = nl;
    l->len = col;
    b->nlines++;
}

static void raw_delete(struct buffer *b, struct pos a, struct pos z)
{
    struct fbuf *l = &b->lines[a.row], *t = &b->lines[z.row];
    if(a.row == z.row) {
        memmove(l->data + a.col, l->data + z.col, l->len - z.col);
        l->len -= z.col - a.col;
        return;
    }
    l->len = a.col;
    fbuf_put(l, t->data + z.col, t->len - z.col);
    for(int r = a.row + 1; r <= z.row; r++)
        free(b->lines[r].data);
    memmove(l + 1, t + 1, (b->nlines - z.row - 1) * sizeof(struct fbuf));
    b->nlines -= z.row - a.row;
}

static void raw_insert(struct buffer *b, struct pos p, const char *s, int n)
{
    int row = p.row, col = p.col;
    for(int i = 0, start = 0; i <= n; i++) {
        if(i < n && s[i] != '\n')
            continue;
        fbuf_insert(&b->lines[row], col, s + start, i - start);
        col += i - start;
        start = i + 1;
        if(i < n) {
            split(b, row, col);
            row++;
            col = 0;
        }
    }
}

static struct pos end_of(const struct op *o)
{
    struct pos e = {o->row, o->col};
    for(int i = 0; i < o->len; i++) {
        if(o->text[i] == '\n') {
            e.row++;
            e.col = 0;
        } else {
            e.col++;
        }
    }
    return e;
}

static void apply(struct buffer *b, const struct op *o, int forward, struct pos *cursor)
{
    struct pos a = {o->row, o->col}, e = end_of(o);
    if(o->insert == forward) {
        *cursor = e;
        raw_insert(b, a, o->text, o->len);
    } else {
        *cursor = a;
        raw_delete(b, a, e);
    }
}

static int joinable(const struct op *l, const struct op *o)
{
    struct pos e = end_of(l), f = end_of(o);
    return l->insert && o->insert && l->group == 0 && o->group == 0
        && e.row == l->row && f.row == o->row && e.row == o->row && e.col == o->col;
}

static void edit(struct buffer *b, int insert, struct pos p, char *text, int len)
{
    struct op o = {insert, p.row, p.col, text, len, b->depth > 0 ? b->group : 0};
    struct op *last = b->undo.len > 0 ? &b->undo.a[b->undo.len - 1] : NULL;
    struct pos cursor;
    hist_clear(&b->redo);
    apply(b, &o, 1, &cursor);
    if(last != NULL && joinable(last, &o)) {
        last->text = xrealloc(last->text, last->len + len);
        memcpy(last->text + last->len, text, len);
        last->len += len;
        free(text);
    } else {
        hist_push(&b->undo, &o);
        if(b->undo.len > b->limit) {
            free(b->undo.a[0].text);
            memmove(b->undo.a, b->undo.a + 1, --b->undo.len * sizeof(struct op));
        }
    }
    b->modified = 1;
}

static int replay(struct buffer *b, struct history *from, struct history *to, int forward, struct pos *cursor)
{
    int g;
    if(from->len == 0)
        return 0;
    g = from->a[from->len - 1].group;
    do {
        const struct op *o = &from->a[from->len - 1];
        hist_push(to, o);
        apply(b, o, forward, cursor);
        from->len--;
    } while(g != 0 && from->len > 0 && from->a[from->len - 1].group == g);
    b->modified = 1;
    return 1;
}

struct buffer *buffer_create(void)
{
    struct buffer *b = xcalloc(1, sizeof(struct buffer));
    b->lines = grow(NULL, &b->cap, 1, sizeof(struct fbuf));
    memset(b->lines, 0, sizeof(struct fbuf));
    b->nlines = 1;
    b->limit = 10000;
    return b;
}

void buffer_destroy(struct buffer *b)
{
    for(int i = 0; i < b->nlines; i++)
        free(b->lines[i].data);
    free(b->lines);
    buffer_mark_clean(b);
    free(b->undo.a);
    free(b->redo.a);
    free(b);
}

int buffer_nlines(const struct buffer *b) { return b->nlines; }
int buffer_modified(const struct buffer *b) { return b->modified; }
void buffer_set_modified(struct buffer *b, int modified) { b->modified = modified; }
enum eol buffer_eol(const struct buffer *b) { return b->eol; }
void buffer_set_eol(struct buffer *b, enum eol eol) { b->eol = eol; b->modified = 1; }
int buffer_readonly(const struct buffer *b) { return b->readonly; }
void buffer_set_readonly(struct buffer *b, int readonly) { b->readonly = readonly; }
void buffer_set_limit(struct buffer *b, int limit) { b->limit = limit; }

void buffer_mark_clean(struct buffer *b)
{
    hist_clear(&b->undo);
    hist_clear(&b->redo);
    b->modified = 0;
}

const char *buffer_line(const struct buffer *b, int row, int *len)
{
    *len = b->lines[row].len;
    return b->lines[row].data;
}

void buffer_text(const struct buffer *b, struct pos a, struct pos z, struct fbuf *out)
{
    for(int r = a.row; r <= z.row; r++) {
        const struct fbuf *l = &b->lines[r];
        int from = r == a.row ? a.col : 0, to = r == z.row ? z.col : l->len;
        fbuf_put(out, l->data + from, to - from);
        if(r < z.row)
            fbuf_put(out, "\n", 1);
    }
}

void buffer_insert(struct buffer *b, struct pos p, const char *s, int n)
{
    if(!b->readonly && n > 0)
        edit(b, 1, p, memcpy(xrealloc(NULL, n), s, n), n);
}

void buffer_delete(struct buffer *b, struct pos a, struct pos z)
{
    struct fbuf t = {NULL, 0, 0};
    if(b->readonly || (a.row == z.row && a.col == z.col))
        return;
    buffer_text(b, a, z, &t);
    edit(b, 0, a, t.data, t.len);
}

void buffer_backspace(struct buffer *b, struct pos *p)
{
    struct pos a = *p;
    if(a.col > 0) {
        do
            a.col--;
        while(a.col > 0 && is_cont(b->lines[a.row].data[a.col]));
    } else if(a.row > 0) {
        a.row--;
        a.col = b->lines[a.row].len;
    } else {
        return;
    }
    buffer_delete(b, a, *p);
    *p = a;
}

void buffer_delete_char(struct buffer *b, struct pos p)
{
    struct pos z = p;
    const struct fbuf *l = &b->lines[p.row];
    if(p.col < l->len) {
        do
            z.col++;
        while(z.col < l->len && is_cont(l->data[z.col]));
    } else if(p.row + 1 < b->nlines) {
        z.row++;
        z.col = 0;
    }
    buffer_delete(b, p, z);
}

void buffer_delete_line(struct buffer *b, int row)
{
    struct pos a = {row, 0}, z = {row + 1, 0};
    if(row + 1 == b->nlines) {
        z.row = row;
        z.col = b->lines[row].len;
        if(row > 0) {
            a.row = row - 1;
            a.col = b->lines[row - 1].len;
        }
    }
    buffer_delete(b, a, z);
}

void buffer_group_begin(struct buffer *b)
{
    if(b->depth++ == 0)
        b->group++;
}

void buffer_group_end(struct buffer *b)
{
    if(b->depth > 0)
        b->depth--;
}

void buffer_replace(struct buffer *b, struct pos a, struct pos z, const char *s, int n)
{
    buffer_group_begin(b);
    buffer_delete(b, a, z);
    buffer_insert(b, a, s, n);
    buffer_group_end(b);
}

void buffer_replace_all(struct buffer *b, const char *s, int n)
{
    struct pos a = {0, 0}, z = {b->nlines - 1, b->lines[b->nlines - 1].len};
    buffer_replace(b, a, z, s, n);
}

int buffer_undo(struct buffer *b, struct pos *cursor)
{
    return replay(b, &b->undo, &b->redo, 0, cursor);
}

int buffer_redo(struct buffer *b, struct pos *cursor)
{
    return replay(b, &b->redo, &b->undo, 1, cursor);
}
