#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "editor.h"
#include "tree.h"
#include "widgets.h"

enum { IDLE_TICKS = 5 };

char *abs_path(const char *path)
{
    char cwd[4096];
    if(path[0] == '/' || getcwd(cwd, sizeof(cwd)) == NULL)
        return str_dup(path);
    return path_join(cwd, path);
}

const char *errtext(int err)
{
    switch(err) {
    case ENOENT: return "no such file";
    case EACCES: return "permission denied";
    case EISDIR: return "is a directory";
    case ENOSPC: return "no space left on device";
    default: return "I/O error";
    }
}

void editor_msg(struct editor *e, const char *s)
{
    snprintf(e->msg, sizeof(e->msg), "%s", s);
    e->dirty = 1;
}

struct doc *doc(struct editor *e) { return &e->docs[e->active]; }

int readonly(struct editor *e)
{
    int ro = buffer_readonly(doc(e)->buf);
    if(ro)
        editor_msg(e, "read-only");
    return ro;
}

int lt(struct pos a, struct pos b) { return a.row < b.row || (a.row == b.row && a.col < b.col); }

void clamp_pos(const struct buffer *b, struct pos *p)
{
    int len;
    if(p->row >= buffer_nlines(b))
        p->row = buffer_nlines(b) - 1;
    if(p->row < 0)
        p->row = 0;
    buffer_line(b, p->row, &len);
    if(p->col > len)
        p->col = len;
    if(p->col < 0)
        p->col = 0;
}

void doc_clamp(struct doc *d)
{
    clamp_pos(d->buf, &d->cur);
    clamp_pos(d->buf, &d->anchor);
}

int sel_range(struct doc *d, struct pos *a, struct pos *z)
{
    if(!d->sel)
        return 0;
    *a = lt(d->cur, d->anchor) ? d->cur : d->anchor;
    *z = lt(d->cur, d->anchor) ? d->anchor : d->cur;
    return lt(*a, *z);
}

int any_modified(const struct editor *e)
{
    for(int i = 0; i < e->ndocs; i++) {
        if(buffer_modified(e->docs[i].buf))
            return 1;
    }
    return 0;
}

const char *rel_path(const struct editor *e, const char *path)
{
    int n = strlen(e->proj->root);
    return starts_with(path, e->proj->root) && path[n] == '/' ? path + n + 1 : path;
}

static void load_config(struct editor *e)
{
    struct config c;
    char path[4096];
    config_init(&c);
    if(config_user_path(path, sizeof(path)) == 0) {
        config_ensure(path);
        config_load_file(&c, path);
    }
    config_load_file(&c, ".oki/config");
    if(!keys_text(&c.keys, ACT_QUIT, path, sizeof(path)))
        keys_bind(&c.keys, 'q', MOD_CTRL, ACT_QUIT);
    config_free(&e->cfg);
    e->cfg = c;
    plugins_load(&e->plugs, c.disabled);
    e->show_help = c.help_bar;
    e->fo.default_eol = c.default_eol;
    e->fo.mixed = c.mixed;
    e->fo.trim = c.trim;
    e->fo.final_newline = c.final_newline;
    e->proj->ignore = c.ignore;
    e->proj->show_hidden = c.show_hidden;
    e->lang = NULL;
    if(c.nerr > 1)
        snprintf(e->msg, sizeof(e->msg), "config, %d problems, the first: %s", c.nerr, c.err);
    else if(c.nerr == 1)
        snprintf(e->msg, sizeof(e->msg), "config: %s", c.err);
    for(int i = 0; i < e->ndocs; i++) {
        buffer_set_limit(e->docs[i].buf, c.undo_limit);
        e->docs[i].hvalid = e->docs[i].avalid = 0;
    }
}

void editor_reload(struct editor *e)
{
    load_config(e);
    e->proj->tree->loaded = 0;
    tree_init(e);
}

static void doc_free(struct doc *d)
{
    buffer_destroy(d->buf);
    free(d->path);
    free(d->hstate);
    diags_free(&d->dg);
}

void close_doc(struct editor *e, int idx)
{
    struct doc *d = &e->docs[idx];
    char q[300];
    snprintf(q, sizeof(q), "%s has unsaved changes. Close anyway? (y/n)",
             d->path != NULL ? base_name(d->path) : "[no name]");
    if(buffer_modified(d->buf) && !confirm(e, q))
        return;
    doc_free(d);
    memmove(d, d + 1, (e->ndocs - idx - 1) * sizeof(struct doc));
    e->ndocs--;
    if(idx < e->active)
        e->active--;
    if(e->active >= e->ndocs)
        e->active = e->ndocs - 1;
    if(e->ndocs == 0) {
        e->active = 0;
        editor_open(e, NULL, 0);
    }
    e->mdrag = 0;
    e->dirty = 1;
}

static int palette(struct editor *e)
{
    char *items[NACT];
    int acts[NACT], n = 0, r;
    for(int act = 1; act < NACT; act++) {
        char key[40], label[120];
        if(act == ACT_PALETTE || act - ACT_BUF1 >= e->ndocs)
            continue;
        keys_text(&e->cfg.keys, act, key, sizeof(key));
        snprintf(label, sizeof(label), "%s\037%s", action_label(act), key);
        acts[n] = act;
        items[n++] = str_dup(label);
    }
    r = picker(e, "Commands", "run", items, n);
    for(int i = 0; i < n; i++)
        free(items[i]);
    return r >= 0 ? acts[r] : ACT_NONE;
}

