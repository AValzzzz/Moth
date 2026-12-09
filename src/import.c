#include <stdio.h>
#include <string.h>
#include "analyze.h"
#include "imports.h"
#include "proc.h"

static const char c_map[] =
    "stdio.h: printf fprintf sprintf snprintf vprintf vfprintf vsprintf vsnprintf scanf fscanf sscanf puts fputs fputc putc putchar getc getchar fgets fgetc ungetc fopen freopen fclose fread fwrite fflush fseek ftell rewind fgetpos fsetpos feof ferror clearerr perror remove rename tmpfile setbuf setvbuf getline fileno fdopen FILE fpos_t stdin stdout stderr EOF BUFSIZ SEEK_SET SEEK_CUR SEEK_END\n"
    "stdlib.h: malloc calloc realloc free exit abort atexit system getenv setenv unsetenv atoi atol atoll atof strtol strtoul strtoll strtoull strtod strtof abs labs llabs div ldiv rand srand qsort bsearch mkstemp realpath EXIT_SUCCESS EXIT_FAILURE RAND_MAX NULL size_t\n"
    "string.h: memcpy memmove memset memcmp memchr strlen strnlen strcpy strncpy strcat strncat strcmp strncmp strchr strrchr strstr strspn strcspn strpbrk strtok strdup strndup strerror strcoll\n"
    "unistd.h: read write close lseek dup dup2 fork execvp execv execve execl execlp getpid getppid chdir getcwd pipe _exit sleep usleep unlink rmdir access isatty ssize_t getopt optarg optind opterr optopt STDIN_FILENO STDOUT_FILENO STDERR_FILENO\n"
    "fcntl.h: open creat fcntl O_RDONLY O_WRONLY O_RDWR O_CREAT O_TRUNC O_APPEND O_EXCL O_NONBLOCK\n"
    "sys/types.h: pid_t off_t mode_t uid_t gid_t\n"
    "sys/wait.h: wait waitpid WNOHANG WIFEXITED WEXITSTATUS WIFSIGNALED WTERMSIG\n"
    "sys/stat.h: stat fstat lstat mkdir chmod S_ISDIR S_ISREG\n"
    "sys/ioctl.h: ioctl TIOCGWINSZ winsize\n"
    "termios.h: termios tcgetattr tcsetattr ICANON ECHO ISIG IXON ICRNL OPOST IEXTEN VMIN VTIME TCSAFLUSH TCSANOW\n"
    "errno.h: errno ENOENT EACCES EISDIR ENOSPC EINTR EEXIST ENOMEM EINVAL EAGAIN\n"
    "ctype.h: isalpha isdigit isalnum isspace isupper islower isprint ispunct isxdigit toupper tolower\n"
    "math.h: sin cos tan asin acos atan atan2 sqrt pow fabs floor ceil round log log10 log2 exp fmod\n"
    "stdint.h: int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t intptr_t uintptr_t SIZE_MAX\n"
    "limits.h: INT_MAX INT_MIN UINT_MAX LONG_MAX LONG_MIN CHAR_BIT PATH_MAX SSIZE_MAX\n"
    "stddef.h: size_t ptrdiff_t NULL offsetof wchar_t\n"
    "stdbool.h: bool true false\n"
    "stdarg.h: va_list va_start va_end va_arg va_copy\n"
    "time.h: time clock clock_t time_t tm localtime gmtime strftime difftime mktime nanosleep CLOCKS_PER_SEC\n"
    "signal.h: signal raise kill sigaction SIGINT SIGTERM SIGKILL SIGSEGV\n"
    "assert.h: assert\n"
    "dirent.h: opendir readdir closedir DIR\n";

static int imports_supported(const struct lang *l) { return is_lang(l, "java") || is_lang(l, "c"); }

void strlist_free(struct strlist *l)
{
    for(int i = 0; i < l->n; i++)
        free(l->a[i]);
    free(l->a);
    memset(l, 0, sizeof(struct strlist));
}

int strlist_find(const struct strlist *l, const char *s, int n)
{
    for(int i = 0; i < l->n; i++) {
        if((int)strlen(l->a[i]) == n && same(l->a[i], s, n))
            return i;
    }
    return -1;
}

void strlist_add(struct strlist *l, const char *s, int n, int unique)
{
    if(unique && strlist_find(l, s, n) >= 0)
        return;
    l->a = grow(l->a, &l->cap, l->n + 1, sizeof(char *));
    l->a[l->n++] = str_ndup(s, n);
}

void unused_free(struct unused *u)
{
    free(u->rows);
    strlist_free(&u->names);
    memset(u, 0, sizeof(struct unused));
}

static void add_unused(struct unused *u, int row, const char *label)
{
    u->rows = grow(u->rows, &u->cap, u->n + 1, sizeof(int));
    u->rows[u->n++] = row;
    strlist_add(&u->names, label, strlen(label), 0);
}

static int copy_name(const char *s, int from, int to, char *out, int size)
{
    if(to - from >= size)
        return 0;
    memcpy(out, s + from, to - from);
    out[to - from] = 0;
    return 1;
}

static int java_name(const char *s, int len, const char *kw, char *out, int size, int *stat)
{
    int i, j;
    return java_line(s, len, kw, &i, &j, stat) && copy_name(s, i, j, out, size);
}

