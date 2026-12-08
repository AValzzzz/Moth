#ifndef DRAW_H
#define DRAW_H
#include "editor.h"

int text_width(const char *s, int len);
int put_fit(struct fbuf *f, const char *s, int len, int width);
int put_ell(struct fbuf *f, const char *s, int len, int width);
void put_spaces(struct fbuf *f, int n);
void put_hline(struct fbuf *f, int n);
void put_style(const struct editor *e, struct fbuf *f, int a, int b, int c);

enum icon_kind { ICON_FILE, ICON_DIR, ICON_DIR_OPEN };
int icon_width(const struct editor *e);
int put_icon(const struct editor *e, struct fbuf *f, enum icon_kind kind, const char *path, int a, int b);
#endif
