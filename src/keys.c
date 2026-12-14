#include <stdio.h>
#include <string.h>
#include "keys.h"

static const struct {
    const char *name, *label;
} actions[NACT] = {
    {"", ""},
    {"save", "Save"},
    {"save_as", "Rename file"},
    {"quit", "Quit"},
    {"search", "Find in file"},
    {"search_project", "Find in project"},
    {"undo", "Undo"},
    {"redo", "Redo"},
    {"copy", "Copy"},
    {"cut", "Cut selection or line"},
    {"paste", "Paste"},
    {"select_all", "Select all"},
    {"delete_line", "Delete line"},
    {"duplicate_line", "Duplicate line"},
    {"move_line_up", "Move line up"},
    {"move_line_down", "Move line down"},
    {"toggle_tree", "Show or hide the file tree"},
    {"open_project", "Open project"},
    {"open_file", "Open file"},
    {"next_buffer", "Next tab"},
    {"prev_buffer", "Previous tab"},
    {"format", "Format file"},
    {"close_buffer", "Close tab"},
    {"new_file", "New file"},
    {"command_palette", "Command palette"},
    {"toggle_help_bar", "Show or hide the shortcut bar"},
    {"buffer_1", "Go to tab 1"},
    {"buffer_2", "Go to tab 2"},
    {"buffer_3", "Go to tab 3"},
    {"buffer_4", "Go to tab 4"},
    {"buffer_5", "Go to tab 5"},
    {"buffer_6", "Go to tab 6"},
    {"buffer_7", "Go to tab 7"},
    {"buffer_8", "Go to tab 8"},
    {"buffer_9", "Go to tab 9"}
};

static const struct {
    const char *name;
    int code;
} names[] = {
    {"enter", KEY_ENTER}, {"esc", KEY_ESC}, {"tab", KEY_TAB}, {"backspace", KEY_BACKSPACE},
    {"delete", KEY_DELETE}, {"insert", KEY_INSERT}, {"home", KEY_HOME}, {"end", KEY_END},
    {"pgup", KEY_PGUP}, {"pgdn", KEY_PGDN}, {"up", KEY_UP}, {"down", KEY_DOWN},
    {"left", KEY_LEFT}, {"right", KEY_RIGHT}, {"space", ' '}, {"comma", ','}, {"plus", '+'},
    {NULL, 0}
};

static int ieq(const char *s, int n, const char *name)
{
    if((int)strlen(name) != n)
        return 0;
    for(int i = 0; i < n; i++) {
        if(lower(s[i]) != name[i])
            return 0;
    }
    return 1;
}

static int one_char(const char *s)
{
    int cp, n = utf8_start((unsigned char)s[0], &cp);
    if(s[0] == 0 || n < 0)
        return -1;
    for(int i = 1; i <= n; i++) {
        if(!is_cont(s[i]))
            return -1;
        cp = (cp << 6) | (s[i] & 0x3F);
    }
    return s[n + 1] == 0 ? cp : -1;
}

int key_parse(const char *s, struct key *k)
{
    k->mods = 0;
    while(1) {
        int len = 0;
        while(s[len] != 0 && s[len] != '+')
            len++;
        if(s[len] == 0 || len == 0)
            break;
        if(ieq(s, len, "ctrl"))
            k->mods |= MOD_CTRL;
        else if(ieq(s, len, "alt"))
            k->mods |= MOD_ALT;
        else if(ieq(s, len, "shift"))
            k->mods |= MOD_SHIFT;
        else
            return -1;
        s += len + 1;
    }
    if(s[0] == '+') {
        k->code = '+';
        return s[1] == 0 ? 0 : -1;
    }
    for(int i = 0; names[i].name != NULL; i++) {
        if(ieq(s, strlen(s), names[i].name)) {
            k->code = names[i].code;
            return 0;
        }
    }
    k->code = lower(one_char(s));
    return k->code < 0 ? -1 : 0;
}

int action_from_name(const char *name)
{
    for(int i = 1; i < NACT; i++) {
        if(strcmp(actions[i].name, name) == 0)
            return i;
    }
    return ACT_NONE;
}

const char *action_label(int act) { return actions[act].label; }

static struct binding *find(const struct keymap *m, int code, int mods)
{
    for(int i = 0; i < m->len; i++) {
        if(m->a[i].code == code && m->a[i].mods == mods)
            return &m->a[i];
    }
    return NULL;
}

void keys_bind(struct keymap *m, int code, int mods, int act)
{
    struct binding *b = find(m, code, mods);
    if(b == NULL) {
        m->a = grow(m->a, &m->cap, m->len + 1, sizeof(struct binding));
        b = &m->a[m->len++];
        b->code = code;
        b->mods = mods;
    }
    b->act = act;
}

void keys_unbind(struct keymap *m, int act)
{
    int w = 0;
    for(int i = 0; i < m->len; i++) {
        if(m->a[i].act != act)
            m->a[w++] = m->a[i];
    }
    m->len = w;
}

int keys_text(const struct keymap *m, int act, char *out, int size)
{
    const struct binding *b = NULL;
    const char *name = NULL;
    char u[5] = "";
    out[0] = 0;
    for(int i = 0; i < m->len && b == NULL; i++) {
        if(m->a[i].act == act)
            b = &m->a[i];
    }
    if(b == NULL)
        return 0;
    for(int i = 0; names[i].name != NULL && name == NULL; i++) {
        if(names[i].code == b->code)
            name = names[i].name;
    }
    if(name == NULL) {
        u[utf8_encode(b->code, u)] = 0;
        name = u;
    }
    snprintf(out, size, "%s%s%s%c%s", b->mods & MOD_CTRL ? "Ctrl+" : "", b->mods & MOD_ALT ? "Alt+" : "",
             b->mods & MOD_SHIFT ? "Shift+" : "", name[0] >= 'a' && name[0] <= 'z' ? name[0] - 32 : name[0], name + 1);
    return 1;
}

int keys_lookup(const struct keymap *m, int code, int mods)
{
    const struct binding *b = find(m, code, mods);
    return b == NULL ? ACT_NONE : b->act;
}

void keys_free(struct keymap *m)
{
    free(m->a);
    memset(m, 0, sizeof(struct keymap));
}
