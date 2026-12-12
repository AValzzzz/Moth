#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "config.h"
#include "proc.h"

static const char default_config[] =
    "# oki configuration. Lines are \"key = value\"; \"#\" starts a comment (not inside \"quotes\").\n"
    "# Settings are read in this order: built-in defaults, this file, <project>/.oki/config.\n"
    "# A bad line is reported in the message bar and skipped, it never stops the editor.\n"
    "# They are read when oki starts and when a project is opened.\n"
    "\n"
    "# Indentation\n"
    "tab_width = 4                 # width of a tab on screen and of one indent level (1-16)\n"
    "use_spaces = true             # true: indent with spaces, false: with tab characters\n"
    "auto_indent = true            # Enter keeps the indentation of the current line\n"
    "\n"
    "# Editing and display\n"
    "scroll_margin = 3             # lines kept visible above and below the cursor (0-20)\n"
    "show_line_numbers = true\n"
    "highlight_current_line = true\n"
    "match_brackets = true         # show the bracket that matches the one at the cursor\n"
    "show_trailing = true          # mark the blanks at the end of the lines (not on the line being edited)\n"
    "system_clipboard = true       # copy and cut also set the system clipboard (OSC 52, needs terminal support)\n"
    "syntax_highlighting = true    # colors from [colors] and the language sections\n"
    "underline_unused = true       # underline unused imports and unused static/private names (C, Java, OCaml)\n"
    "unused_ignore = main          # names never reported as unused, separated by spaces\n"
    "undo_limit = 10000            # undo steps kept per buffer\n"
    "\n"
    "# Interface\n"
    "icons = true                  # file icons: the terminal must use a Nerd Font (https://www.nerdfonts.com)\n"
    "show_help_bar = false         # two lines of shortcuts at the bottom (hidden when the window is very small)\n"
    "# status bar items: file language indent eol position lines unused help\n"
    "# in a narrow window the first items of status_right disappear first\n"
    "status_left = file\n"
    "status_right = help unused language indent eol position\n"
    "\n"
    "# Search defaults\n"
    "search_ignore_case = true\n"
    "search_whole_word = false\n"
    "\n"
    "# Files\n"
    "default_eol = lf                     # line ending of new files: lf | crlf\n"
    "line_endings_mixed = keep-majority   # file with both: keep-majority | to-lf | to-crlf\n"
    "trim_trailing_whitespace = false     # on save\n"
    "final_newline = false                # on save: make sure the file ends with a newline\n"
    "backup_on_save = false               # keep the previous version as file~\n"
    "binary_readonly = true               # a file with a 0 byte opens read-only\n"
    "\n"
    "# Formatting and plugins\n"
    "format_on_save = false               # format the file with the formatter of its language when saving\n"
    "on_save =                            # code actions when saving: add_imports organize_imports format\n"
    "disabled_plugins =                   # names of installed plugins to ignore, separated by spaces\n"
    "\n"
    "# Project tree and search\n"
    "tree_width = 28                      # 8-80\n"
    "show_hidden = false                  # show names starting with a dot\n"
    "ignore = .git node_modules build *.o # names to skip; \"*x\" = names ending with x\n"
    "\n"
    "[colors]\n"
    "# SGR parameters (digits, ; and :). 7 = reverse, 2 = dim, 1 = bold, 43;30 = black on yellow, 38;5;208 = orange\n"
    "# 38;2;R;G;B = text color, 48;2;R;G;B = background. Colors are drawn over each other: a color without a\n"
    "# background keeps the one below it (the text area has none: it shows the terminal's own background).\n"
    "# text area\n"
    "text = 38;2;171;178;191\n"
    "current_line = 48;2;44;49;60\n"
    "selection = 48;2;64;72;89\n"
    "match = 48;2;50;64;89\n"
    "match_current = 1;38;2;255;255;255;48;2;66;85;123\n"
    "bracket = 1;48;2;81;90;107\n"
    "trailing = 38;2;194;64;56\n"
    "gutter = 38;2;92;99;112\n"
    "gutter_current = 38;2;171;178;191\n"
    "# bars, tree and popups\n"
    "tab_active = 1;38;2;220;220;220;48;2;50;56;66\n"
    "tab_inactive = 38;2;157;165;180;48;2;33;37;43\n"
    "status = 38;2;157;165;180;48;2;33;37;43\n"
    "border = 38;2;73;81;98\n"
    "dim = 38;2;127;132;142         # hints and details\n"
    "accent = 38;2;97;175;239       # titles, keys, folders, matched letters\n"
    "warning = 38;2;229;192;123     # questions, unsaved files, unused names\n"
    "tree_selected = 48;2;50;56;66\n"
    "tree_current = 1;38;2;97;175;239\n"
    "popup = 38;2;171;178;191;48;2;33;37;43\n"
    "popup_selected = 48;2;50;56;66\n"
    "# syntax highlighting\n"
    "keyword = 38;2;213;95;222\n"
    "type = 38;2;229;192;123\n"
    "string = 38;2;137;202;120\n"
    "comment = 38;2;127;132;142\n"
    "number = 38;2;209;154;102\n"
    "preproc = 38;2;213;95;222\n"
    "function = 38;2;97;175;239\n"
    "# unused names: 4:3 = curly underline (4 = plain underline, 2 = dim, if the terminal has no curly one)\n"
    "unused = 4:3\n"
    "\n"
    "# One section per language. Unset values use the global ones above.\n"
    "# extensions: file extensions of the language, separated by spaces.\n"
    "# brace_style: allman ({ on its own line) | kr ({ at the end of the line)\n"
    "# comment: line comment token. block_start, block_end: block comment tokens.\n"
    "# keywords, types: words separated by spaces. string_double, string_single: \"...\" and '...' are strings.\n"
    "# preproc: a line starting with # is a directive (C).\n"
    "# char_literals: 'a' is a character but not 'a alone, names can contain a quote. raw_start, raw_end: strings\n"
    "# without escapes. multiline_strings, nested_comments: what they say. capital_types: capitalized names are types.\n"
    "# define: words before the name of a new function.\n"
    "# format_on_save: overrides the global one. builtin_format: when no plugin formats this language, use the\n"
    "# built-in re-indenter (indentation, trailing blanks, final newline). case_indent: indent case labels.\n"
    "[language.c]\n"
    "extensions = c h\n"
    "tab_width = 4\n"
    "brace_style = allman\n"
    "comment = //\n"
    "block_start = /*\n"
    "block_end = */\n"
    "string_double = true\n"
    "string_single = true\n"
    "preproc = true\n"
    "builtin_format = true\n"
    "on_save = add_imports organize_imports format\n"
    "keywords = auto break case const continue default do else enum extern for goto if inline register restrict return sizeof static struct switch typedef union volatile while NULL true false\n"
    "types = char double float int long short signed unsigned void size_t ssize_t FILE bool\n"
    "\n"
    "[language.java]\n"
    "extensions = java\n"
    "tab_width = 4\n"
    "brace_style = kr\n"
    "comment = //\n"
    "block_start = /*\n"
    "block_end = */\n"
    "string_double = true\n"
    "string_single = true\n"
    "builtin_format = true\n"
    "case_indent = true\n"
    "on_save = add_imports organize_imports format\n"
    "keywords = abstract assert break case catch class const continue default do else enum extends final finally for goto if implements import instanceof interface native new package private protected public return static strictfp super switch synchronized this throw throws transient try volatile while var record true false null\n"
    "types = boolean byte char double float int long short void String Object Integer Long Double Boolean Character\n"
    "\n"
    "# formatted by a plugin that runs ocamlformat (see the README)\n"
    "[language.ocaml]\n"
    "extensions = ml mli\n"
    "tab_width = 2\n"
    "use_spaces = true\n"
    "block_start = (*\n"
    "block_end = *)\n"
    "nested_comments = true\n"
    "string_double = true\n"
    "multiline_strings = true\n"
    "raw_start = {|\n"
    "raw_end = |}\n"
    "char_literals = true\n"
    "capital_types = true\n"
    "define = let rec and method\n"
    "on_save = format\n"
    "keywords = and as assert asr begin class constraint do done downto else end exception external false for fun function functor if in include inherit initializer land lazy let lor lsl lsr lxor match method mod module mutable new nonrec object of open or private rec sig struct then to true try type val virtual when while with\n"
    "types = int float bool char string bytes unit list array option result exn int32 int64 nativeint\n"
    "\n"
    "[language.python]\n"
    "extensions = py\n"
    "tab_width = 4\n"
    "use_spaces = true\n"
    "comment = \"#\"\n"
    "string_double = true\n"
    "string_single = true\n"
    "keywords = False None True and as assert async await break class continue def del elif else except finally for from global if import in is lambda nonlocal not or pass raise return try while with yield\n"
    "types = int str float bool list dict set tuple bytes object\n"
    "\n"
    "[language.go]\n"
    "extensions = go\n"
    "use_spaces = false            # gofmt uses tabs\n"
    "brace_style = kr\n"
    "comment = //\n"
    "block_start = /*\n"
    "block_end = */\n"
    "string_double = true\n"
    "string_single = true\n"
    "keywords = break case chan const continue default defer else fallthrough for func go goto if import interface map package range return select struct switch type var true false nil\n"
    "types = bool byte error float32 float64 int int8 int16 int32 int64 rune string uint uint8 uint16 uint32 uint64 uintptr any\n"
    "\n"
    "[keys]\n"
    "# action = key, key...   Keys are modifiers (ctrl, alt, shift) joined with +, then a key name\n"
    "# (enter esc tab backspace delete insert home end pgup pgdn up down left right space comma plus)\n"
    "# or one character, e.g. alt+f, alt+up, ctrl+s. An empty value removes the binding.\n"
    "# Ctrl+Shift+letter needs a terminal with the kitty keyboard protocol (Alacritty, kitty, WezTerm, foot...);\n"
    "# the others send it as Ctrl+letter. Every action is also in the command palette.\n"
    "command_palette = ctrl+p       # every action with its key, type to filter\n"
    "save = ctrl+s\n"
    "save_as = ctrl+shift+s         # rename the file\n"
    "quit = ctrl+q\n"
    "search = ctrl+f\n"
    "search_project = alt+f\n"
    "undo = ctrl+z\n"
    "redo = ctrl+shift+z\n"
    "copy = ctrl+c\n"
    "cut = ctrl+x                   # the selection, or the whole line\n"
    "paste = ctrl+v\n"
    "select_all = ctrl+a\n"
    "delete_line =\n"
    "duplicate_line = ctrl+d\n"
    "move_line_up = alt+up\n"
    "move_line_down = alt+down\n"
    "toggle_tree = ctrl+shift+e\n"
    "open_file = ctrl+e\n"
    "open_project = ctrl+r\n"
    "next_buffer =\n"
    "prev_buffer =\n"
    "toggle_help_bar =\n"
    "format =\n"
    "close_buffer = ctrl+w\n"
    "new_file = ctrl+t\n"
    "buffer_1 = alt+&\n"
    "buffer_2 = alt+é\n"
    "buffer_3 = alt+\"\n"
    "buffer_4 = alt+'\n"
    "buffer_5 = alt+(\n"
    "buffer_6 = alt+-\n"
    "buffer_7 = alt+è\n"
    "buffer_8 = alt+_\n"
    "buffer_9 = alt+ç\n";

