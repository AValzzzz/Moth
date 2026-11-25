#ifndef PROJECT_H
#define PROJECT_H

#include "proc.h"

struct node {
    char *path;
    const char *name;
    int is_dir, expanded, loaded;
    struct node **children;
    int nchildren, cap;
};

struct project {
    char *root;
    struct node *tree;
    int show_hidden;
    const char *ignore;
    struct fbuf blob;
    char **files;
    long *sizes;
    int nfiles;
};

struct dirlist {
    char *base;
    char *buf;
    char **paths;
    int n;
};

struct project *project_open(const char *dir);
void project_close(struct project *p);
int node_load(const struct project *p, struct node *n);
int project_walk(struct project *p, int (*visit)(const char *path, void *ctx), void *ctx);
char **project_files(struct project *p, int *n);
void project_invalidate(struct project *p);
void project_sort(char **paths, int n);

int dirlist_load(struct dirlist *d, const char *base, int blen);
int dirlist_has(const struct dirlist *d, const char *base, int blen);
void dirlist_free(struct dirlist *d);

#endif
