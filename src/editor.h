#ifndef EDITOR_H
#define EDITOR_H
#include "analyze.h"
#include "buffer.h"
#include "config.h"
#include "fileio.h"
#include "imports.h"
#include "plugin.h"
#include "project.h"
#include "term.h"

enum { HELP_ROWS = 2 };
enum focus { FOCUS_EDITOR, FOCUS_TREE };

struct doc {
    struct buffer *buf;
    char *path;
    struct pos cur, anchor;
    int sel, want;
    int top, left;
    int *hstate;
    int hvalid, hcap, hlang;
    struct diags dg;
    int avalid;
};

struct tvis {
    struct node *n;
    int depth;
};

struct editor {
    struct doc *docs;
    int ndocs, cap, active;
    int rows, cols, dirty, quit;
    int tw, gut, textw, texth;
    enum focus focus;
    char msg[512];
    int prompting, asking;
    int label;
    char hint[120];
    struct project *proj;
    struct fbuf clip, paste, pat;
    int clip_line;
    int tree_visible, show_help;
    int helph;
    struct pos br[2];
    int nbr;
    int tab_width, use_spaces;
    struct tvis *vis;
    int nvis, tcap, tsel, tscroll;
    struct config cfg;
    struct fileopts fo;
    struct plugins plugs;
    const struct lang *lang;
    unsigned char *hroles;
    int hrcap;
    struct strlist choices;
    struct strlist kept;
    int mdrag;
};

struct editor *editor_create(struct project *p);
void editor_destroy(struct editor *e);
void editor_open(struct editor *e, const char *path, int line);
void editor_run(struct editor *e);
void editor_msg(struct editor *e, const char *s);
void editor_reload(struct editor *e);
struct doc *doc(struct editor *e);
int readonly(struct editor *e);
int lt(struct pos a, struct pos b);
void clamp_pos(const struct buffer *b, struct pos *p);
void doc_clamp(struct doc *d);
int sel_range(struct doc *d, struct pos *a, struct pos *z);
int any_modified(const struct editor *e);
char *abs_path(const char *path);
const char *rel_path(const struct editor *e, const char *path);
const char *errtext(int err);
void close_doc(struct editor *e, int idx);

int editor_refresh(struct editor *e);
int scol(const struct editor *e, const char *s, int len, int col);
int byte_at(const struct editor *e, const char *s, int len, int sc);
void set_want(struct editor *e);
void do_mouse(struct editor *e, struct key k);

void draw_tabs(const struct editor *e, struct fbuf *f);
int tab_at(const struct editor *e, int x, int *close);
void draw_status(struct editor *e, struct fbuf *f);
int draw_message(struct editor *e, struct fbuf *f);
void draw_help(const struct editor *e, struct fbuf *f, int row);

void edit_key(struct editor *e, struct key k);
void start_sel(struct doc *d, int extend);
int edit_action(struct editor *e, int act);

int match_at(struct editor *e, const char *s, int len, int i);
char *choose_save_path(struct editor *e);
int name_taken(const struct editor *e, const char *path);
int find_action(struct editor *e, int act);

void analyze_doc(struct editor *e);
int code_action(struct editor *e, int act);
#endif