enum { T_INT, T_BOOL, T_STR, T_CHOICE, T_LIST, T_COLOR };

static const char status_items[] = "file language indent eol position lines unused help";
enum { SEC_GLOBAL, SEC_KEYS, SEC_COLORS, SEC_LANG, SEC_UNKNOWN };

struct opt {
    const char *name;
    int type;
    void *ptr;
    int min, max;
    const char *choices;
};

static const char *color_names[NCOLORS] = {"text", "current_line", "selection", "match", "match_current", "bracket",
    "trailing", "gutter", "gutter_current", "tab_active", "tab_inactive", "status", "border", "dim", "accent",
    "warning", "tree_selected", "tree_current", "popup", "popup_selected", "keyword", "type", "string", "comment",
    "number", "preproc", "function", "unused"};

static void fail(struct config *c, const char *src, int line, const char *what, const char *name)
{
    if(c->nerr++ == 0)
        snprintf(c->err, sizeof(c->err), "%s %s (line %d of %s)", what, name, line, src);
}

static char *trim(char *s)
{
    int n;
    while(is_blank(*s))
        s++;
    n = strlen(s);
    while(n > 0 && (is_blank(s[n - 1]) || s[n - 1] == '\r'))
        n--;
    s[n] = 0;
    return s;
}

int kv_split(char *line, char **k, char **v)
{
    int q = 0, n;
    char *eq;
    for(char *p = line; *p != 0; p++) {
        if(*p == '"')
            q ^= 1;
        else if(*p == '#' && !q)
            *p = 0;
    }
    *k = trim(line);
    for(eq = *k; *eq != 0 && *eq != '='; eq++)
        ;
    if(**k == 0 || *eq == 0)
        return **k == 0 ? 0 : -1;
    *eq = 0;
    *k = trim(*k);
    *v = trim(eq + 1);
    n = strlen(*v);
    if(n >= 2 && (*v)[0] == '"' && (*v)[n - 1] == '"') {
        (*v)[n - 1] = 0;
        (*v)++;
    }
    return 1;
}

