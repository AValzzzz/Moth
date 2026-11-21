#include <string.h>
#include "buffer.h"

struct buffer {
    struct fbuf *lines;
    int nlines, cap;
    enum eol eol;
    int modified, readonly;
};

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

struct buffer *buffer_create(void)
{
    struct buffer *b = xcalloc(1, sizeof(struct buffer));
    b->lines = grow(NULL, &b->cap, 1, sizeof(struct fbuf));
    memset(b->lines, 0, sizeof(struct fbuf));
    b->nlines = 1;
    return b;
}

void buffer_destroy(struct buffer *b)
{
    for(int i = 0; i < b->nlines; i++)
        free(b->lines[i].data);
    free(b->lines);
    free(b);
}

int buffer_nlines(const struct buffer *b) { return b->nlines; }
int buffer_modified(const struct buffer *b) { return b->modified; }
void buffer_set_modified(struct buffer *b, int modified) { b->modified = modified; }
enum eol buffer_eol(const struct buffer *b) { return b->eol; }
void buffer_set_eol(struct buffer *b, enum eol eol) { b->eol = eol; b->modified = 1; }
int buffer_readonly(const struct buffer *b) { return b->readonly; }
void buffer_set_readonly(struct buffer *b, int readonly) { b->readonly = readonly; }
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
    if(b->readonly || n <= 0)
        return;
    raw_insert(b, p, s, n);
    b->modified = 1;
}

void buffer_delete(struct buffer *b, struct pos a, struct pos z)
{
    if(b->readonly || (a.row == z.row && a.col == z.col))
        return;
    raw_delete(b, a, z);
    b->modified = 1;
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
