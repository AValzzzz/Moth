#ifndef IMPORTS_H
#define IMPORTS_H

#include "buffer.h"
#include "config.h"
#include "project.h"

struct strlist {
    char **a;
    int n, cap;
};

void strlist_free(struct strlist *l);
void strlist_add(struct strlist *l, const char *s, int n, int unique);

struct unused {
    int *rows;
    int n, cap;
    int skipped;
    struct strlist names;
};

void unused_free(struct unused *u);

int strlist_find(const struct strlist *l, const char *s, int n);

void imports_unused(struct project *p, const struct lang *l, const struct buffer *b, struct unused *u);
void imports_remove(struct buffer *b, const struct unused *u);

void imports_add_missing(struct project *p, const struct lang *l, const char *cur_path, struct buffer *b,
                         const char *(*pick)(void *ctx, const char *name, const struct strlist *cand), void *ctx,
                         struct strlist *added, int *first);

#endif
