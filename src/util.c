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

int skip_blanks(const char *s, int i, int len)
{
    while(i < len && is_blank(s[i]))
        i++;
    return i;
}

int line_end(const char *s, int i, int len)
{
    while(i < len && s[i] != '\n')
        i++;
    return i;
}

int same(const char *a, const char *b, int n)
{
    for(int i = 0; i < n; i++) {
        if(a[i] != b[i])
            return 0;
    }
    return 1;
}

int at(const char *s, int len, int i, const char *t)
{
    int n = strlen(t);
    return n > 0 && i + n <= len && same(s + i, t, n);
}

int word_at(const char *s, int len, const char *w)
{
    int n = strlen(w);
    return at(s, len, 0, w) && (len == n || !is_word(s[n]));
}

int starts_with(const char *s, const char *prefix)
{
    int n = strlen(prefix);
    return (int)strlen(s) >= n && same(s, prefix, n);
}

int has_char(const char *set, int c)
{
    for(int i = 0; c != 0 && set[i] != 0; i++) {
        if(set[i] == c)
            return 1;
    }
    return 0;
}

int last_index(const char *s, int c)
{
    int r = -1;
    for(int i = 0; s[i] != 0; i++) {
        if(s[i] == c)
            r = i;
    }
    return r;
}

int find_icase(const char *s, const char *q, int n)
{
    for(int i = 0; i + n <= (int)strlen(s); i++) {
        int k = 0;
        while(k < n && lower(s[i + k]) == lower(q[k]))
            k++;
        if(k == n)
            return i;
    }
    return -1;
}

const char *base_name(const char *path) { return path + last_index(path, '/') + 1; }

int in_list(const char *list, const char *s, int n)
{
    while(list != NULL && *list != 0) {
        int len = 0;
        while(*list == ' ')
            list++;
        while(list[len] != 0 && list[len] != ' ')
            len++;
        if(len == n && n > 0 && same(list, s, n))
            return 1;
        list += len;
    }
    return 0;
}

char *next_rec(char *s, int len, int *i)
{
    char *r = s + *i;
    if(*i >= len)
        return NULL;
    while(*i < len && s[*i] != 0)
        (*i)++;
    if(*i == len)
        return NULL;
    (*i)++;
    return r;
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

int xdg_path(char *buf, int size, const char *env, const char *fallback, const char *suffix)
{
    const char *base = getenv(env), *home = getenv("HOME");
    int n;
    if(base != NULL && base[0] != 0)
        n = snprintf(buf, size, "%s/%s", base, suffix);
    else if(home != NULL)
        n = snprintf(buf, size, "%s/%s/%s", home, fallback, suffix);
    else
        return -1;
    return n < 0 || n >= size ? -1 : 0;
}
