#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "tree.h"
#include "widgets.h"

static void do_save(struct editor *e)
{
    struct doc *d = doc(e);
    const char *rel;
    int named = d->path == NULL;
    if(named)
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
        if(e->tree_visible && named)
            tree_reload(e);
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
