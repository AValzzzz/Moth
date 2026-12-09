#ifndef ANALYZE_H
#define ANALYZE_H
#include "buffer.h"
#include "config.h"

struct tok {
    const char *s;
    int len, row, col;
    int depth, paren;
    int body;
    int enumc;
    char next;
};

struct toks {
    struct tok *a;
    int n, cap;
};

void toks_text(struct toks *t, const struct lang *l, const char *text, int len);
void toks_buffer(struct toks *t, const struct lang *l, const struct buffer *b);
void toks_free(struct toks *t);
void toks_sort(struct toks *t);
int toks_count(const struct toks *t, const char *s, int n);
int tok_is(const struct tok *t, const char *s, int n);
int tok_in(const struct tok *t, const char *list);
int lang_is_word(const struct lang *l, const char *s, int n);
int is_lang(const struct lang *l, const char *name);

int java_line(const char *s, int len, const char *kw, int *from, int *to, int *stat);

#endif
