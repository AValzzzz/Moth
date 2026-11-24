#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "project.h"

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
    free(p->root);
    free(p);
}
