#include "format.h"
#include "highlight.h"

struct scan {
    int depth;
    int paren;
    int comment;
    int last;
};

static int default_label(const char *r, int rn)
{
    int i = skip_blanks(r, 7, rn);
    return i < rn && r[i] == ':';
}

static int is_goto(const char *r, int rn)
{
    int k = 0;
    while(k < rn && is_word(r[k]))
        k++;
    return k > 0 && k == rn - 1 && r[k] == ':';
}

static void scan_line(const struct lang *l, const char *s, int len, struct scan *sc)
{
    for(int i = 0, j, role; i < len; i = j) {
        char c = s[i];
        j = lex_skip(l, s, len, i, &sc->comment, &role);
        if(j > i) {
            if(role == HL_STRING)
                sc->last = c;
            continue;
        }
        j = i + 1;
        if(c == '{')
            sc->depth++;
        else if(c == '}' && sc->depth > 0)
            sc->depth--;
        else if(c == '(' || c == '[')
            sc->paren++;
        else if((c == ')' || c == ']') && sc->paren > 0)
            sc->paren--;
        if(!is_blank(c))
            sc->last = c;
    }
}

static void put_indent(struct fbuf *f, int col, int tw, int use_spaces)
{
    for(int k = 0; !use_spaces && k < col / tw; k++)
        fbuf_put(f, "\t", 1);
    for(int k = 0; k < (use_spaces ? col : col % tw); k++)
        fbuf_put(f, " ", 1);
}

static void format_builtin(const struct lang *l, const char *text, int len, int tw, int use_spaces,
                           struct fbuf *out)
{
    struct scan sc = {0, 0, 0, 0};
    const char *bs = l->block_start != NULL ? l->block_start : "", *lc = l->comment != NULL ? l->comment : "";
    int i = 0, more = 1, first = 1, macro = 0, content = 0, delta = 0, cdelta = 0;
    while(more) {
        const char *s, *r;
        int j = line_end(text, i, len), n = j - i, ind = 0, col = 0, rn, newcol, incom = sc.comment, cont;
        more = j < len;
        s = text + i;
        i = j + 1;
        for(; ind < n && is_blank(s[ind]); ind++)
            col += s[ind] == '\t' ? tw - col % tw : 1;
        r = s + ind;
        for(rn = n - ind; rn > 0 && is_blank(r[rn - 1]); rn--)
            ;
        if(!first)
            fbuf_put(out, "\n", 1);
        first = 0;
        content = rn > 0;
        if(!content) {
            macro = 0;
            continue;
        }
        if(macro || (!incom && l->preproc > 0 && r[0] == '#')) {
            fbuf_put(out, s, ind + rn);
            macro = r[rn - 1] == '\\';
            continue;
        }
        cont = sc.paren > 0 || (sc.last != 0 && !has_char(";{},:", sc.last));
        if(incom) {
            newcol = col + cdelta;
        } else if(r[0] != '{' && r[0] != '}' && cont) {
            newcol = col + delta;
        } else {
            int level = sc.depth;
            if(r[0] == '}') {
                for(int k = 0; k < rn && r[k] == '}'; k++) {
                    if(level > 0)
                        level--;
                }
            } else if(word_at(r, rn, "case") || (word_at(r, rn, "default") && default_label(r, rn))) {
                if(!l->case_indent && level > 0)
                    level--;
            } else if(is_goto(r, rn)) {
                level = 0;
            }
            newcol = level * tw;
            if(!(at(r, rn, 0, bs) || at(r, rn, 0, lc)))
                delta = newcol - col;
        }
        if(newcol < 0)
            newcol = 0;
        if(!incom)
            cdelta = newcol - col;
        put_indent(out, newcol, tw, use_spaces);
        fbuf_put(out, r, rn);
        scan_line(l, r, rn, &sc);
        if(r[0] == '@' && !incom && sc.paren == 0 && !sc.comment)
            sc.last = ';';
    }
    if(content)
        fbuf_put(out, "\n", 1);
}

int format_text(const struct plugins *ps, const char *text, int len, const struct fmtopts *o,
                struct fbuf *out, char *err, int errsize)
{
    const struct plugin *p = o->lang != NULL ? plugin_for(ps, o->lang->name) : NULL;
    int r = p != NULL ? plugin_format(p, text, len, o, out, err, errsize) : -2;
    if(r != -2)
        return r;
    if(o->lang == NULL || !o->lang->builtin_format)
        return p != NULL ? -1 : 1;
    format_builtin(o->lang, text, len, o->tab_width, o->use_spaces, out);
    return 0;
}
