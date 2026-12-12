#include <stdio.h>
#include <string.h>
#include "analyze.h"
#include "highlight.h"

enum { DK_NONE, DK_SFUNC, DK_SVAR, DK_PMETHOD, DK_PFIELD, DK_LOCAL, NDK };

static const char *kind_text[NDK] = {
    "", "unused static function", "unused static variable", "unused private method",
    "unused private field", "unused local variable"
};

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
    a->decl = DK_NONE;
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
            j = num ? i : word_end(l, s, len, i);
            while(num && j < len && (is_word(s[j]) || s[j] == '.'))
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

void diags_free(struct diags *d)
{
    free(d->a);
    memset(d, 0, sizeof(struct diags));
}

int diags_row(const struct diags *d, int row)
{
    int lo = 0, hi = d->n;
    while(lo < hi) {
        int mid = (lo + hi) / 2;
        if(d->a[mid].row < row)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

const struct diag *diags_at(const struct diags *d, int row, int col)
{
    for(int i = diags_row(d, row); i < d->n && d->a[i].row == row; i++) {
        if(col >= d->a[i].col && col <= d->a[i].col + d->a[i].len)
            return &d->a[i];
    }
    return NULL;
}

static void add_diag(struct diags *d, int row, int col, const char *name, int len, const char *what)
{
    struct diag *g;
    d->a = grow(d->a, &d->cap, d->n + 1, sizeof(struct diag));
    g = &d->a[d->n++];
    g->row = row;
    g->col = col;
    g->len = len;
    snprintf(g->msg, sizeof(g->msg), "%s %.*s", what, len, name);
}

static int by_pos(const void *a, const void *b)
{
    const struct diag *x = a, *y = b;
    return x->row != y->row ? x->row - y->row : x->col - y->col;
}

static void mark_line(struct tok *a, const struct lang *l, int java, int i, int j)
{
    if(!java) {
        for(int k = i + 1; k < j && a[i].depth == 0 && a[i].paren == 0 && tok_is(&a[i], "static", 6); k++) {
            if(has_char("(=;[,", a[k].next)) {
                a[k].decl = a[k].next == '(' ? DK_SFUNC : DK_SVAR;
                return;
            }
        }
        return;
    }
    for(int k = i; k < j; k++) {
        if(!tok_is(&a[k], "private", 7) || a[k].depth == 0 || a[k].body)
            continue;
        for(int m = k + 1; m < j && !tok_in(&a[m], "class interface enum record"); m++) {
            if(has_char("(=;", a[m].next)) {
                a[m].decl = a[m].next == '(' ? DK_PMETHOD : DK_PFIELD;
                break;
            }
        }
        return;
    }
    for(int k = i + 1; k < j; k++) {
        const struct tok *p = &a[k - 1];
        if(a[k].body && (a[k].next == '=' || a[k].next == ';') && p->next == a[k].s[0]
           && (!in_list(l->keywords, p->s, p->len) || tok_is(p, "var", 3)) && !tok_is(p, "yield", 5))
            a[k].decl = DK_LOCAL;
    }
}

static void report(const struct toks *t, const char *ignore, struct diags *out)
{
    for(int i = 0, j; i < t->n; i = j) {
        int dc = 0;
        for(j = i; j < t->n && tok_is(&t->a[j], t->a[i].s, t->a[i].len); j++)
            dc += t->a[j].decl != DK_NONE;
        for(int k = i; dc == j - i && k < j && !in_list(ignore, t->a[i].s, t->a[i].len); k++)
            add_diag(out, t->a[k].row, t->a[k].col, t->a[k].s, t->a[k].len, kind_text[t->a[k].decl]);
    }
}

static int ocaml_bound(const struct toks *t, const struct lang *l, int i)
{
    const struct tok *k;
    int n = i + 1 < t->n && tok_is(&t->a[i + 1], "rec", 3) ? i + 2 : i + 1;
    if(i < 0 || n >= t->n || t->a[n].row != t->a[i].row || !tok_in(&t->a[i], "let and"))
        return -1;
    k = &t->a[n];
    for(const char *s = t->a[i].s + t->a[i].len; n == i + 1 && s < k->s; s++) {
        if(!has_char(" \t*+", *s))
            return -1;
    }
    return k->s[0] < 'a' || k->s[0] > 'z' || k->next == ',' || in_list(l->keywords, k->s, k->len) ? -1 : n;
}

struct olet {
    int tok, name;
    int from;
};

static int ocaml_used(const struct toks *t, const struct lang *l, int i, const struct tok *name)
{
    for(i++; i < t->n; i++) {
        const struct tok *k = &t->a[i];
        if(k->col == 0 && ((tok_is(k, "let", 3) && k->decl != DK_LOCAL) || tok_in(k, "type module open exception class external")))
            return 0;
        if(tok_is(k, name->s, name->len) && ocaml_bound(t, l, i - 1) != i && ocaml_bound(t, l, i - 2) != i)
            return 1;
    }
    return 0;
}

static void ocaml_unused(const struct toks *t, const struct lang *l, const char *ignore, struct diags *out)
{
    struct olet *a = NULL;
    int *open = NULL;
    int n = 0, cap = 0, no = 0, ocap = 0;
    for(int i = 0; i < t->n; i++) {
        const struct tok *k = &t->a[i];
        int let = tok_is(k, "let", 3), and = tok_is(k, "and", 3) && no > 0 && open[no - 1] >= 0;
        if(let || and || tok_in(k, "begin struct sig object")) {
            open = grow(open, &ocap, no + 1, sizeof(int));
            open[no++] = let || and ? n : -1;
        }
        if(let || and) {
            a = grow(a, &cap, n + 1, sizeof(struct olet));
            a[n].tok = i;
            a[n].name = ocaml_bound(t, l, i);
            a[n++].from = -1;
        } else if(tok_is(k, "end", 3)) {
            while(no > 0 && open[--no] >= 0)
                ;
        } else if(tok_is(k, "in", 2)) {
            int top = no, rec;
            while(no > 0 && open[no - 1] >= 0 && !tok_is(&t->a[a[open[no - 1]].tok], "let", 3))
                no--;
            if(no == 0 || open[no - 1] < 0)
                continue;
            let = a[open[--no]].tok;
            rec = tok_is(&t->a[let + 1], "rec", 3);
            for(int m = no; m < top; m++) {
                a[open[m]].from = rec ? let : i;
                t->a[a[open[m]].tok].decl = DK_LOCAL;
            }
        }
    }
    for(int i = 0; i < n; i++) {
        const struct tok *k = a[i].name >= 0 ? &t->a[a[i].name] : NULL;
        if(k != NULL && a[i].from >= 0 && !in_list(ignore, k->s, k->len) && !ocaml_used(t, l, a[i].from, k))
            add_diag(out, k->row, k->col, k->s, k->len, kind_text[DK_LOCAL]);
    }
    free(a);
    free(open);
}

void analyze_buffer(const struct lang *l, const struct buffer *b, const char *ignore, struct diags *out)
{
    struct toks t = {NULL, 0, 0};
    int java = is_lang(l, "java"), ocaml = is_lang(l, "ocaml");
    out->n = 0;
    if(!java && !ocaml && !is_lang(l, "c"))
        return;
    toks_buffer(&t, l, b);
    if(ocaml)
        ocaml_unused(&t, l, ignore, out);
    for(int i = 0, j; !ocaml && i < t.n; i = j) {
        for(j = i; j < t.n && t.a[j].row == t.a[i].row; j++)
            ;
        mark_line(t.a, l, java, i, j);
    }
    if(!ocaml) {
        toks_sort(&t);
        report(&t, ignore, out);
    }
    for(int r = 0; java && r < buffer_nlines(b); r++) {
        int len, i, j, k, stat;
        const char *s = buffer_line(b, r, &len);
        if(!java_line(s, len, "import", &i, &j, &stat) || stat || s[j - 1] == '*')
            continue;
        for(k = j; k > i && s[k - 1] != '.'; k--)
            ;
        if(toks_count(&t, s + k, j - k) == 0)
            add_diag(out, r, k, s + k, j - k, "unused import");
    }
    toks_free(&t);
    if(out->n > 1)
        qsort(out->a, out->n, sizeof(struct diag), by_pos);
}
