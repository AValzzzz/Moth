#ifndef BUFFER_H
#define BUFFER_H

#include "util.h"

enum eol { EOL_LF, EOL_CRLF };

struct pos { int row, col; };

struct buffer;

struct buffer *buffer_create(void);
void buffer_destroy(struct buffer *b);

int buffer_nlines(const struct buffer *b);
const char *buffer_line(const struct buffer *b, int row, int *len);
void buffer_text(const struct buffer *b, struct pos a, struct pos z, struct fbuf *out);
int buffer_modified(const struct buffer *b);
void buffer_set_modified(struct buffer *b, int modified);
enum eol buffer_eol(const struct buffer *b);
void buffer_set_eol(struct buffer *b, enum eol eol);
int buffer_readonly(const struct buffer *b);
void buffer_set_readonly(struct buffer *b, int readonly);
void buffer_set_limit(struct buffer *b, int limit);
void buffer_mark_clean(struct buffer *b);

void buffer_insert(struct buffer *b, struct pos p, const char *s, int n);
void buffer_delete(struct buffer *b, struct pos a, struct pos z);
void buffer_backspace(struct buffer *b, struct pos *p);
void buffer_delete_char(struct buffer *b, struct pos p);
void buffer_delete_line(struct buffer *b, int row);
void buffer_replace(struct buffer *b, struct pos a, struct pos z, const char *s, int n);
void buffer_replace_all(struct buffer *b, const char *s, int n);

void buffer_group_begin(struct buffer *b);
void buffer_group_end(struct buffer *b);
int buffer_undo(struct buffer *b, struct pos *cursor);
int buffer_redo(struct buffer *b, struct pos *cursor);

#endif
