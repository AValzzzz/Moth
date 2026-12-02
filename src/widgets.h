#ifndef WIDGETS_H
#define WIDGETS_H
#include "editor.h"

int prompt(struct editor *e, const char *label, struct fbuf *text,
           void (*cb)(struct editor *, struct key, void *), void *ctx);
const char *prompt_cstr(struct fbuf *text);
int confirm(struct editor *e, const char *question);

#endif
