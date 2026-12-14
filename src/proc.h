#ifndef PROC_H
#define PROC_H
#include "util.h"

int proc_init(void);
void proc_cleanup(void);
int proc_tmp_path(const char *name, char *buf, int size);
int proc_run(char *const argv[], const char *in_path, struct fbuf *out);
int read_file(const char *path, struct fbuf *out);
int fs_test(const char *flag, const char *path);
int fs_move(const char *from, const char *to);
int fs_mkdir(const char *path);
#endif