static int set_value(const struct opt *o, const char *v)
{
    char *end;
    long n;
    int idx = 0, len;
    switch(o->type) {
    case T_INT:
        n = strtol(v, &end, 10);
        if(end == v || *end != 0 || n < o->min || n > o->max)
            return -2;
        *(int *)o->ptr = n;
        return 0;
    case T_BOOL:
        if(!in_list("true yes on false no off", v, strlen(v)))
            return -2;
        *(int *)o->ptr = in_list("true yes on", v, strlen(v));
        return 0;
    case T_CHOICE:
        for(const char *ch = o->choices; *ch != 0; idx++) {
            for(len = 0; ch[len] != 0 && ch[len] != '|'; len++)
                ;
            if((int)strlen(v) == len && same(v, ch, len)) {
                *(int *)o->ptr = idx;
                return 0;
            }
            ch += ch[len] == '|' ? len + 1 : len;
        }
        return -2;
    case T_LIST:
        for(int i = skip_blanks(v, 0, strlen(v)); v[i] != 0; i = skip_blanks(v, i + len, strlen(v))) {
            for(len = 0; v[i + len] != 0 && !is_blank(v[i + len]); len++)
                ;
            if(!in_list(o->choices, v + i, len))
                return -2;
        }
        break;
    case T_COLOR:
        for(int i = 0; v[i] != 0; i++) {
            if(!(v[i] >= '0' && v[i] <= '9') && v[i] != ';' && v[i] != ':')
                return -2;
        }
        if(*v == 0)
            return -2;
    }
    free(*(char **)o->ptr);
    *(char **)o->ptr = str_dup(v);
    return 0;
}

