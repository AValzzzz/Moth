#include <fcntl.h>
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
