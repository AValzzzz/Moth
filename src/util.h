#ifndef UTIL_H
#define UTIL_H
#include <stdlib.h>

struct fbuf {
    char *data;
    int len, cap;
};

void die(const char *msg);
void *xrealloc(void *p, size_t n);
void *xcalloc(size_t n, size_t size);
void *grow(void *a, int *cap, int need, int size);
char *str_dup(const char *s);
char *str_ndup(const char *s, int n);
char *path_join(const char *dir, const char *name);

void fbuf_insert(struct fbuf *f, int pos, const char *s, int n);
void fbuf_put(struct fbuf *f, const char *s, int n);
void fbuf_puts(struct fbuf *f, const char *s);
int fbuf_flush(struct fbuf *f, int fd);
void fbuf_free(struct fbuf *f);

int is_word(int c);
int is_blank(int c);
int lower(int c);
int is_cont(int c);
int next_cp(const char *s, int len, int i);
int prev_cp(const char *s, int i);
int utf8_encode(int cp, char *out);
int utf8_start(int c, int *cp);

int write_all(int fd, const char *s, int n);
#endif
