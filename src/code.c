#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "format.h"
#include "tree.h"
#include "widgets.h"

void analyze_doc(struct editor *e)
{
    struct doc *d = doc(e);
    int n = d->path != NULL ? strlen(d->path) : 0;
    d->avalid = 0;
    d->dg.n = 0;
    if(!e->cfg.diagnostics || e->lang == NULL || (n >= 2 && strcmp(d->path + n - 2, ".h") == 0))
        return;
    analyze_buffer(e->lang, d->buf, e->cfg.unused_ignore, &d->dg);
    d->avalid = 1;
    e->dirty = 1;
}

static int format_doc(struct editor *e, char *err, int errsize)
{
    struct doc *d = doc(e);
    const struct lang *l = config_lang(&e->cfg, d->path);
    struct fbuf in = {NULL, 0, 0}, out = {NULL, 0, 0};
    struct pos keep = d->cur, a = {0, 0}, z = {buffer_nlines(d->buf) - 1, 0};
    int r = 0;
    err[0] = 0;
    if(l == NULL)
        return 1;
    buffer_line(d->buf, z.row, &z.col);
    if(!buffer_readonly(d->buf))
        buffer_text(d->buf, a, z, &in);
    if(in.len > 0) {
        struct fmtopts o = {d->path, l, config_tab_width(&e->cfg, l), config_use_spaces(&e->cfg, l), buffer_eol(d->buf)};
        r = format_text(&e->plugs, in.data, in.len, &o, &out, err, errsize);
        if(r == 0 && !(out.len == in.len && same(out.data, in.data, in.len))) {
            buffer_replace_all(d->buf, out.data, out.len);
            d->sel = 0;
            d->cur = keep;
            doc_clamp(d);
            r = 2;
        }
    }
    fbuf_free(&in);
    fbuf_free(&out);
    return r;
}

static const char *remembered(void *ctx, const char *sym)
{
    struct editor *e = ctx;
    int n = strlen(sym);
    for(int i = e->choices.n - 1; i >= 0; i--) {
        const char *c = e->choices.a[i];
        if(same(c, sym, n) && c[n] == '\t')
            return c + n + 1;
    }
    return NULL;
}

static void shift_after(struct doc *d, int row, int delta)
{
    d->cur.row += row <= d->cur.row ? delta : 0;
    d->anchor.row += row <= d->anchor.row ? delta : 0;
}

static void remove_unused(struct doc *d, const struct unused *u)
{
    int kc = 0, ka = 0;
    imports_remove(d->buf, u);
    for(int i = 0; i < u->n; i++) {
        kc += u->rows[i] < d->cur.row;
        ka += u->rows[i] < d->anchor.row;
    }
    d->cur.row -= kc;
    d->anchor.row -= ka;
    d->sel = 0;
}

static const char *pick_module(void *ctx, const char *name, const struct strlist *cand)
{
    struct editor *e = ctx;
    const char *mem = remembered(e, name);
    char s[800];
    int i = mem != NULL ? strlist_find(cand, mem, strlen(mem)) : -1;
    if(i >= 0)
        return cand->a[i];
    snprintf(s, sizeof(s), "Import %s", name);
    i = picker(e, s, "import", cand->a, cand->n);
    if(i < 0)
        return NULL;
    snprintf(s, sizeof(s), "%s\t%s", name, cand->a[i]);
    strlist_add(&e->choices, s, strlen(s), 0);
    return cand->a[i];
}

static int add_imports(struct editor *e, const struct lang *l)
{
    struct doc *d = doc(e);
    struct strlist added = {NULL, 0, 0};
    int first = -1, before = buffer_nlines(d->buf), n;
    imports_add_missing(e->proj, l, d->path, d->buf, pick_module, e, &added, &first);
    if(first >= 0)
        shift_after(d, first, buffer_nlines(d->buf) - before);
    n = added.n;
    strlist_free(&added);
    return n;
}

static int confirm_unused(struct editor *e, struct unused *u)
{
    struct doc *d = doc(e);
    struct fbuf q = {NULL, 0, 0};
    char key[4700];
    int n = 0, yes;
    for(int i = 0; i < u->n; i++) {
        snprintf(key, sizeof(key), "%s\t%s", d->path, u->names.a[i]);
        if(strlist_find(&e->kept, key, strlen(key)) >= 0) {
            free(u->names.a[i]);
            continue;
        }
        u->rows[n] = u->rows[i];
        u->names.a[n++] = u->names.a[i];
    }
    u->n = u->names.n = n;
    if(n == 0)
        return 0;
    fbuf_puts(&q, "These includes look unused, remove them? (y/n)");
    for(int i = 0; i < n; i++) {
        fbuf_puts(&q, " ");
        fbuf_puts(&q, u->names.a[i]);
    }
    d->hvalid = d->avalid = 0;
    yes = confirm(e, prompt_cstr(&q));
    for(int i = 0; i < n && !yes; i++) {
        snprintf(key, sizeof(key), "%s\t%s", d->path, u->names.a[i]);
        strlist_add(&e->kept, key, strlen(key), 0);
    }
    fbuf_free(&q);
    return yes;
}

