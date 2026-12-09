#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "format.h"
#include "tree.h"
#include "widgets.h"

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
    int ran = 0;
    note[0] = 0;
    if(l == NULL || buffer_readonly(d->buf))
        return;
    buffer_group_begin(d->buf);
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

static void do_save(struct editor *e)
{
    struct doc *d = doc(e);
    char note[400];
    const char *rel;
    int named = d->path == NULL;
    if(named)
        d->path = choose_save_path(e);
    if(d->path == NULL)
        return;
    save_actions(e, note, sizeof(note));
    rel = rel_path(e, d->path);
    if(e->cfg.backup && fileio_backup(d->path) < 0) {
        snprintf(e->msg, sizeof(e->msg), "%s: cannot write the backup, not saved", rel);
    } else if(fileio_save(d->buf, d->path, &e->fo) < 0) {
        snprintf(e->msg, sizeof(e->msg), "%s: %s", rel, errtext(errno));
    } else {
        snprintf(e->msg, sizeof(e->msg), "Saved %s%s%s%s", rel, note[0] ? " (" : "", note, note[0] ? ")" : "");
        project_invalidate(e->proj);
        if(e->tree_visible && named)
            tree_reload(e);
    }
}

int code_action(struct editor *e, int act)
{
    char fe[200];
    int r;
    switch(act) {
    case ACT_SAVE:
        do_save(e);
        return 2;
    case ACT_FORMAT:
        r = format_doc(e, fe, sizeof(fe));
        editor_msg(e, r == 1 ? "no formatter for this file" : r < 0 ? fe : r == 2 ? "Formatted" : "Already formatted");
        return 2;
    }
    return 0;
}
