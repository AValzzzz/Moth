#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "widgets.h"

int match_at(struct editor *e, const char *s, int len, int i)
{
    int pl = e->pat.len;
    if(i + pl > len)
        return 0;
    for(int k = 0; k < pl; k++) {
        char a = s[i + k], b = e->pat.data[k];
        if(e->cfg.search_icase ? lower(a) != lower(b) : a != b)
            return 0;
    }
    return !e->cfg.search_word || ((i == 0 || !is_word(s[i - 1])) && (i + pl == len || !is_word(s[i + pl])));
}

static int find(struct editor *e, struct pos from, int dir, struct pos *out)
{
    const struct doc *d = doc(e);
    int n = buffer_nlines(d->buf), pl = e->pat.len;
    for(int step = 0; pl > 0 && step <= n; step++) {
        int len, lo = 0, r = ((from.row + dir * step) % n + n) % n;
        const char *s = buffer_line(d->buf, r, &len);
        int hi = len - pl;
        if((step == 0 && dir < 0) || (step == n && dir > 0))
            hi = from.col - 1 < hi ? from.col - 1 : hi;
        else if((step == 0 && dir > 0) || (step == n && dir < 0))
            lo = from.col;
        for(int i = dir > 0 ? lo : hi; i >= lo && i <= hi; i += dir) {
            if(match_at(e, s, len, i)) {
                out->row = r;
                out->col = i;
                return 1;
            }
        }
    }
    return 0;
}

static void search_hint(struct editor *e)
{
    const struct doc *d = doc(e);
    int total = 0, idx = 0;
    for(int r = 0; e->pat.len > 0 && r < buffer_nlines(d->buf); r++) {
        int len;
        const char *s = buffer_line(d->buf, r, &len);
        for(int i = 0; i + e->pat.len <= len; i++) {
            struct pos p = {r, i};
            if(match_at(e, s, len, i)) {
                total++;
                idx += !lt(d->cur, p);
            }
        }
    }
    if(total > 0)
        snprintf(e->hint, sizeof(e->hint), "%d/%d   ↑/↓ previous/next   Enter stay here   Esc cancel", idx, total);
    else
        snprintf(e->hint, sizeof(e->hint), "%sEsc cancel", e->pat.len > 0 ? "no match   " : "");
}

static void search_cb(struct editor *e, struct key k, void *ctx)
{
    struct doc *d = doc(e);
    struct pos from = *(struct pos *)ctx, p;
    if(k.code == KEY_DOWN || k.code == KEY_UP) {
        from = d->cur;
        from.col += k.code == KEY_DOWN;
    }
    if(e->pat.len == 0)
        d->cur = *(struct pos *)ctx;
    else if(find(e, from, k.code == KEY_UP ? -1 : 1, &p))
        d->cur = p;
    search_hint(e);
}

static void do_search(struct editor *e)
{
    struct doc *d = doc(e);
    struct pos origin = d->cur;
    char label[32];
    snprintf(label, sizeof(label), "Search%s%s: ", e->cfg.search_icase ? " [i]" : "", e->cfg.search_word ? " [w]" : "");
    e->pat.len = 0;
    if(!prompt(e, label, &e->pat, search_cb, &origin)) {
        d->cur = origin;
        e->pat.len = 0;
    }
    d->sel = 0;
}

int find_action(struct editor *e, int act)
{
    switch(act) {
    case ACT_SEARCH: do_search(e); return 1;
    }
    return 0;
}
