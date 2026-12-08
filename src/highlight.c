#include <string.h>
#include "highlight.h"

int lex_skip(const struct lang *l, const char *s, int len, int i, int *comment, int *role)
{
    const char *bs = l->block_start, *be = l->block_end;
    int j = i + 1;
    *role = HL_COMMENT;
    if(bs == NULL || be == NULL || be[0] == 0)
        bs = be = "";
    if(!*comment && at(s, len, i, bs)) {
        *comment = 1;
        i += strlen(bs);
    }
    if(*comment) {
        while(i < len && !at(s, len, i, be))
            i++;
        if(i < len) {
            *comment = 0;
            i += strlen(be);
        }
        return i;
    }
    if(l->comment != NULL && at(s, len, i, l->comment))
        return len;
    if((s[i] == '"' && l->string_double > 0) || (s[i] == '\'' && l->string_single > 0)) {
        while(j < len && s[j] != s[i]) {
            if(s[j] == '\\' && j + 1 < len)
                j++;
            j++;
        }
        *role = HL_STRING;
        return j < len ? j + 1 : len;
    }
    return i;
}

static void paint(unsigned char *roles, int from, int to, int role)
{
    for(int i = from; roles != NULL && i < to; i++)
        roles[i] = role;
}

int hl_line(const struct lang *l, const char *s, int len, int state, unsigned char *roles)
{
    int i = 0, j, role;
    paint(roles, 0, len, HL_NONE);
    j = skip_blanks(s, 0, len);
    if(state == 0 && l->preproc > 0 && j < len && s[j] == '#') {
        i = skip_blanks(s, j + 1, len);
        while(i < len && is_word(s[i]))
            i++;
        paint(roles, j, i, HL_PREPROC);
    }
    for(; i < len; i = j) {
        j = lex_skip(l, s, len, i, &state, &role);
        if(j > i) {
            paint(roles, i, j, role);
            continue;
        }
        j = i + 1;
        if(s[i] >= '0' && s[i] <= '9' && (i == 0 || !is_word(s[i - 1]))) {
            while(j < len && (is_word(s[j]) || s[j] == '.'))
                j++;
            paint(roles, i, j, HL_NUMBER);
        } else if(is_word(s[i])) {
            while(j < len && is_word(s[j]))
                j++;
            if(in_list(l->keywords, s + i, j - i))
                paint(roles, i, j, HL_KEYWORD);
            else if(in_list(l->types, s + i, j - i))
                paint(roles, i, j, HL_TYPE);
            else if(j < len && s[j] == '(')
                paint(roles, i, j, HL_FUNCTION);
        }
    }
    return state;
}
