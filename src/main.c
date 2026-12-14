#include <stdio.h>
#include "editor.h"
#include "proc.h"

int main(int argc, char **argv)
{
    const char *dir = ".";
    char **files;
    struct project *p;
    int n = 0, status = 1;
    if(proc_init() < 0) {
        fprintf(stderr, "oki: cannot create the temporary directory\n");
        return 1;
    }
    files = xcalloc(argc, sizeof(char *));
    for(int i = 1; i < argc; i++) {
        if(fs_test("-d", argv[i]))
            dir = argv[i];
        else
            files[n++] = abs_path(argv[i]);
    }
    p = project_open(dir);
    if(p == NULL) {
        perror(dir);
    } else {
        struct editor *e = editor_create(p);
        for(int i = 0; i < n; i++)
            editor_open(e, files[i], 0);
        editor_run(e);
        editor_destroy(e);
        status = 0;
    }
    for(int i = 0; i < n; i++)
        free(files[i]);
    free(files);
    proc_cleanup();
    return status;
}
