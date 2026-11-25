#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "project.h"

enum { MAX_FILE_SIZE = 1048576 };

static int ignored(const struct project *p, const char *name)
{
    const char *t = p->ignore;
    int len = strlen(name);
    if(name[0] == '.' && !p->show_hidden)
        return 1;
    while(t != NULL && *t != 0) {
        int n = 0;
        while(*t == ' ')
            t++;
        while(t[n] != 0 && t[n] != ' ')
            n++;
        if(t[0] == '*' && n > 1 && len >= n - 1 && same(t + 1, name + len - n + 1, n - 1))
            return 1;
        if(t[0] != '*' && n > 0 && n == len && same(t, name, n))
            return 1;
        t += n;
    }
    return 0;
}

static int ignored_path(const struct project *p, const char *rel)
{
    char name[256];
    int n = 0;
    for(const char *s = rel; ; s++) {
        if(*s != '/' && *s != 0) {
            if(n < 255)
                name[n++] = *s;
            continue;
        }
        name[n] = 0;
        if(ignored(p, name))
            return 1;
        if(*s == 0)
            return 0;
        n = 0;
    }
}

static struct node *node_new(char *path, int is_dir)
{
    struct node *n = xcalloc(1, sizeof(struct node));
    n->path = path;
    n->name = base_name(path);
    n->is_dir = is_dir;
    return n;
}

static void node_free(struct node *n)
{
    for(int i = 0; i < n->nchildren; i++)
        node_free(n->children[i]);
    free(n->children);
    free(n->path);
    free(n);
}

static void add_child(struct node *n, struct node *c)
{
    int i = n->nchildren;
    n->children = grow(n->children, &n->cap, n->nchildren + 1, sizeof(struct node *));
    while(i > 0) {
        const struct node *prev = n->children[i - 1];
        if(prev->is_dir == c->is_dir ? strcmp(prev->name, c->name) <= 0 : prev->is_dir)
            break;
        i--;
    }
    memmove(n->children + i + 1, n->children + i, (n->nchildren - i) * sizeof(struct node *));
    n->children[i] = c;
    n->nchildren++;
}

int node_load(const struct project *p, struct node *n)
{
    char *a[] = {"find", n->path, "-mindepth", "1", "-maxdepth", "1", "-printf", "%y %f\\0", NULL};
    struct fbuf out = {NULL, 0, 0};
    int st = proc_run(a, NULL, &out), i = 0, ok = st >= 0 && st != 127;
    const char *rec;
    if(ok) {
        for(int k = 0; k < n->nchildren; k++)
            node_free(n->children[k]);
        n->nchildren = 0;
        n->loaded = 1;
        while((rec = next_rec(out.data, out.len, &i)) != NULL) {
            if(strlen(rec) >= 3 && !ignored(p, rec + 2))
                add_child(n, node_new(path_join(n->path, rec + 2), rec[0] == 'd'));
        }
    }
    free(out.data);
    return ok ? 0 : -1;
}

void project_invalidate(struct project *p)
{
    fbuf_free(&p->blob);
    free(p->files);
    free(p->sizes);
    p->files = NULL;
    p->sizes = NULL;
    p->nfiles = 0;
}

char **project_files(struct project *p, int *n)
{
    if(p->files == NULL) {
        char *a[] = {"find", p->root, "-type", "f", "-printf", "%s %p\\0", NULL}, *end;
        const char *rec;
        int st = proc_run(a, NULL, &p->blob), i = 0, fcap = 0, scap = 0;
        if(st < 0 || st == 127) {
            project_invalidate(p);
            return NULL;
        }
        p->files = grow(NULL, &fcap, 1, sizeof(char *));
        while((rec = next_rec(p->blob.data, p->blob.len, &i)) != NULL) {
            long size = strtol(rec, &end, 10);
            if(*end != ' ' || ignored_path(p, end + 1 + strlen(p->root) + 1))
                continue;
            p->files = grow(p->files, &fcap, p->nfiles + 1, sizeof(char *));
            p->sizes = grow(p->sizes, &scap, p->nfiles + 1, sizeof(long));
            p->sizes[p->nfiles] = size;
            p->files[p->nfiles++] = end + 1;
        }
    }
    *n = p->nfiles;
    return p->files;
}

int project_walk(struct project *p, int (*visit)(const char *path, void *ctx), void *ctx)
{
    int n;
    char **files = project_files(p, &n);
    if(files == NULL)
        return -1;
    for(int i = 0; i < n; i++) {
        if(p->sizes[i] <= MAX_FILE_SIZE && visit(files[i], ctx))
            break;
    }
    return 0;
}

static int depth(const char *s)
{
    int d = 0;
    for(; *s != 0; s++)
        d += *s == '/';
    return d;
}

static int by_depth(const void *a, const void *b)
{
    const char *x = *(char *const *)a, *y = *(char *const *)b;
    return depth(x) != depth(y) ? depth(x) - depth(y) : strcmp(x, y);
}

void project_sort(char **paths, int n) { qsort(paths, n, sizeof(char *), by_depth); }

void dirlist_free(struct dirlist *d)
{
    free(d->base);
    free(d->buf);
    free(d->paths);
    memset(d, 0, sizeof(struct dirlist));
}

int dirlist_has(const struct dirlist *d, const char *base, int blen)
{
    return d->base != NULL && (int)strlen(d->base) == blen && same(d->base, base, blen);
}

int dirlist_load(struct dirlist *d, const char *base, int blen)
{
    char *a[] = {"find", NULL, "-mindepth", "1", "-type", "d", "-printf", "%P\\0", NULL};
    struct fbuf out = {NULL, 0, 0}, buf = {NULL, 0, 0};
    const char *rec;
    int st, self, i = 0, cap = 0;
    dirlist_free(d);
    d->base = str_ndup(base, blen);
    a[1] = blen == 0 ? str_dup(".") : has_char("-!(),", base[0]) ? path_join(".", d->base) : str_dup(d->base);
    st = proc_run(a, NULL, &out);
    self = blen > 0 && fs_test("-d", a[1]);
    free(a[1]);
    if(st < 0 || st == 127) {
        free(out.data);
        dirlist_free(d);
        return -1;
    }
    if(self)
        fbuf_put(&buf, d->base, blen + 1);
    while((rec = next_rec(out.data, out.len, &i)) != NULL) {
        fbuf_put(&buf, d->base, blen);
        fbuf_put(&buf, rec, strlen(rec) + 1);
    }
    free(out.data);
    d->buf = buf.data;
    for(i = 0; i < buf.len; i += strlen(buf.data + i) + 1) {
        d->paths = grow(d->paths, &cap, d->n + 1, sizeof(char *));
        d->paths[d->n++] = buf.data + i;
    }
    project_sort(d->paths + self, d->n - self);
    return 0;
}

struct project *project_open(const char *dir)
{
    char cwd[4096];
    struct project *p;
    if(chdir(dir) < 0 || getcwd(cwd, sizeof(cwd)) == NULL)
        return NULL;
    p = xcalloc(1, sizeof(struct project));
    p->root = str_dup(cwd);
    p->tree = node_new(str_dup(cwd), 1);
    return p;
}

void project_close(struct project *p)
{
    node_free(p->tree);
    project_invalidate(p);
    free(p->root);
    free(p);
}
