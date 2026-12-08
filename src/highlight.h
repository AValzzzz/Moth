#ifndef HIGHLIGHT_H
#define HIGHLIGHT_H
#include "config.h"

enum { HL_NONE, HL_KEYWORD, HL_TYPE, HL_STRING, HL_COMMENT, HL_NUMBER, HL_PREPROC, HL_FUNCTION };

int lex_skip(const struct lang *l, const char *s, int len, int i, int *comment, int *role);

int hl_line(const struct lang *l, const char *s, int len, int state, unsigned char *roles);
#endif
