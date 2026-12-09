#ifndef FORMAT_H
#define FORMAT_H

#include "config.h"
#include "util.h"

struct fmtopts {
    const struct lang *lang;
    int tab_width, use_spaces;
};

int format_text(const char *text, int len, const struct fmtopts *o, struct fbuf *out);

#endif
