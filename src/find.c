#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "widgets.h"

enum { MAX_LIST = 1000 };

int match_at(struct editor *e, const char *s, int len, int i)
{
    int pl = e->pat.len;
    if(i + pl > len)
        return 0;
    for(int k = 0; k < pl; k++) {
        char a = s[i + k], b = e->pat.data[k];
        if(e->cfg.search_icase ? lower(a) != lower(b) : a != b)
            return 0;
    }
    return !e->cfg.search_word || ((i == 0 || !is_word(s[i - 1])) && (i + pl == len || !is_word(s[i + pl])));
}

static int find(struct editor *e, struct pos from, int dir, struct pos *out)
{
    const struct doc *d = doc(e);
    int n = buffer_nlines(d->buf), pl = e->pat.len;
    for(int step = 0; pl > 0 && step <= n; step++) {
        int len, lo = 0, r = ((from.row + dir * step) % n + n) % n;
        const char *s = buffer_line(d->buf, r, &len);
        int hi = len - pl;
        if((step == 0 && dir < 0) || (step == n && dir > 0))
            hi = from.col - 1 < hi ? from.col - 1 : hi;
        else if((step == 0 && dir > 0) || (step == n && dir < 0))
            lo = from.col;
        for(int i = dir > 0 ? lo : hi; i >= lo && i <= hi; i += dir) {
            if(match_at(e, s, len, i)) {
                out->row = r;
                out->col = i;
                return 1;
            }
        }
    }
    return 0;
}

static void search_hint(struct editor *e)
{
    const struct doc *d = doc(e);
    int total = 0, idx = 0;
    for(int r = 0; e->pat.len > 0 && r < buffer_nlines(d->buf); r++) {
        int len;
        const char *s = buffer_line(d->buf, r, &len);
        for(int i = 0; i + e->pat.len <= len; i++) {
            struct pos p = {r, i};
            if(match_at(e, s, len, i)) {
                total++;
                idx += !lt(d->cur, p);
            }
        }
    }
    if(total > 0)
        snprintf(e->hint, sizeof(e->hint), "%d/%d   ↑/↓ previous/next   Enter stay here   Esc cancel", idx, total);
    else
        snprintf(e->hint, sizeof(e->hint), "%sEsc cancel", e->pat.len > 0 ? "no match   " : "");
}

static void search_cb(struct editor *e, struct key k, void *ctx)
{
    struct doc *d = doc(e);
    struct pos from = *(struct pos *)ctx, p;
    if(k.code == KEY_DOWN || k.code == KEY_UP) {
        from = d->cur;
        from.col += k.code == KEY_DOWN;
    }
    if(e->pat.len == 0)
        d->cur = *(struct pos *)ctx;
    else if(find(e, from, k.code == KEY_UP ? -1 : 1, &p))
        d->cur = p;
    search_hint(e);
}

static void do_search(struct editor *e)
{
    struct doc *d = doc(e);
    struct pos origin = d->cur;
    char label[32];
    snprintf(label, sizeof(label), "Search%s%s: ", e->cfg.search_icase ? " [i]" : "", e->cfg.search_word ? " [w]" : "");
    e->pat.len = 0;
    if(!prompt(e, label, &e->pat, search_cb, &origin)) {
        d->cur = origin;
        e->pat.len = 0;
    }
    d->sel = 0;
}

struct psearch {
    struct editor *e;
    struct nlist *list;
};

static int psearch_visit(const char *path, void *ctx)
{
    struct psearch *ps = ctx;
    struct buffer *b = buffer_create();
    if(fileio_load(b, path, &ps->e->fo) == 0) {
        for(int r = 0; r < buffer_nlines(b) && ps->list->n < MAX_LIST; r++) {
            int len, i = 0, k, n;
            const char *s = buffer_line(b, r, &len);
            char label[700];
            while(i < len && !match_at(ps->e, s, len, i))
                i++;
            if(i == len)
                continue;
            for(n = 0, k = skip_blanks(s, 0, len); k < len && n < 200; k++)
                label[n++] = (unsigned char)s[k] < 32 ? ' ' : s[k];
            snprintf(label + n, sizeof(label) - n, "\037%.400s:%d", rel_path(ps->e, path), r + 1);
            nlist_add(ps->list, label, path, r + 1);
        }
    }
    buffer_destroy(b);
    return ps->list->n >= MAX_LIST;
}

static int psearch_update(struct editor *e, const char *text, void *ctx, struct nlist *list)
{
    struct psearch ps = {e, list};
    (void)ctx;
    if(text[0] != 0 && project_walk(e->proj, psearch_visit, &ps) < 0) {
        editor_msg(e, "cannot list the project files");
        return -1;
    }
    return list->n >= MAX_LIST;
}

static void do_psearch(struct editor *e)
{
    struct finder fd = {"Find in project", "open", psearch_update, 0, 1, 0, NULL, {NULL, 0, 0}};
    int pick;
    project_invalidate(e->proj);
    pick = finder(e, &fd, &e->pat);
    if(pick >= 0)
        editor_open(e, fd.list.a[pick].val, fd.list.a[pick].line);
    else
        e->pat.len = 0;
    nlist_free(&fd.list);
}

static int name_filter(struct nlist *res, char **paths, int n, const char *q)
{
    int qlen = strlen(q), slash = 0;
    char label[1200];
    while(qlen > 0 && q[qlen - 1] == '/')
        qlen--;
    for(int i = 0; i < qlen; i++)
        slash |= q[i] == '/';
    for(int pass = 0; pass < 2; pass++) {
        for(int i = 0; i < n; i++) {
            const char *name = base_name(paths[i]);
            int hit = find_icase(slash ? paths[i] : name, q, qlen), dl = name - paths[i] - 1;
            if(hit < 0 || (!slash && hit == 0) != (pass == 0))
                continue;
            if(res->n >= MAX_LIST)
                return 1;
            snprintf(label, sizeof(label), "%s\037%.*s", name, dl > 0 ? dl : 0, paths[i]);
            nlist_add(res, label, paths[i], 0);
        }
    }
    return 0;
}

struct files {
    char **rel;
    int n;
};

static int files_update(struct editor *e, const char *text, void *ctx, struct nlist *list)
{
    struct files *fs = ctx;
    (void)e;
    return name_filter(list, fs->rel, fs->n, text);
}

static void do_open_file(struct editor *e)
{
    struct files fs = {NULL, 0};
    struct fbuf t = {NULL, 0, 0};
    struct finder fd = {"Open file", "open", files_update, 0, 0, 0, &fs, {NULL, 0, 0}};
    char **files;
    int pick;
    project_invalidate(e->proj);
    files = project_files(e->proj, &fs.n);
    if(files == NULL || fs.n == 0) {
        editor_msg(e, files == NULL ? "cannot list the project files" : "no files");
        return;
    }
    fs.rel = xrealloc(NULL, fs.n * sizeof(char *));
    for(int i = 0; i < fs.n; i++)
        fs.rel[i] = (char *)rel_path(e, files[i]);
    project_sort(fs.rel, fs.n);
    pick = finder(e, &fd, &t);
    if(pick >= 0) {
        char *path = abs_path(fd.list.a[pick].val);
        editor_open(e, path, 0);
        free(path);
    }
    nlist_free(&fd.list);
    free(fs.rel);
    fbuf_free(&t);
}

int find_action(struct editor *e, int act)
{
    switch(act) {
    case ACT_SEARCH: do_search(e); return 1;
    case ACT_PSEARCH: do_psearch(e); return 1;
    case ACT_OPENFILE: do_open_file(e); return 1;
    }
    return 0;
}