static int set_opt(const struct opt *t, const char *k, const char *v)
{
    for(; t->name != NULL; t++) {
        if(strcmp(t->name, k) == 0)
            return set_value(t, v);
    }
    return -1;
}

static int set_global(struct config *c, const char *k, const char *v)
{
    const struct opt t[] = {
        {"tab_width", T_INT, &c->tab_width, 1, 16, NULL},
        {"use_spaces", T_BOOL, &c->use_spaces, 0, 0, NULL},
        {"auto_indent", T_BOOL, &c->auto_indent, 0, 0, NULL},
        {"scroll_margin", T_INT, &c->scroll_margin, 0, 20, NULL},
        {"show_line_numbers", T_BOOL, &c->show_line_numbers, 0, 0, NULL},
        {"system_clipboard", T_BOOL, &c->osc52, 0, 0, NULL},
        {"highlight_current_line", T_BOOL, &c->current_line, 0, 0, NULL},
        {"match_brackets", T_BOOL, &c->match_brackets, 0, 0, NULL},
        {"show_trailing", T_BOOL, &c->show_trailing, 0, 0, NULL},
        {"icons", T_BOOL, &c->icons, 0, 0, NULL},
        {"show_help_bar", T_BOOL, &c->help_bar, 0, 0, NULL},
        {"status_left", T_LIST, &c->status_left, 0, 0, status_items},
        {"status_right", T_LIST, &c->status_right, 0, 0, status_items},
        {"undo_limit", T_INT, &c->undo_limit, 1, 1000000, NULL},
        {"syntax_highlighting", T_BOOL, &c->highlight, 0, 0, NULL},
        {"underline_unused", T_BOOL, &c->diagnostics, 0, 0, NULL},
        {"unused_ignore", T_STR, &c->unused_ignore, 0, 0, NULL},
        {"search_ignore_case", T_BOOL, &c->search_icase, 0, 0, NULL},
        {"search_whole_word", T_BOOL, &c->search_word, 0, 0, NULL},
        {"default_eol", T_CHOICE, &c->default_eol, 0, 0, "lf|crlf"},
        {"line_endings_mixed", T_CHOICE, &c->mixed, 0, 0, "keep-majority|to-lf|to-crlf"},
        {"trim_trailing_whitespace", T_BOOL, &c->trim, 0, 0, NULL},
        {"final_newline", T_BOOL, &c->final_newline, 0, 0, NULL},
        {"backup_on_save", T_BOOL, &c->backup, 0, 0, NULL},
        {"binary_readonly", T_BOOL, &c->binary_readonly, 0, 0, NULL},
        {"format_on_save", T_BOOL, &c->format_on_save, 0, 0, NULL},
        {"on_save", T_STR, &c->on_save, 0, 0, NULL},
        {"disabled_plugins", T_STR, &c->disabled, 0, 0, NULL},
        {"tree_width", T_INT, &c->tree_width, 8, 80, NULL},
        {"show_hidden", T_BOOL, &c->show_hidden, 0, 0, NULL},
        {"ignore", T_STR, &c->ignore, 0, 0, NULL},
        {NULL, 0, NULL, 0, 0, NULL}
    };
    return set_opt(t, k, v);
}

