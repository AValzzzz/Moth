#include <stdio.h>
#include <string.h>
#include "widgets.h"

static void edit_text(const struct editor *e, struct fbuf *t, struct key k)
{
    if(k.code == KEY_BACKSPACE) {
        if(t->len > 0)
            t->len = prev_cp(t->data, t->len);
    } else if(k.code == KEY_PASTE) {
        for(int i = 0; i < e->paste.len; i++) {
            if(e->paste.data[i] != '\n' && e->paste.data[i] != '\r')
                fbuf_put(t, e->paste.data + i, 1);
        }
    } else if(k.code >= 32 && k.code < KEY_NONE && !(k.mods & (MOD_CTRL | MOD_ALT))) {
        char u[4];
        int n = utf8_encode(k.code, u);
        fbuf_put(t, u, n);
    }
}

int prompt(struct editor *e, const char *label, struct fbuf *text,
           void (*cb)(struct editor *, struct key, void *), void *ctx)
{
    int ok = -1;
    e->prompting = 1;
    e->label = strlen(label);
    snprintf(e->hint, sizeof(e->hint), "Enter accept   Esc cancel");
    while(ok < 0) {
        struct key k;
        int room = (int)sizeof(e->msg) - (int)strlen(label) - 1, from = text->len > room ? text->len - room : 0;
        while(from < text->len && is_cont(text->data[from]))
            from++;
        snprintf(e->msg, sizeof(e->msg), "%s%s", label, prompt_cstr(text) + from);
        e->dirty = 1;
        editor_refresh(e);
        k = term_read_key(&e->paste);
        if(k.code == KEY_ENTER || k.code == KEY_ESC) {
            ok = k.code == KEY_ENTER;
        } else if(k.code != KEY_NONE && k.code != KEY_MOUSE) {
            edit_text(e, text, k);
            if(cb != NULL)
                cb(e, k, ctx);
        }
    }
    e->prompting = e->label = 0;
    e->msg[0] = 0;
    e->dirty = 1;
    return ok;
}

const char *prompt_cstr(struct fbuf *text)
{
    fbuf_put(text, "", 1);
    text->len--;
    return text->data;
}

int confirm(struct editor *e, const char *question)
{
    struct key k = {KEY_NONE, 0};
    editor_msg(e, question);
    e->asking = 1;
    while(k.code == KEY_NONE || k.code == KEY_MOUSE) {
        editor_refresh(e);
        k = term_read_key(&e->paste);
    }
    e->msg[0] = 0;
    e->asking = 0;
    e->dirty = 1;
    return k.code == 'y';
}
