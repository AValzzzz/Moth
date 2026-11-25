#ifndef TERM_H
#define TERM_H
#include "util.h"

int term_enable_raw(void);
void term_disable_raw(void);
int term_size(int *rows, int *cols);
void term_flush(struct fbuf *f);
void term_hide_cursor(struct fbuf *f);
void term_show_cursor(struct fbuf *f);
void term_clear_line(struct fbuf *f);
void term_move(struct fbuf *f, int row, int col);
void term_sgr(struct fbuf *f, const char *params);
void term_copy(struct fbuf *f, const char *s, int n);
#endif
