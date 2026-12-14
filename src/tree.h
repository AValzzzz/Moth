#ifndef TREE_H
#define TREE_H
#include "editor.h"

void tree_init(struct editor *e);
void tree_reload(struct editor *e);
void tree_key(struct editor *e, struct key k);
void tree_draw(struct editor *e, struct fbuf *f, int r, int width);
void tree_click(struct editor *e, int r);
void tree_new_file(struct editor *e, int r);
void tree_wheel(struct editor *e, int dir);
#endif
