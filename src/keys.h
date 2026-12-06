#ifndef KEYS_H
#define KEYS_H

#include "term.h"

enum action {
    ACT_NONE, ACT_SAVE, ACT_SAVE_AS, ACT_QUIT, ACT_SEARCH, ACT_PSEARCH,
    ACT_UNDO, ACT_REDO, ACT_COPY, ACT_CUT, ACT_PASTE, ACT_SELALL, ACT_DELLINE, ACT_DUPLINE,
    ACT_LINEUP, ACT_LINEDOWN, ACT_TREE, ACT_OPENPROJ, ACT_OPENFILE, ACT_NEXTBUF, ACT_PREVBUF,
    ACT_FORMAT, ACT_CLOSE, ACT_NEWFILE, ACT_PALETTE, ACT_HELPBAR,
    ACT_BUF1, ACT_BUF2, ACT_BUF3, ACT_BUF4, ACT_BUF5, ACT_BUF6, ACT_BUF7, ACT_BUF8, ACT_BUF9, NACT
};

struct binding {
    int code, mods, act;
};

struct keymap {
    struct binding *a;
    int len, cap;
};

int key_parse(const char *s, struct key *k);
int action_from_name(const char *name);
const char *action_label(int act);

void keys_bind(struct keymap *m, int code, int mods, int act);
void keys_unbind(struct keymap *m, int act);
int keys_text(const struct keymap *m, int act, char *out, int size);
int keys_lookup(const struct keymap *m, int code, int mods);
void keys_free(struct keymap *m);

#endif