static int set_lang(struct lang *l, const char *k, const char *v)
{
    const struct opt t[] = {
        {"extensions", T_STR, &l->exts, 0, 0, NULL},
        {"tab_width", T_INT, &l->tab_width, 1, 16, NULL},
        {"use_spaces", T_BOOL, &l->use_spaces, 0, 0, NULL},
        {"brace_style", T_CHOICE, &l->brace_style, 0, 0, "allman|kr"},
        {"comment", T_STR, &l->comment, 0, 0, NULL},
        {"block_start", T_STR, &l->block_start, 0, 0, NULL},
        {"block_end", T_STR, &l->block_end, 0, 0, NULL},
        {"keywords", T_STR, &l->keywords, 0, 0, NULL},
        {"types", T_STR, &l->types, 0, 0, NULL},
        {"string_double", T_BOOL, &l->string_double, 0, 0, NULL},
        {"string_single", T_BOOL, &l->string_single, 0, 0, NULL},
        {"nested_comments", T_BOOL, &l->nested_comments, 0, 0, NULL},
        {"multiline_strings", T_BOOL, &l->multiline_strings, 0, 0, NULL},
        {"char_literals", T_BOOL, &l->char_literals, 0, 0, NULL},
        {"capital_types", T_BOOL, &l->capital_types, 0, 0, NULL},
        {"raw_start", T_STR, &l->raw_start, 0, 0, NULL},
        {"raw_end", T_STR, &l->raw_end, 0, 0, NULL},
        {"define", T_STR, &l->define, 0, 0, NULL},
        {"preproc", T_BOOL, &l->preproc, 0, 0, NULL},
        {"format_on_save", T_BOOL, &l->format_on_save, 0, 0, NULL},
        {"builtin_format", T_BOOL, &l->builtin_format, 0, 0, NULL},
        {"case_indent", T_BOOL, &l->case_indent, 0, 0, NULL},
        {"on_save", T_STR, &l->on_save, 0, 0, NULL},
        {NULL, 0, NULL, 0, 0, NULL}
    };
    return set_opt(t, k, v);
}

