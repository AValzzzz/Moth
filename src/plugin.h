#ifndef PLUGIN_H
#define PLUGIN_H

#include "config.h"
#include "util.h"

struct fmtopts {
    const char *file;
    const struct lang *lang;
    int tab_width, use_spaces;
    int eol;
};

struct plugin {
    char *name, *dir, *languages;
    char *format;
};

struct plugins {
    struct plugin *a;
    int len, cap;
};

void plugins_load(struct plugins *ps, const char *disabled);
void plugins_free(struct plugins *ps);
const struct plugin *plugin_for(const struct plugins *ps, const char *lang);

int plugin_format(const struct plugin *p, const char *text, int len, const struct fmtopts *o,
                  struct fbuf *out, char *err, int errsize);

#endif
