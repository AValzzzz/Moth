#include <string.h>
#include "highlight.h"

static int char_end(const char *s, int len, int i)
{
    int j = i + 1;
    if(j >= len || s[j] == '\'' || (i > 0 && is_word(s[i - 1])))
        return i;
    if(s[j] == '\\') {
        for(j += 2; j < len && j < i + 7 && s[j] != '\''; j++)
            ;
    } else {
        j = next_cp(s, len, j);
    }
    return j < len && s[j] == '\'' ? j + 1 : i;
}

static int string_end(const char *s, int len, int i, char quote, int *closed)
{
    while(i < len && s[i] != quote)
        i += s[i] == '\\' && i + 1 < len ? 2 : 1;
    *closed = i < len;
    return i < len ? i + 1 : len;
}

int lex_skip(const struct lang *l, const char *s, int len, int i, int *in, int *role)
{
    const char *bs = l->block_start, *be = l->block_end;
    int closed;
    *role = HL_STRING;
    if(*in == 0 && l->raw_start != NULL && l->raw_end != NULL && at(s, len, i, l->raw_start)) {
        *in = IN_RAW;
        i += strlen(l->raw_start);
    }
    if(*in == IN_RAW) {
        while(i < len && !at(s, len, i, l->raw_end))
            i++;
        if(i < len) {
            *in = 0;
            i += strlen(l->raw_end);
        }
        return i;
    }
    if(*in == IN_STRING || (*in == 0 && s[i] == '"' && l->string_double > 0)) {
        i = string_end(s, len, *in == 0 ? i + 1 : i, '"', &closed);
        *in = !closed && l->multiline_strings ? IN_STRING : 0;
        return i;
    }
    if(*in == 0 && s[i] == '\'' && l->string_single > 0)
        return string_end(s, len, i + 1, '\'', &closed);
    if(*in == 0 && s[i] == '\'' && l->char_literals)
        return char_end(s, len, i);
    *role = HL_COMMENT;
    if(bs == NULL || be == NULL || be[0] == 0)
        bs = be = "";
    if(*in == 0 && l->comment != NULL && !at(s, len, i, bs) && at(s, len, i, l->comment))
        return len;
    if(*in == 0 && at(s, len, i, bs)) {
        *in = 1;
        i += strlen(bs);
    }
    while(i < len && *in > 0) {
        if(at(s, len, i, be)) {
            (*in)--;
            i += strlen(be);
        } else if(l->nested_comments && at(s, len, i, bs)) {
            (*in)++;
            i += strlen(bs);
        } else {
            i++;
        }
    }
    return i;
}

int word_end(const struct lang *l, const char *s, int len, int i)
{
    while(i < len && (is_word(s[i]) || (l->char_literals && s[i] == '\'')))
        i++;
    return i;
}

static void paint(unsigned char *roles, int from, int to, int role)
{
    for(int i = from; roles != NULL && i < to; i++)
        roles[i] = role;
}

int hl_line(const struct lang *l, const char *s, int len, int state, unsigned char *roles)
{
    int i = 0, j, role, def = 0;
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
            def = 0;
            continue;
        }
        j = i + 1;
        if(s[i] >= '0' && s[i] <= '9' && (i == 0 || !is_word(s[i - 1]))) {
            while(j < len && (is_word(s[j]) || s[j] == '.'))
                j++;
            paint(roles, i, j, HL_NUMBER);
            def = 0;
        } else if(is_word(s[i])) {
            int k;
            j = word_end(l, s, len, i);
            k = skip_blanks(s, j, len);
            if(in_list(l->keywords, s + i, j - i))
                paint(roles, i, j, HL_KEYWORD);
            else if(in_list(l->types, s + i, j - i) || (l->capital_types && s[i] >= 'A' && s[i] <= 'Z'))
                paint(roles, i, j, HL_TYPE);
            else if((j < len && s[j] == '(') || (def && k > j && k < len && (is_word(s[k]) || has_char("(~?{['", s[k]))))
                paint(roles, i, j, HL_FUNCTION);
            def = in_list(l->define, s + i, j - i);
        } else if(!is_blank(s[i])) {
            def = 0;
        }
    }
    return state;
}