static int organize_imports(struct editor *e, const struct lang *l)
{
    struct doc *d = doc(e);
    struct unused u = {NULL, 0, 0, 0, {NULL, 0, 0}};
    int n = strlen(d->path), c = is_lang(l, "c");
    if(c && n > 2 && strcmp(d->path + n - 2, ".h") == 0)
        return 0;
    imports_unused(e->proj, l, d->buf, &u);
    n = u.n > 0 && (!c || confirm_unused(e, &u)) ? u.n : 0;
    if(n > 0)
        remove_unused(d, &u);
    unused_free(&u);
    return n;
}

static void note_put(char *note, int size, const char *s)
{
    int n = strlen(note);
    snprintf(note + n, size - n, "%s%s", n > 0 ? ", " : "", s);
}

static void save_actions(struct editor *e, char *note, int size)
{
    struct doc *d = doc(e);
    const struct lang *l = config_lang(&e->cfg, d->path);
    char part[300];
    int n, ran = 0;
    note[0] = 0;
    if(l == NULL || buffer_readonly(d->buf))
        return;
    buffer_group_begin(d->buf);
    project_invalidate(e->proj);
    if(config_on_save(&e->cfg, l, "add_imports")) {
        ran = 1;
        n = add_imports(e, l);
        snprintf(part, sizeof(part), "+%d import(s)", n);
        if(n > 0)
            note_put(note, size, part);
    }
    if(config_on_save(&e->cfg, l, "organize_imports")) {
        ran = 1;
        n = organize_imports(e, l);
        snprintf(part, sizeof(part), "-%d unused import(s)", n);
        if(n > 0)
            note_put(note, size, part);
    }
    if(config_on_save(&e->cfg, l, "format")) {
        char fe[200];
        int r = format_doc(e, fe, sizeof(fe));
        ran = 1;
        snprintf(part, sizeof(part), "not formatted: %s", fe);
        if(r != 0)
            note_put(note, size, r == 2 ? "formatted" : r == 1 ? "no formatter for this file" : part);
    }
    buffer_group_end(d->buf);
    d->sel = 0;
    doc_clamp(d);
    if(note[0] == 0 && ran)
        note_put(note, size, "nothing to change");
}

static int rename_doc(struct editor *e, char *why, int size)
{
    struct doc *d = doc(e);
    struct fbuf t = {NULL, 0, 0};
    char *to, *dir;
    int ok = 0;
    fbuf_puts(&t, rel_path(e, d->path));
    if(!prompt(e, "Rename to: ", &t, NULL, NULL) || t.len == 0) {
        fbuf_free(&t);
        return 0;
    }
    to = abs_path(prompt_cstr(&t));
    dir = str_ndup(to, last_index(to, '/') + 1);
    if(strcmp(to, d->path) == 0)
        ok = 1;
    else if(name_taken(e, to))
        snprintf(why, size, "%s is already used, name not changed", prompt_cstr(&t));
    else if(!fs_test("-d", dir))
        snprintf(why, size, "no such folder, name not changed");
    else if(fs_test("-e", d->path) && fs_move(d->path, to) < 0)
        snprintf(why, size, "cannot rename, name not changed");
    else
        ok = 1;
    if(ok) {
        free(d->path);
        d->path = to;
    } else {
        free(to);
    }
    free(dir);
    fbuf_free(&t);
    return 1;
}

static void do_save(struct editor *e, int as)
{
    struct doc *d = doc(e);
    char note[400], why[300] = "";
    const char *rel;
    int named = d->path == NULL;
    if(named)
        d->path = choose_save_path(e);
    if(d->path == NULL || (as && !named && !rename_doc(e, why, sizeof(why))))
        return;
    save_actions(e, note, sizeof(note));
    if(why[0] != 0)
        snprintf(note, sizeof(note), "%s", why);
    rel = rel_path(e, d->path);
    if(e->cfg.backup && fileio_backup(d->path) < 0) {
        snprintf(e->msg, sizeof(e->msg), "%s: cannot write the backup, not saved", rel);
    } else if(fileio_save(d->buf, d->path, &e->fo) < 0) {
        snprintf(e->msg, sizeof(e->msg), "%s: %s", rel, errtext(errno));
    } else {
        snprintf(e->msg, sizeof(e->msg), "Saved %s%s%s%s", rel, note[0] ? " (" : "", note, note[0] ? ")" : "");
        project_invalidate(e->proj);
        if(e->tree_visible && (as || named))
            tree_reload(e);
    }
}

int code_action(struct editor *e, int act)
{
    char fe[200];
    int r;
    switch(act) {
    case ACT_SAVE:
    case ACT_SAVE_AS:
        do_save(e, act == ACT_SAVE_AS);
        return 2;
    case ACT_FORMAT:
        r = format_doc(e, fe, sizeof(fe));
        editor_msg(e, r == 1 ? "no formatter for this file" : r < 0 ? fe : r == 2 ? "Formatted" : "Already formatted");
        return 2;
    }
    return 0;
}
