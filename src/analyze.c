#include <string.h>
#include "analyze.h"
#include "highlight.h"

struct tstate {
    int comment, macro, depth, paren, body, pend_enum;
    char last;
    char kind[64];
};

int lang_is_word(const struct lang *l, const char *s, int n)
{
    return in_list(l->keywords, s, n) || in_list(l->types, s, n);
}

int is_lang(const struct lang *l, const char *name) { return strcmp(l->name, name) == 0; }
int tok_is(const struct tok *t, const char *s, int n) { return t->len == n && same(t->s, s, n); }
int tok_in(const struct tok *t, const char *list) { return in_list(list, t->s, t->len); }

int java_line(const char *s, int len, const char *kw, int *from, int *to, int *stat)
{
    int i = skip_blanks(s, 0, len), j;
    if(!word_at(s + i, len - i, kw))
        return 0;
    i = skip_blanks(s, i + strlen(kw), len);
    *stat = word_at(s + i, len - i, "static");
    if(*stat)
        i = skip_blanks(s, i + 6, len);
    for(j = i; j < len && !has_char("; \t\r", s[j]); j++)
        ;
    *from = i;
    *to = j;
    return j > i;
}

void toks_free(struct toks *t)
{
    free(t->a);
    memset(t, 0, sizeof(struct toks));
}

static void add_tok(struct toks *t, const struct tstate *st, const char *s, int len, int from, int to, int row)
{
    struct tok *a;
    int k = skip_blanks(s, to, len);
    t->a = grow(t->a, &t->cap, t->n + 1, sizeof(struct tok));
    a = &t->a[t->n++];
    a->s = s + from;
    a->len = to - from;
    a->row = row;
    a->col = from;
    a->depth = st->depth;
    a->paren = st->paren;
    a->body = st->body > 0;
    a->enumc = st->depth > 0 && st->depth <= 64 && (st->kind[st->depth - 1] & 2);
    a->next = k < len ? s[k] : 0;
}

static void punct(struct tstate *st, char c)
{
    if(c == '{') {
        char f = (st->last == ')') | (st->pend_enum << 1);
        st->pend_enum = 0;
        if(st->depth < 64) {
            st->kind[st->depth] = f;
            st->body += f & 1;
        }
        st->depth++;
    } else if(c == '}' && st->depth > 0) {
        st->depth--;
        if(st->depth < 64 && (st->kind[st->depth] & 1))
            st->body--;
    } else if(c == '(' || c == '[') {
        st->paren++;
    } else if(c == ')' || c == ']' || c == ';') {
        if(c != ';' && st->paren > 0)
            st->paren--;
        if(c != ']')
            st->pend_enum = 0;
    }
    st->last = c;
}

static void add_line(struct toks *t, const struct lang *l, int java, struct tstate *st,
                     const char *s, int len, int row)
{
    int i = 0, pre = !st->comment && st->macro, role;
    if(len == 0) {
        st->macro = 0;
        return;
    }
    if(!st->comment && !st->macro) {
        int j = skip_blanks(s, 0, len);
        if(l->preproc > 0 && j < len && s[j] == '#') {
            i = skip_blanks(s, j + 1, len);
            st->macro = s[len - 1] == '\\';
            if(word_at(s + i, len - i, "include"))
                return;
            pre = 1;
            while(i < len && is_word(s[i]))
                i++;
        } else if(java && (word_at(s + j, len - j, "import") || word_at(s + j, len - j, "package"))) {
            return;
        }
    }
    while(i < len) {
        char c = s[i];
        int j = lex_skip(l, s, len, i, &st->comment, &role);
        if(j > i) {
            if(role == HL_STRING && !pre)
                st->last = c;
        } else if(is_word(c)) {
            int num = c >= '0' && c <= '9';
            while(j < len && (is_word(s[j]) || (num && s[j] == '.')))
                j++;
            if(!num)
                add_tok(t, st, s, len, i, j, row);
            if(!num && !pre && j - i == 4 && at(s, len, i, "enum"))
                st->pend_enum = 1;
            if(!pre)
                st->last = s[j - 1];
        } else {
            if(!pre && !is_blank(c))
                punct(st, c);
            j = i + 1;
        }
        i = j;
    }
    st->macro = pre && s[len - 1] == '\\';
}

void toks_text(struct toks *t, const struct lang *l, const char *text, int len)
{
    struct tstate st;
    memset(&st, 0, sizeof(struct tstate));
    for(int i = 0, row = 0, java = is_lang(l, "java"); i < len; row++) {
        int j = line_end(text, i, len), n = j - i;
        if(n > 0 && text[j - 1] == '\r')
            n--;
        add_line(t, l, java, &st, text + i, n, row);
        i = j + 1;
    }
}

void toks_buffer(struct toks *t, const struct lang *l, const struct buffer *b)
{
    struct tstate st;
    memset(&st, 0, sizeof(struct tstate));
    for(int r = 0, java = is_lang(l, "java"); r < buffer_nlines(b); r++) {
        int len;
        const char *s = buffer_line(b, r, &len);
        add_line(t, l, java, &st, s, len, r);
    }
}

static int cmp_name(const struct tok *x, const char *s, int n)
{
    for(int i = 0; i < x->len && i < n; i++) {
        if(x->s[i] != s[i])
            return (unsigned char)x->s[i] - (unsigned char)s[i];
    }
    return x->len - n;
}

static int by_name(const void *a, const void *b)
{
    const struct tok *x = a, *y = b;
    int r = cmp_name(x, y->s, y->len);
    if(r != 0)
        return r;
    return x->row != y->row ? x->row - y->row : x->col - y->col;
}

void toks_sort(struct toks *t)
{
    if(t->n > 1)
        qsort(t->a, t->n, sizeof(struct tok), by_name);
}

int toks_count(const struct toks *t, const char *s, int n)
{
    int lo = 0, hi = t->n, c = 0;
    while(lo < hi) {
        int mid = (lo + hi) / 2;
        if(cmp_name(&t->a[mid], s, n) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    while(lo + c < t->n && cmp_name(&t->a[lo + c], s, n) == 0)
        c++;
    return c;
}
