#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#include "proc.h"

static char tmpdir[512];

static void redirect(const char *path, int flags, int target)
{
    int fd = open(path, flags, 0600);
    if(fd < 0 || dup2(fd, target) < 0)
        _exit(127);
    close(fd);
}

int proc_run(char *const argv[], const char *in_path, struct fbuf *out)
{
    char path[600];
    int st;
    pid_t pid;
    snprintf(path, sizeof(path), "%s/out", tmpdir);
    pid = fork();
    if(pid < 0)
        return -1;
    if(pid == 0) {
        redirect(in_path != NULL ? in_path : "/dev/null", O_RDONLY, 0);
        redirect(out != NULL ? path : "/dev/null", O_WRONLY | O_CREAT | O_TRUNC, 1);
        redirect("/dev/null", O_WRONLY, 2);
        execvp(argv[0], argv);
        _exit(127);
    }
    if(waitpid(pid, &st, 0) < 0 || !WIFEXITED(st))
        return -1;
    if(out != NULL && read_file(path, out) < 0)
        return -1;
    return WEXITSTATUS(st);
}

int read_file(const char *path, struct fbuf *out)
{
    char buf[4096];
    int n, fd = open(path, O_RDONLY);
    if(fd < 0)
        return -1;
    while((n = read(fd, buf, sizeof(buf))) > 0)
        fbuf_put(out, buf, n);
    close(fd);
    return n < 0 ? -1 : 0;
}

int fs_test(const char *flag, const char *path)
{
    char *a[] = {"test", (char *)flag, (char *)path, NULL};
    return proc_run(a, NULL, NULL) == 0;
}

int fs_mkdir(const char *path)
{
    char *a[] = {"mkdir", "-p", "--", (char *)path, NULL};
    return proc_run(a, NULL, NULL) == 0 ? 0 : -1;
}

int fs_move(const char *from, const char *to)
{
    char *a[] = {"mv", "-n", "--", (char *)from, (char *)to, NULL};
    return proc_run(a, NULL, NULL) == 0 && !fs_test("-e", from) ? 0 : -1;
}

int proc_init(void)
{
    const char *home = getenv("HOME");
    int n;
    if(home == NULL)
        return -1;
    n = snprintf(tmpdir, sizeof(tmpdir), "%s/.cache/oki/%d", home, (int)getpid());
    if(n < 0 || n >= (int)sizeof(tmpdir)) {
        tmpdir[0] = 0;
        return -1;
    }
    return fs_mkdir(tmpdir);
}

int proc_tmp_path(const char *name, char *buf, int size)
{
    int n = snprintf(buf, size, "%s/%s", tmpdir, name);
    return tmpdir[0] == 0 || n < 0 || n >= size ? -1 : 0;
}

void proc_cleanup(void)
{
    if(tmpdir[0] != 0) {
        char *a[] = {"rm", "-rf", "--", tmpdir, NULL};
        proc_run(a, NULL, NULL);
    }
    tmpdir[0] = 0;
}
