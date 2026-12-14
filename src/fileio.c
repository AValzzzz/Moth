#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include "buffer.h"
#include "fileio.h"

static struct pos end_pos(const struct buffer *b)
{
    struct pos p = {buffer_nlines(b) - 1, 0};
    buffer_line(b, p.row, &p.col);
    return p;
}

int fileio_load(struct buffer *b, const char *path, const struct fileopts *o)
{
    char in[4096], out[4097];
    int n, cr = 0, lf = 0, crlf = 0, binary = 0;
    enum eol eol = EOL_LF;
    int fd = open(path, O_RDONLY);
    if(fd < 0)
        return -1;
    while((n = read(fd, in, sizeof(in))) > 0) {
        int w = 0;
        for(int i = 0; i < n; i++) {
            char c = in[i];
            if(c == 0)
                binary = 1;
            if(cr && c != '\n')
                out[w++] = '\r';
            if(c == '\r') {
                cr = 1;
                continue;
            }
            if(c == '\n') {
                if(cr)
                    crlf++;
                else
                    lf++;
            }
            cr = 0;
            out[w++] = c;
        }
        buffer_insert(b, end_pos(b), out, w);
    }
    close(fd);
    if(cr)
        buffer_insert(b, end_pos(b), "\r", 1);
    if(n < 0)
        return -1;
    if(crlf == 0 && lf == 0)
        eol = o->default_eol;
    else if(crlf > 0 && lf > 0 && o->mixed > 0)
        eol = o->mixed - 1;
    else if(crlf > lf)
        eol = EOL_CRLF;
    buffer_set_eol(b, eol);
    buffer_mark_clean(b);
    return binary;
}

int fileio_save(struct buffer *b, const char *path, const struct fileopts *o)
{
    struct fbuf out = {NULL, 0, 0};
    int nl, len, fd, r;
    const char *s;
    if(o->trim || o->final_newline) {
        buffer_group_begin(b);
        for(int i = 0; o->trim && i < buffer_nlines(b); i++) {
            struct pos a = {i, 0}, z = {i, 0};
            s = buffer_line(b, i, &len);
            a.col = z.col = len;
            while(a.col > 0 && is_blank(s[a.col - 1]))
                a.col--;
            buffer_delete(b, a, z);
        }
        if(o->final_newline && end_pos(b).col > 0)
            buffer_insert(b, end_pos(b), "\n", 1);
        buffer_group_end(b);
    }
    nl = buffer_nlines(b);
    for(int i = 0; i < nl; i++) {
        s = buffer_line(b, i, &len);
        fbuf_put(&out, s, len);
        if(i < nl - 1)
            fbuf_puts(&out, buffer_eol(b) == EOL_CRLF ? "\r\n" : "\n");
    }
    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    r = fd < 0 ? -1 : write_all(fd, out.data, out.len);
    fbuf_free(&out);
    if(fd < 0 || close(fd) < 0 || r < 0)
        return -1;
    buffer_set_modified(b, 0);
    return 0;
}

int fileio_backup(const char *path)
{
    char bak[4100], buf[4096];
    int in, out, n, r = 0;
    if(snprintf(bak, sizeof(bak), "%s~", path) >= (int)sizeof(bak))
        return -1;
    in = open(path, O_RDONLY);
    if(in < 0)
        return errno == ENOENT ? 0 : -1;
    out = open(bak, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if(out < 0) {
        close(in);
        return -1;
    }
    while(r == 0 && (n = read(in, buf, sizeof(buf))) > 0)
        r = write_all(out, buf, n);
    close(in);
    if(close(out) < 0 || n < 0 || r < 0)
        return -1;
    return 0;
}