static int set_color(struct config *c, const char *k, const char *v)
{
    for(int i = 0; i < NCOLORS; i++) {
        struct opt o = {k, T_COLOR, &c->colors[i], 0, 0, NULL};
        if(strcmp(color_names[i], k) == 0)
            return set_value(&o, v);
    }
    return -1;
}

static void set_keys(struct config *c, const char *name, char *v, int line, const char *src)
{
    int act = action_from_name(name);
    if(act == ACT_NONE) {
        fail(c, src, line, "unknown action", name);
        return;
    }
    keys_unbind(&c->keys, act);
    while(*v != 0) {
        char *comma = v, sep;
        struct key k;
        while(*comma != 0 && *comma != ',')
            comma++;
        sep = *comma;
        *comma = 0;
        v = trim(v);
        if(*v != 0 && strcmp(v, "none") != 0) {
            if(key_parse(v, &k) < 0)
                fail(c, src, line, "bad key", v);
            else
                keys_bind(&c->keys, k.code, k.mods, act);
        }
        if(sep == 0)
            break;
        v = comma + 1;
    }
}

static struct lang *lang_get(struct config *c, const char *name)
{
    struct lang *l;
    for(int i = 0; i < c->nlangs; i++) {
        if(strcmp(c->langs[i].name, name) == 0)
            return &c->langs[i];
    }
    c->langs = grow(c->langs, &c->cap, c->nlangs + 1, sizeof(struct lang));
    l = &c->langs[c->nlangs++];
    memset(l, 0, sizeof(struct lang));
    l->name = str_dup(name);
    l->tab_width = l->use_spaces = l->brace_style = l->format_on_save = -1;
    return l;
}

static void config_parse(struct config *c, const char *text, int len, const char *src)
{
    char line[512], *k, *v;
    int sec = SEC_GLOBAL, no = 0, rc = 0;
    struct lang *lang = NULL;
    for(int i = 0, j; i < len; i = j + 1) {
        j = line_end(text, i, len);
        no++;
        if(j - i >= (int)sizeof(line)) {
            fail(c, src, no, "line too long", "");
            continue;
        }
        memcpy(line, text + i, j - i);
        line[j - i] = 0;
        rc = kv_split(line, &k, &v);
        if(rc != 0 && *k == '[') {
            int n = 1;
            while(k[n] != 0 && k[n] != ']')
                n++;
            sec = SEC_UNKNOWN;
            if(k[n] == 0) {
                fail(c, src, no, "bad section header", k);
                continue;
            }
            k[n] = 0;
            k = trim(k + 1);
            if(strcmp(k, "keys") == 0) {
                sec = SEC_KEYS;
            } else if(strcmp(k, "colors") == 0) {
                sec = SEC_COLORS;
            } else if(starts_with(k, "language.") && k[9] != 0) {
                lang = lang_get(c, k + 9);
                sec = SEC_LANG;
            } else {
                fail(c, src, no, "unknown section", k);
            }
            continue;
        }
        if(rc < 0)
            fail(c, src, no, "expected key = value:", k);
        if(rc <= 0)
            continue;
        rc = 0;
        if(sec == SEC_KEYS)
            set_keys(c, k, v, no, src);
        else if(sec == SEC_COLORS)
            rc = set_color(c, k, v);
        else if(sec == SEC_LANG)
            rc = set_lang(lang, k, v);
        else if(sec == SEC_GLOBAL)
            rc = set_global(c, k, v);
        if(rc < 0)
            fail(c, src, no, rc == -1 ? "unknown option" : "bad value for", k);
    }
}

