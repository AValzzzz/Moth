#ifndef TERM_H
#define TERM_H
#include "util.h"

int term_enable_raw(void);
void term_disable_raw(void);
int term_size(int *rows, int *cols);
#endif
