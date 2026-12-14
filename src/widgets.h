#ifndef WIDGETS_H
#define WIDGETS_H
#include "editor.h"

struct item {
    char *label;
    const char *val;
    int line;
};
struct nlist {
    struct item *a;
    int n, cap;
};
void nlist_add(struct nlist *l, const char *label, const char *val, int line);
void nlist_free(struct nlist *l);

void clamp_view(int *sel, int *top, int n, int h);

int prompt(struct editor *e, const char *label, struct fbuf *text,
           void (*cb)(struct editor *, struct key, void *), void *ctx);
const char *prompt_cstr(struct fbuf *text);
int confirm(struct editor *e, const char *question);

enum { ITEM_PLAIN, ITEM_FILES, ITEM_DIRS };

struct finder {
    const char *title, *verb;
    int (*update)(struct editor *e, const char *text, void *ctx, struct nlist *list);
    int tab;
    int lazy;
    int items;
    int rows;
    void *ctx;
    struct nlist list;
};
int finder(struct editor *e, struct finder *fd, struct fbuf *text);
int picker(struct editor *e, const char *title, const char *verb, char **items, int n);
#endif