static int c_include(const char *s, int len, int *local, char *out, int size)
{
    int i = skip_blanks(s, 0, len), j;
    if(i == len || s[i] != '#')
        return 0;
    i = skip_blanks(s, i + 1, len);
    if(!word_at(s + i, len - i, "include"))
        return 0;
    i = skip_blanks(s, i + 7, len);
    if(i >= len || (s[i] != '<' && s[i] != '"'))
        return 0;
    *local = s[i] == '"';
    for(j = ++i; j < len && s[j] != (*local ? '"' : '>'); j++)
        ;
    return j < len && j > i && copy_name(s, i, j, out, size);
}

struct mline {
    const char *mod;
    int modlen;
    const char *names;
    int nlen;
};

static int map_next(const char *text, int len, int *pos, const char *lang, struct mline *m)
{
    while(*pos < len) {
        int e = line_end(text, *pos, len), i = skip_blanks(text, *pos, e), k, n = lang ? strlen(lang) : 0;
        *pos = e + 1;
        if(i >= e || text[i] == '#')
            continue;
        if(lang != NULL) {
            if(i + n >= e || !same(text + i, lang, n) || text[i + n] != ' ')
                continue;
            for(i += n; i < e && text[i] == ' '; i++)
                ;
        }
        for(k = i; k < e && text[k] != ':'; k++)
            ;
        if(k >= e)
            continue;
        m->mod = text + i;
        m->modlen = k - i;
        m->names = text + k + 1;
        m->nlen = e - k - 1;
        return 1;
    }
    return 0;
}

static int names_match(const struct mline *m, const char *sym, int n, const struct toks *ft)
{
    for(int i = 0, j; i < m->nlen; i = j) {
        while(i < m->nlen && has_char(" \t\r", m->names[i]))
            i++;
        for(j = i; j < m->nlen && !has_char(" \t\r", m->names[j]); j++)
            ;
        if(ft == NULL && j - i == n && same(m->names + i, sym, n))
            return 1;
        if(ft != NULL && j > i && toks_count(ft, m->names + i, j - i) > 0)
            return 1;
    }
    return 0;
}

static void load_maps(struct fbuf *ub, const char *text[2], int len[2])
{
    char path[4096];
    if(xdg_path(path, sizeof(path), "XDG_CONFIG_HOME", ".config", "oki/imports.map") < 0 || read_file(path, ub) < 0)
        ub->len = 0;
    text[0] = c_map;
    len[0] = sizeof(c_map) - 1;
    text[1] = ub->data;
    len[1] = ub->len;
}

static const char *find_project_file(struct project *p, const char *name)
{
    int n = 0, nl = strlen(name);
    char **files = project_files(p, &n);
    for(int i = 0; files != NULL && i < n; i++) {
        int fl = strlen(files[i]);
        if(fl > nl && files[i][fl - nl - 1] == '/' && same(files[i] + fl - nl, name, nl))
            return files[i];
    }
    return NULL;
}

static int include_used(struct project *p, const struct lang *l, const struct toks *ft,
                        const char *text[2], const int len[2], int local, const char *name)
{
    struct mline m;
    struct fbuf hb = {NULL, 0, 0};
    struct toks ht = {NULL, 0, 0};
    const char *path = local ? find_project_file(p, name) : NULL;
    int known = 0, used = 0, nl = strlen(name);
    for(int k = 0; !local && k < 2; k++) {
        for(int pos = 0; !used && map_next(text[k], len[k], &pos, k == 0 ? NULL : l->name, &m); ) {
            if(m.modlen == nl && same(m.mod, name, nl)) {
                known = 1;
                used = names_match(&m, NULL, 0, ft);
            }
        }
    }
    if(path != NULL && read_file(path, &hb) == 0) {
        known = 1;
        toks_text(&ht, l, hb.data, hb.len);
        for(int i = 0; i < ht.n && !used; i++) {
            const struct tok *k = &ht.a[i];
            used = k->paren == 0 && (k->depth == 0 || k->enumc) && !lang_is_word(l, k->s, k->len)
                && toks_count(ft, k->s, k->len) > 0;
        }
    }
    free(hb.data);
    toks_free(&ht);
    return used ? 1 : known ? 0 : -1;
}

void imports_unused(struct project *p, const struct lang *l, const struct buffer *b, struct unused *u)
{
    struct toks t = {NULL, 0, 0};
    struct fbuf ub = {NULL, 0, 0};
    const char *text[2];
    int len[2], java = is_lang(l, "java");
    if(!imports_supported(l))
        return;
    toks_buffer(&t, l, b);
    toks_sort(&t);
    if(!java)
        load_maps(&ub, text, len);
    for(int r = 0; r < buffer_nlines(b); r++) {
        int n, st = 0, local = 0;
        char name[512];
        const char *s = buffer_line(b, r, &n);
        if(java && java_name(s, n, "import", name, sizeof(name), &st)) {
            const char *seg = name + last_index(name, '.') + 1;
            if(name[strlen(name) - 1] == '*')
                u->skipped++;
            else if(toks_count(&t, seg, strlen(seg)) == 0)
                add_unused(u, r, name);
        } else if(!java && c_include(s, n, &local, name, sizeof(name))
                  && include_used(p, l, &t, text, len, local, name) == 0) {
            char label[560];
            snprintf(label, sizeof(label), local ? "\"%s\"" : "<%s>", name);
            add_unused(u, r, label);
        }
    }
    free(ub.data);
    toks_free(&t);
}

void imports_remove(struct buffer *b, const struct unused *u)
{
    buffer_group_begin(b);
    for(int i = u->n - 1; i >= 0; i--)
        buffer_delete_line(b, u->rows[i]);
    buffer_group_end(b);
}
