#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "buffer.h"
#include "plugin.h"
#include "proc.h"

static void plugin_free(struct plugin *p)
{
    free(p->name);
    free(p->dir);
    free(p->languages);
    free(p->format);
    memset(p, 0, sizeof(struct plugin));
}

void plugins_free(struct plugins *ps)
{
    for(int i = 0; i < ps->len; i++)
        plugin_free(&ps->a[i]);
    free(ps->a);
    memset(ps, 0, sizeof(struct plugins));
}

static void set_str(char **dst, char *s)
{
    free(*dst);
    *dst = s;
}

static int manifest(struct plugin *p)
{
    struct fbuf b = {NULL, 0, 0};
    char *file = path_join(p->dir, "plugin.conf"), line[512], *k, *v;
    int r = read_file(file, &b);
    for(int i = 0, j; r == 0 && i < b.len; i = j + 1) {
        j = line_end(b.data, i, b.len);
        if(j - i >= (int)sizeof(line))
            continue;
        memcpy(line, b.data + i, j - i);
        line[j - i] = 0;
        if(kv_split(line, &k, &v) <= 0)
            continue;
        if(strcmp(k, "name") == 0 && *v != 0)
            set_str(&p->name, str_dup(v));
        else if(strcmp(k, "languages") == 0)
            set_str(&p->languages, str_dup(v));
        else if(strcmp(k, "format") == 0 && *v != 0)
            set_str(&p->format, starts_with(v, "./") ? path_join(p->dir, v + 2) : str_dup(v));
    }
    free(file);
    free(b.data);
    return r == 0 && p->format != NULL ? 0 : -1;
}

static void add(struct plugins *ps, const struct plugin *p)
{
    int i = ps->len;
    ps->a = grow(ps->a, &ps->cap, ps->len + 1, sizeof(struct plugin));
    while(i > 0 && strcmp(ps->a[i - 1].name, p->name) > 0)
        i--;
    memmove(ps->a + i + 1, ps->a + i, (ps->len - i) * sizeof(struct plugin));
    ps->a[i] = *p;
    ps->len++;
}

void plugins_load(struct plugins *ps, const char *disabled)
{
    char root[4096];
    const char *name;
    char *a[] = {"find", "-L", root, "-mindepth", "1", "-maxdepth", "1", "-type", "d", "-printf", "%f\\0", NULL};
    struct fbuf out = {NULL, 0, 0};
    int i = 0, st;
    plugins_free(ps);
    if(xdg_path(root, sizeof(root), "XDG_DATA_HOME", ".local/share", "oki/plugins") < 0
       || !fs_test("-d", root) || (st = proc_run(a, NULL, &out)) < 0 || st == 127)
        out.len = 0;
    while((name = next_rec(out.data, out.len, &i)) != NULL) {
        struct plugin p = {str_dup(name), path_join(root, name), NULL, NULL};
        if(name[0] == 0 || in_list(disabled, name, strlen(name)) || manifest(&p) < 0
           || in_list(disabled, p.name, strlen(p.name)))
            plugin_free(&p);
        else
            add(ps, &p);
    }
    free(out.data);
}

const struct plugin *plugin_for(const struct plugins *ps, const char *lang)
{
    int n = strlen(lang);
    for(int i = 0; i < ps->len; i++) {
        if(ps->a[i].format != NULL && in_list(ps->a[i].languages, lang, n))
            return &ps->a[i];
    }
    return NULL;
}

int plugin_format(const struct plugin *p, const char *text, int len, const struct fmtopts *o,
                  struct fbuf *out, char *err, int errsize)
{
    static const char *braces[] = {"", "allman", "kr"};
    char in[600], num[16];
    char *a[] = {p->format, NULL};
    struct fbuf b = {NULL, 0, 0};
    int st, fd = -1, w = -1;
    if(proc_tmp_path("in", in, sizeof(in)) == 0 && (fd = open(in, O_WRONLY | O_CREAT | O_TRUNC, 0600)) >= 0) {
        w = write_all(fd, text, len);
        if(close(fd) < 0)
            w = -1;
    }
    if(w < 0) {
        snprintf(err, errsize, "plugin %s: cannot write the temporary file", p->name);
        return -1;
    }
    snprintf(num, sizeof(num), "%d", o->tab_width);
    setenv("OKI_FILE", o->file != NULL ? o->file : "", 1);
    setenv("OKI_LANG", o->lang != NULL ? o->lang->name : "", 1);
    setenv("OKI_TAB_WIDTH", num, 1);
    setenv("OKI_USE_SPACES", o->use_spaces ? "1" : "0", 1);
    setenv("OKI_BRACE_STYLE", o->lang != NULL ? braces[o->lang->brace_style + 1] : "", 1);
    setenv("OKI_EOL", o->eol == EOL_CRLF ? "crlf" : "lf", 1);
    st = proc_run(a, in, &b);
    if(st == 127)
        snprintf(err, errsize, "plugin %s: cannot run %s", p->name, p->format);
    else if(st < 0)
        snprintf(err, errsize, "plugin %s: system error", p->name);
    else if(st != 0)
        snprintf(err, errsize, "plugin %s failed (status %d)", p->name, st);
    else if(b.len == 0 && len > 0)
        snprintf(err, errsize, "plugin %s returned nothing", p->name);
    if(st != 0 || (b.len == 0 && len > 0)) {
        free(b.data);
        return st == 127 ? -2 : -1;
    }
    free(out->data);
    *out = b;
    return 0;
}
