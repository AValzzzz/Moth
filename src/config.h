#ifndef CONFIG_H
#define CONFIG_H

#include "keys.h"

enum {
    COL_TEXT, COL_CURLINE, COL_SELECTION, COL_MATCH, COL_MATCH_CUR, COL_BRACKET, COL_TRAILING,
    COL_GUTTER, COL_GUTTER_CUR, COL_TAB, COL_TAB_OFF, COL_STATUS, COL_BORDER, COL_DIM, COL_ACCENT, COL_WARNING,
    COL_TREE_SEL, COL_TREE_CUR, COL_POPUP, COL_POPUP_SEL,
    COL_KEYWORD, COL_TYPE, COL_STRING, COL_COMMENT, COL_NUMBER, COL_PREPROC, COL_FUNCTION,
    COL_UNUSED,
    NCOLORS
};

struct lang {
    char *name, *exts, *comment, *keywords, *types, *block_start, *block_end;
    int tab_width, use_spaces, brace_style;
    int string_double, string_single, preproc;
    int format_on_save;
    int builtin_format;
    int case_indent;
    int nested_comments, multiline_strings;
    int char_literals;
    int capital_types;
    char *raw_start, *raw_end;
    char *define;
    char *on_save;
};

struct config {
    int tab_width, use_spaces, auto_indent, scroll_margin, show_line_numbers, osc52, highlight;
    int undo_limit, search_icase, search_word;
    int default_eol, mixed, trim, final_newline, backup, binary_readonly;
    int tree_width, show_hidden;
    int current_line, match_brackets, show_trailing, icons, help_bar;
    char *status_left, *status_right;
    int format_on_save;
    int diagnostics;
    char *ignore;
    char *disabled;
    char *unused_ignore;
    char *on_save;
    char *colors[NCOLORS];
    struct lang *langs;
    int nlangs, cap;
    struct keymap keys;
    int nerr;
    char err[200];
};

void config_init(struct config *c);
void config_free(struct config *c);
void config_load_file(struct config *c, const char *path);
int config_user_path(char *buf, int size);
int config_ensure(const char *path);
int kv_split(char *line, char **k, char **v);

const struct lang *config_lang(const struct config *c, const char *path);
int config_tab_width(const struct config *c, const struct lang *l);
int config_use_spaces(const struct config *c, const struct lang *l);
int config_on_save(const struct config *c, const struct lang *l, const char *action);

#endif
