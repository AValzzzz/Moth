#ifndef TERM_H
#define TERM_H
#include "util.h"

enum { MOD_SHIFT = 1, MOD_ALT = 2, MOD_CTRL = 4 };
enum {
    KEY_NONE = 0x110000, KEY_ESC, KEY_ENTER, KEY_TAB, KEY_BACKSPACE,
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_END,
    KEY_PGUP, KEY_PGDN, KEY_DELETE, KEY_INSERT, KEY_PASTE, KEY_MOUSE
};

struct key {
    int code;
    int mods;
};

struct mouse {
    int x, y, btn, down, drag;
};

int term_enable_raw(void);
void term_disable_raw(void);
int term_size(int *rows, int *cols);
struct key term_read_key(struct fbuf *paste);
struct mouse term_mouse(void);
void term_flush(struct fbuf *f);
void term_hide_cursor(struct fbuf *f);
void term_show_cursor(struct fbuf *f);
void term_clear_line(struct fbuf *f);
void term_move(struct fbuf *f, int row, int col);
void term_sgr(struct fbuf *f, const char *params);
void term_copy(struct fbuf *f, const char *s, int n);
#endif
