#ifndef FILEIO_H
#define FILEIO_H

struct buffer;

struct fileopts {
    int default_eol;
    int mixed;
    int trim;
    int final_newline;
};

int fileio_load(struct buffer *b, const char *path, const struct fileopts *o);
int fileio_save(struct buffer *b, const char *path, const struct fileopts *o);
int fileio_backup(const char *path);

#endif
