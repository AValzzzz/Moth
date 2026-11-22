#ifndef FILEIO_H
#define FILEIO_H

struct buffer;

struct fileopts {
    int default_eol;
    int mixed;
};

int fileio_load(struct buffer *b, const char *path, const struct fileopts *o);

#endif
