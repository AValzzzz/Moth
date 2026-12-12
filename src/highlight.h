#ifndef HIGHLIGHT_H
#define HIGHLIGHT_H
#include "config.h"

enum { HL_NONE, HL_KEYWORD, HL_TYPE, HL_STRING, HL_COMMENT, HL_NUMBER, HL_PREPROC, HL_FUNCTION };

enum { IN_STRING = -1, IN_RAW = -2 };

int lex_skip(const struct lang *l, const char *s, int len, int i, int *in, int *role);
int word_end(const struct lang *l, const char *s, int len, int i);

int hl_line(const struct lang *l, const char *s, int len, int state, unsigned char *roles);
#endif
