#ifndef ANALYZE_H
#define ANALYZE_H
#include "buffer.h"
#include "config.h"

struct diag {
    int row, col, len;
    char msg[80];
};

struct diags {
    struct diag *a;
    int n, cap;
};

struct tok {
    const char *s;
    int len, row, col;
    int depth, paren;
    int body;
    int enumc;
    int decl;
    char next;
};

struct toks {
    struct tok *a;
    int n, cap;
};

void diags_free(struct diags *d);
int diags_row(const struct diags *d, int row);
const struct diag *diags_at(const struct diags *d, int row, int col);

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

void analyze_buffer(const struct lang *l, const struct buffer *b, const char *ignore, struct diags *out);
#endif
