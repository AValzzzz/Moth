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
};

struct project *project_open(const char *dir);
void project_close(struct project *p);
int node_load(const struct project *p, struct node *n);

#endif
