#ifndef FORMAT_H
#define FORMAT_H

#include "config.h"
#include "util.h"
#include "plugin.h"

int format_text(const struct plugins *ps, const char *text, int len, const struct fmtopts *o,
                struct fbuf *out, char *err, int errsize);

#endif