static int do_action(struct editor *e, int act)
{
    int r;
    if(act == ACT_PALETTE)
        act = palette(e);
    r = edit_action(e, act);
    if(r == 0)
        r = find_action(e, act);
    if(r == 0)
        r = code_action(e, act);
    if(r != 0)
        return r;
    if(act >= ACT_BUF1 && act <= ACT_BUF9 && act - ACT_BUF1 < e->ndocs)
        e->active = act - ACT_BUF1;
    switch(act) {
    case ACT_QUIT:
        e->quit = !any_modified(e) || confirm(e, "Unsaved changes. Quit anyway? (y/n)");
        break;
    case ACT_TREE:
        e->tree_visible = !(e->tree_visible && e->focus == FOCUS_TREE);
        e->focus = e->tree_visible ? FOCUS_TREE : FOCUS_EDITOR;
        if(e->tree_visible)
            tree_reload(e);
        break;
    case ACT_NEXTBUF:
        e->active = (e->active + 1) % e->ndocs;
        break;
    case ACT_PREVBUF:
        e->active = (e->active + e->ndocs - 1) % e->ndocs;
        break;
    case ACT_HELPBAR:
        e->show_help ^= 1;
        break;
    case ACT_CLOSE:
        close_doc(e, e->active);
        break;
    case ACT_NEWFILE:
        editor_open(e, NULL, 0);
        break;
    }
    return 1;
}

static int top_row(const struct doc *d)
{
    return d->sel && d->anchor.row < d->cur.row ? d->anchor.row : d->cur.row;
}

static void handle_key(struct editor *e, struct key k)
{
    struct doc *d;
    int act = keys_lookup(&e->cfg.keys, k.code, k.mods), r = 0;
    int prev = e->active, row = top_row(doc(e)), tree = e->focus == FOCUS_TREE;
    int move = (k.code >= KEY_UP && k.code <= KEY_PGDN) || k.code == KEY_ESC;
    e->dirty = 1;
    if(k.code == KEY_MOUSE) {
        do_mouse(e, k);
        return;
    }
    if(act != ACT_NONE)
        r = do_action(e, act);
    else if(tree)
        tree_key(e, k);
    else
        edit_key(e, k);
    if(e->quit)
        return;
    d = &e->docs[prev < e->ndocs ? prev : e->active];
    if(r == 2) {
        d->hvalid = d->avalid = 0;
    } else if(act == ACT_NONE && !tree) {
        if(top_row(d) < row)
            row = top_row(d);
        if(d->hvalid > row + 1)
            d->hvalid = row + 1;
        if(!move)
            d->avalid = 0;
    }
    doc_clamp(doc(e));
    if(act != ACT_NONE || (k.code != KEY_UP && k.code != KEY_DOWN && k.code != KEY_PGUP && k.code != KEY_PGDN))
        set_want(e);
}

struct editor *editor_create(struct project *p)
{
    struct editor *e = xcalloc(1, sizeof(struct editor));
    e->proj = p;
    load_config(e);
    return e;
}

void editor_destroy(struct editor *e)
{
    for(int i = 0; i < e->ndocs; i++)
        doc_free(&e->docs[i]);
    free(e->docs);
    free(e->hroles);
    strlist_free(&e->choices);
    strlist_free(&e->kept);
    plugins_free(&e->plugs);
    fbuf_free(&e->clip);
    fbuf_free(&e->paste);
    fbuf_free(&e->pat);
    free(e->vis);
    config_free(&e->cfg);
    project_close(e->proj);
    free(e);
}

void editor_open(struct editor *e, const char *path, int line)
{
    struct doc *d;
    int idx = -1;
    for(int i = 0; path != NULL && i < e->ndocs; i++) {
        if(e->docs[i].path != NULL && strcmp(e->docs[i].path, path) == 0)
            idx = i;
    }
    if(idx < 0) {
        e->docs = grow(e->docs, &e->cap, e->ndocs + 1, sizeof(struct doc));
        d = &e->docs[e->ndocs];
        memset(d, 0, sizeof(struct doc));
        d->hlang = -1;
        d->buf = buffer_create();
        buffer_set_limit(d->buf, e->cfg.undo_limit);
        if(path != NULL) {
            int r = fileio_load(d->buf, path, &e->fo);
            if(r < 0 && errno != ENOENT) {
                snprintf(e->msg, sizeof(e->msg), "%s: %s", path, errtext(errno));
                buffer_destroy(d->buf);
                return;
            }
            d->path = str_dup(path);
            if(r < 0) {
                editor_msg(e, "new file");
            } else if(r == 1) {
                buffer_set_readonly(d->buf, e->cfg.binary_readonly);
                editor_msg(e, e->cfg.binary_readonly ? "binary file: opened read-only" : "binary file");
            }
        }
        idx = e->ndocs++;
    }
    e->active = idx;
    d = &e->docs[idx];
    if(line > 0) {
        d->cur.row = line - 1;
        d->cur.col = 0;
        d->sel = 0;
        clamp_pos(d->buf, &d->cur);
    }
    e->dirty = 1;
}

void editor_run(struct editor *e)
{
    int idle = 0;
    if(e->ndocs == 0)
        editor_open(e, NULL, 0);
    tree_init(e);
    if(term_enable_raw() < 0) {
        fprintf(stderr, "oki: standard input is not a terminal\n");
        return;
    }
    e->dirty = 1;
    while(!e->quit) {
        struct key k;
        editor_refresh(e);
        k = term_read_key(&e->paste);
        if(k.code == KEY_NONE) {
            if(++idle == IDLE_TICKS && !doc(e)->avalid)
                analyze_doc(e);
            continue;
        }
        idle = 0;
        e->msg[0] = 0;
        handle_key(e, k);
    }
    term_disable_raw();
}
