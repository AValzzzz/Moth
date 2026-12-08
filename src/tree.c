#include <string.h>
#include "draw.h"
#include "tree.h"
#include "widgets.h"

static void add_vis(struct editor *e, struct node *n, int depth)
{
    e->vis = grow(e->vis, &e->tcap, e->nvis + 1, sizeof(struct tvis));
    e->vis[e->nvis].n = n;
    e->vis[e->nvis++].depth = depth;
    for(int i = 0; n->is_dir && n->expanded && i < n->nchildren; i++)
        add_vis(e, n->children[i], depth + 1);
}

static void rebuild(struct editor *e)
{
    e->nvis = 0;
    add_vis(e, e->proj->tree, 0);
    clamp_view(&e->tsel, &e->tscroll, e->nvis, e->texth < 1 ? 1 : e->texth);
}

static void expand(struct editor *e, struct node *n)
{
    if(!n->loaded && node_load(e->proj, n) < 0)
        editor_msg(e, "cannot read directory");
    else
        n->expanded = 1;
}

void tree_init(struct editor *e)
{
    e->tsel = e->tscroll = 0;
    expand(e, e->proj->tree);
    rebuild(e);
}

void tree_reload(struct editor *e)
{
    project_invalidate(e->proj);
    if(node_load(e->proj, e->proj->tree) < 0)
        editor_msg(e, "cannot read directory");
    e->tsel = 0;
    rebuild(e);
}

static void activate(struct editor *e, struct tvis *v, int collapse)
{
    if(!v->n->is_dir) {
        editor_open(e, v->n->path, 0);
        e->focus = FOCUS_EDITOR;
    } else if(collapse && v->n->expanded && v->depth > 0) {
        v->n->expanded = 0;
    } else {
        expand(e, v->n);
    }
}

void tree_key(struct editor *e, struct key k)
{
    struct tvis *v = e->nvis > 0 ? &e->vis[e->tsel] : NULL;
    if(v == NULL || k.code == KEY_ESC) {
        e->focus = FOCUS_EDITOR;
        e->tree_visible = 0;
    } else if(k.code == KEY_UP || k.code == KEY_DOWN) {
        e->tsel += k.code == KEY_UP ? -1 : 1;
    } else if(k.code == KEY_RIGHT || k.code == KEY_ENTER) {
        activate(e, v, k.code == KEY_ENTER);
    } else if(k.code == KEY_LEFT && v->n->is_dir && v->n->expanded && v->depth > 0) {
        v->n->expanded = 0;
    } else if(k.code == KEY_LEFT) {
        int i = e->tsel;
        while(i > 0 && e->vis[i].depth >= v->depth)
            i--;
        if(e->vis[i].depth < v->depth)
            e->tsel = i;
    } else if(k.mods == 0 && k.code == 'h') {
        e->proj->show_hidden ^= 1;
        tree_reload(e);
    }
    rebuild(e);
}

void tree_draw(struct editor *e, struct fbuf *f, int r, int width)
{
    int idx = e->tscroll + r, w = 0, focus = e->focus == FOCUS_TREE, room = width - 1;
    if(idx < e->nvis) {
        const struct tvis *v = &e->vis[idx];
        const struct node *n = v->n;
        const char *path = e->docs[e->active].path;
        int bg = idx == e->tsel && focus ? COL_TREE_SEL : -1;
        int color = path != NULL && strcmp(path, n->path) == 0 ? COL_TREE_CUR : COL_TEXT;
        put_style(e, f, bg, COL_DIM, -1);
        w = 2 * v->depth < room - 6 ? 2 * v->depth : room - 6 < 0 ? 0 : room - 6;
        put_spaces(f, w);
        w += put_fit(f, !n->is_dir ? "  " : n->expanded ? "▾ " : "▸ ", n->is_dir ? 4 : 2, room - w);
        if(w + icon_width(e) < room)
            w += put_icon(e, f, !n->is_dir ? ICON_FILE : n->expanded ? ICON_DIR_OPEN : ICON_DIR, n->path, bg, -1);
        put_style(e, f, bg, color, -1);
        w += put_ell(f, n->name, strlen(n->name), room - w);
    }
    put_spaces(f, room - w);
    put_style(e, f, focus ? COL_ACCENT : COL_BORDER, -1, -1);
    fbuf_puts(f, "│");
    term_sgr(f, "0");
}

void tree_click(struct editor *e, int r)
{
    if(r < 0 || e->tscroll + r >= e->nvis)
        return;
    e->tsel = e->tscroll + r;
    e->focus = FOCUS_TREE;
    activate(e, &e->vis[e->tsel], 1);
    rebuild(e);
}

void tree_wheel(struct editor *e, int dir)
{
    int h = e->texth < 1 ? 1 : e->texth, max = e->nvis - h < 0 ? 0 : e->nvis - h;
    e->tscroll += 3 * dir;
    if(e->tscroll > max)
        e->tscroll = max;
    if(e->tscroll < 0)
        e->tscroll = 0;
    if(e->tsel < e->tscroll)
        e->tsel = e->tscroll;
    if(e->tsel > e->tscroll + h - 1)
        e->tsel = e->tscroll + h - 1;
    rebuild(e);
}
