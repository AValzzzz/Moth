#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "util.h"

void die(const char *msg)
{
    fprintf(stderr, "oki: %s\n", msg);
    abort();
}

void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n);
    if(p == NULL)
        die("out of memory");
    return p;
}

void *xcalloc(size_t n, size_t size)
{
    void *p = calloc(n, size);
    if(p == NULL)
        die("out of memory");
    return p;
}

void *grow(void *a, int *cap, int need, int size)
{
    if(need <= *cap)
        return a;
    while(*cap < need)
        *cap = *cap > 0 ? 2 * *cap : 16;
    return xrealloc(a, (size_t)*cap * size);
}

char *str_ndup(const char *s, int n)
{
    char *r = memcpy(xrealloc(NULL, n + 1), s, n);
    r[n] = 0;
    return r;
}

char *str_dup(const char *s) { return str_ndup(s, strlen(s)); }

char *path_join(const char *dir, const char *name)
{
    int n = strlen(dir) + strlen(name) + 2;
    char *r = xrealloc(NULL, n);
    snprintf(r, n, "%s/%s", dir, name);
    return r;
}

void fbuf_insert(struct fbuf *f, int pos, const char *s, int n)
{
    if(n <= 0)
        return;
    f->data = grow(f->data, &f->cap, f->len + n, 1);
    memmove(f->data + pos + n, f->data + pos, f->len - pos);
    memcpy(f->data + pos, s, n);
    f->len += n;
}

void fbuf_put(struct fbuf *f, const char *s, int n) { fbuf_insert(f, f->len, s, n); }
void fbuf_puts(struct fbuf *f, const char *s) { fbuf_put(f, s, strlen(s)); }

int fbuf_flush(struct fbuf *f, int fd)
{
    int r = write_all(fd, f->data, f->len);
    f->len = 0;
    return r;
}

void fbuf_free(struct fbuf *f)
{
    free(f->data);
    memset(f, 0, sizeof(struct fbuf));
}

int is_word(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
        || c == '_' || (unsigned char)c >= 0x80;
}

int is_blank(int c) { return c == ' ' || c == '\t'; }
int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int is_cont(int c) { return (c & 0xC0) == 0x80; }

int next_cp(const char *s, int len, int i)
{
    i++;
    while(i < len && is_cont(s[i]))
        i++;
    return i;
}

int prev_cp(const char *s, int i)
{
    i--;
    while(i > 0 && is_cont(s[i]))
        i--;
    return i;
}

int utf8_encode(int cp, char *out)
{
    int n = 1 + (cp >= 0x80) + (cp >= 0x800) + (cp >= 0x10000);
    out[0] = n == 1 ? cp : (0xF00 >> n) | (cp >> (6 * (n - 1)));
    for(int i = 1; i < n; i++)
        out[i] = 0x80 | ((cp >> (6 * (n - 1 - i))) & 0x3F);
    return n;
}

int utf8_start(int c, int *cp)
{
    int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
    *cp = n > 0 ? c & (0x1F >> (n - 1)) : c;
    return n == 0 && c >= 0x80 ? -1 : n;
}

int write_all(int fd, const char *s, int n)
{
    for(int off = 0; off < n; ) {
        ssize_t w = write(fd, s + off, n - off);
        if(w < 0)
            return -1;
        off += w;
    }
    return 0;
}
