#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "widgets.h"

static char *choose_save_path(struct editor *e)
{
    struct fbuf t = {NULL, 0, 0};
    char *r = NULL;
    if(prompt(e, "File name: ", &t, NULL, NULL) && t.len > 0)
        r = abs_path(prompt_cstr(&t));
    if(r != NULL && fs_test("-e", r) && !confirm(e, "This file exists. Overwrite? (y/n)")) {
        free(r);
        r = NULL;
    }
    fbuf_free(&t);
    return r;
}

static void do_save(struct editor *e)
{
    struct doc *d = doc(e);
    const char *rel;
    if(d->path == NULL)
        d->path = choose_save_path(e);
    if(d->path == NULL)
        return;
    rel = rel_path(e, d->path);
    if(e->cfg.backup && fileio_backup(d->path) < 0) {
        snprintf(e->msg, sizeof(e->msg), "%s: cannot write the backup, not saved", rel);
    } else if(fileio_save(d->buf, d->path, &e->fo) < 0) {
        snprintf(e->msg, sizeof(e->msg), "%s: %s", rel, errtext(errno));
    } else {
        snprintf(e->msg, sizeof(e->msg), "Saved %s", rel);
        project_invalidate(e->proj);
    }
}

int code_action(struct editor *e, int act)
{
    if(act == ACT_SAVE) {
        do_save(e);
        return 2;
    }
    return 0;
}