void config_init(struct config *c)
{
    memset(c, 0, sizeof(struct config));
    config_parse(c, default_config, sizeof(default_config) - 1, "the default config");
}

void config_free(struct config *c)
{
    char *s[] = {c->ignore, c->disabled, c->unused_ignore, c->on_save, c->status_left, c->status_right};
    for(int i = 0; i < 6; i++)
        free(s[i]);
    for(int i = 0; i < NCOLORS; i++)
        free(c->colors[i]);
    for(int i = 0; i < c->nlangs; i++) {
        const struct lang *l = &c->langs[i];
        char *t[] = {l->name, l->exts, l->comment, l->keywords, l->types, l->block_start, l->block_end, l->on_save,
                     l->raw_start, l->raw_end, l->define};
        for(int k = 0; k < 11; k++)
            free(t[k]);
    }
    free(c->langs);
    keys_free(&c->keys);
    memset(c, 0, sizeof(struct config));
}

void config_load_file(struct config *c, const char *path)
{
    struct fbuf b = {NULL, 0, 0};
    if(read_file(path, &b) == 0)
        config_parse(c, b.data, b.len, path);
    free(b.data);
}

int config_user_path(char *buf, int size)
{
    return xdg_path(buf, size, "XDG_CONFIG_HOME", ".config", "oki/config");
}

int config_ensure(const char *path)
{
    char dir[4096];
    int n = last_index(path, '/'), fd;
    if(fs_test("-e", path))
        return 0;
    if(n >= (int)sizeof(dir))
        return -1;
    if(n > 0) {
        memcpy(dir, path, n);
        dir[n] = 0;
        if(fs_mkdir(dir) < 0)
            return -1;
    }
    fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if(fd < 0)
        return -1;
    if(write_all(fd, default_config, sizeof(default_config) - 1) < 0) {
        close(fd);
        return -1;
    }
    return close(fd);
}

const struct lang *config_lang(const struct config *c, const char *path)
{
    const char *ext = NULL;
    for(const char *s = path; s != NULL && *s != 0; s++) {
        if(*s == '/')
            ext = NULL;
        else if(*s == '.')
            ext = s + 1;
    }
    for(int i = 0; ext != NULL && i < c->nlangs; i++) {
        if(in_list(c->langs[i].exts, ext, strlen(ext)))
            return &c->langs[i];
    }
    return NULL;
}

int config_tab_width(const struct config *c, const struct lang *l)
{
    return l != NULL && l->tab_width > 0 ? l->tab_width : c->tab_width;
}

int config_use_spaces(const struct config *c, const struct lang *l)
{
    return l != NULL && l->use_spaces >= 0 ? l->use_spaces : c->use_spaces;
}

int config_on_save(const struct config *c, const struct lang *l, const char *action)
{
    const char *list = l != NULL && l->on_save != NULL ? l->on_save : c->on_save;
    if(in_list(list, action, strlen(action)))
        return 1;
    if(strcmp(action, "format") != 0)
        return 0;
    return l != NULL && l->format_on_save >= 0 ? l->format_on_save : c->format_on_save;
}
