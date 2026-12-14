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

static const char c_also[] =
    "stdio.h: size_t ssize_t off_t va_list\n"
    "stdlib.h: wchar_t\n"
    "string.h: size_t\n"
    "time.h: size_t pid_t\n"
    "unistd.h: size_t pid_t off_t uid_t gid_t intptr_t\n"
    "fcntl.h: pid_t off_t mode_t\n"
    "signal.h: size_t pid_t uid_t\n"
    "inttypes.h: int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t intptr_t uintptr_t\n"
    "sys/types.h: size_t ssize_t time_t clock_t\n"
    "sys/wait.h: pid_t\n"
    "sys/stat.h: off_t mode_t uid_t gid_t time_t S_IRUSR S_IWUSR\n";

static const char java_map[] =
    "java.util: List ArrayList LinkedList Map HashMap TreeMap LinkedHashMap Set HashSet TreeSet LinkedHashSet Collection Collections Arrays Iterator ListIterator Optional OptionalInt Objects Scanner Random Date Calendar GregorianCalendar Queue Deque ArrayDeque PriorityQueue Stack Vector Comparator UUID StringJoiner StringTokenizer BitSet Locale Timer TimerTask Properties EnumMap EnumSet NoSuchElementException ConcurrentModificationException Base64 IdentityHashMap\n"
    "java.awt: List Color Point Dimension Rectangle Font Graphics Graphics2D Image Toolkit Component Container BorderLayout FlowLayout GridLayout\n"
    "java.sql: Date Timestamp Time Connection Statement PreparedStatement ResultSet SQLException DriverManager\n"
    "java.io: File IOException InputStream OutputStream Reader Writer BufferedReader BufferedWriter FileReader FileWriter InputStreamReader OutputStreamWriter PrintWriter PrintStream FileInputStream FileOutputStream FileNotFoundException Serializable ByteArrayInputStream ByteArrayOutputStream UncheckedIOException Closeable\n"
    "java.nio.file: Files Path Paths StandardOpenOption NoSuchFileException\n"
    "java.nio.charset: StandardCharsets Charset\n"
    "java.util.function: Function BiFunction Supplier Consumer BiConsumer Predicate BiPredicate UnaryOperator BinaryOperator IntFunction IntPredicate IntUnaryOperator ToIntFunction\n"
    "java.util.stream: Stream Collectors IntStream LongStream DoubleStream\n"
    "java.util.concurrent: ConcurrentHashMap ExecutorService Executors Future TimeUnit CompletableFuture CountDownLatch Callable CopyOnWriteArrayList ThreadLocalRandom\n"
    "java.util.concurrent.atomic: AtomicInteger AtomicLong AtomicBoolean AtomicReference\n"
    "java.util.concurrent.locks: Lock ReentrantLock ReadWriteLock ReentrantReadWriteLock\n"
    "java.util.regex: Pattern Matcher PatternSyntaxException\n"
    "java.time: LocalDate LocalDateTime LocalTime Duration Instant ZonedDateTime ZoneId Period DayOfWeek Month\n"
    "java.time.format: DateTimeFormatter\n"
    "java.math: BigDecimal BigInteger RoundingMode MathContext\n"
    "java.net: URL URI Socket ServerSocket HttpURLConnection InetAddress\n"
    "java.text: SimpleDateFormat DecimalFormat NumberFormat\n"
    "java.lang.reflect: Method Field Constructor Modifier Array\n"
    "javax.swing: JFrame JPanel JButton JLabel JTextField JTextArea JScrollPane SwingUtilities JOptionPane\n";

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

static int blank_row(const struct buffer *b, int row)
{
    int len;
    const char *s = buffer_line(b, row, &len);
    return skip_blanks(s, 0, len) == len;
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

static void text_package(const char *text, int len, char *out, int size)
{
    int st;
    out[0] = 0;
    for(int i = 0, j; i < len; i = j + 1) {
        j = line_end(text, i, len);
        if(java_name(text + i, j - i, "package", out, size, &st))
            return;
    }
}

static void buffer_package(const struct buffer *b, char *out, int size)
{
    int len, st;
    out[0] = 0;
    for(int r = 0; r < buffer_nlines(b); r++) {
        const char *s = buffer_line(b, r, &len);
        if(java_name(s, len, "package", out, size, &st))
            return;
    }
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

static void put_block(struct buffer *b, int row, int lead, const char *line, int trail)
{
    struct fbuf t = {NULL, 0, 0};
    struct pos p = {row, 0};
    int nl = buffer_nlines(b);
    if(row >= nl) {
        p.row = nl - 1;
        buffer_line(b, p.row, &p.col);
        if(p.col > 0)
            fbuf_put(&t, "\n", 1);
    }
    if(lead)
        fbuf_put(&t, "\n", 1);
    fbuf_puts(&t, line);
    if(p.col == 0)
        fbuf_put(&t, "\n", 1);
    if(trail && row < nl && !blank_row(b, row))
        fbuf_put(&t, "\n", 1);
    buffer_insert(b, p, t.data, t.len);
    fbuf_free(&t);
}

static int java_add(struct buffer *b, const char *module, int *where)
{
    int n = buffer_nlines(b), ins = -1, last = -1, lastst = -1, pkg = -1;
    int row = 0, lead = 0, trail = 1, plen = last_index(module, '.'), len, st;
    char name[512], line[600];
    if(plen < 0 || strlen(module) >= sizeof(name) - 1)
        return -1;
    for(int r = 0; r < n; r++) {
        const char *s = buffer_line(b, r, &len);
        int k;
        if(java_name(s, len, "package", name, sizeof(name), &st)) {
            pkg = pkg < 0 ? r : pkg;
            continue;
        }
        if(!java_name(s, len, "import", name, sizeof(name), &st))
            continue;
        if(st) {
            lastst = r;
            continue;
        }
        k = strlen(name);
        if(strcmp(name, module) == 0 || (k == plen + 2 && name[k - 1] == '*' && same(name, module, plen + 1)))
            return 1;
        if(ins < 0 && strcmp(name, module) > 0)
            ins = r;
        last = r;
    }
    if(ins >= 0 || last >= 0) {
        row = ins >= 0 ? ins : last + 1;
        trail = 0;
    } else if(lastst >= 0) {
        row = lastst + 1;
        lead = 1;
    } else if(pkg >= 0) {
        row = pkg + 1;
        if(row < n && blank_row(b, row))
            row++;
        else
            lead = 1;
    }
    snprintf(line, sizeof(line), "import %s;", module);
    *where = row;
    put_block(b, row, lead, line, trail);
    return 0;
}

static int c_add(struct buffer *b, const char *module, int *where)
{
    int n = buffer_nlines(b), mlen = strlen(module), local = module[0] == '"';
    int first = -1, ins[2] = {-1, -1}, last[2] = {-1, -1}, stop = n, row, lead = 0, trail = 0;
    char nm[512], name[512], line[600];
    if(mlen < 3 || !copy_name(module, 1, mlen - 1, nm, sizeof(nm)))
        return -1;
    for(int r = 0; r < n && stop == n; r++) {
        int len, loc = 0, k;
        const char *s = buffer_line(b, r, &len);
        k = skip_blanks(s, 0, len);
        if(c_include(s, len, &loc, name, sizeof(name))) {
            if(first < 0)
                first = r;
            if(loc == local && strcmp(name, nm) == 0)
                return 1;
            if(ins[loc] < 0 && strcmp(name, nm) > 0)
                ins[loc] = r;
            last[loc] = r;
        } else if(k < len && !has_char("#/*", s[k])) {
            stop = r;
        }
    }
    if(ins[local] >= 0 || last[local] >= 0) {
        row = ins[local] >= 0 ? ins[local] : last[local] + 1;
    } else if(local && last[0] >= 0) {
        row = last[0] + 1;
        lead = trail = 1;
    } else {
        row = !local && first >= 0 ? first : stop;
        trail = 1;
    }
    snprintf(line, sizeof(line), "#include %s", module);
    *where = row;
    put_block(b, row, lead, line, trail);
    return 0;
}

static int add_module(struct buffer *b, const struct lang *l, const char *module, int *where)
{
    *where = 0;
    if(is_lang(l, "java"))
        return java_add(b, module, where);
    return is_lang(l, "c") ? c_add(b, module, where) : -1;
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

static void load_maps(const struct lang *l, struct fbuf *ub, const char *text[2], int len[2])
{
    char path[4096];
    int java = is_lang(l, "java");
    if(xdg_path(path, sizeof(path), "XDG_CONFIG_HOME", ".config", "oki/imports.map") < 0 || read_file(path, ub) < 0)
        ub->len = 0;
    text[0] = java ? java_map : c_map;
    len[0] = java ? sizeof(java_map) - 1 : sizeof(c_map) - 1;
    text[1] = ub->data;
    len[1] = ub->len;
}

static int directive(const struct tok *k)
{
    const char *s = k->s - k->col;
    int i = skip_blanks(s, 0, k->col);
    if(i >= k->col || s[i] != '#')
        return 0;
    i = skip_blanks(s, i + 1, k->col);
    return word_at(s + i, k->col - i, "define") && skip_blanks(s, i + 6, k->col) == k->col ? 2 : 1;
}

static int after_tag(const struct toks *t, int i) { return i > 0 && tok_in(&t->a[i - 1], "struct union enum"); }

static int declares(const struct toks *t, int i)
{
    const struct tok *k = &t->a[i];
    int d = directive(k);
    if(d != 0)
        return d == 2;
    if(after_tag(t, i))
        return k->next == '{' || k->next == 0;
    return k->paren == 0 && (k->depth == 0 || k->enumc) && (k->next == 0 || has_char("(;,=[}/", k->next));
}

struct pcx {
    const struct lang *l;
    const char *cur, *root;
    int java;
    const struct strlist *names;
    struct strlist *cand;
    char pkg[256];
};

static int same_dir(const char *a, const char *b)
{
    int x = last_index(a, '/');
    return b != NULL && x >= 0 && x == last_index(b, '/') && same(a, b, x);
}

static void include_name(const struct pcx *c, const char *path, char *out, int size)
{
    const char *rel = path;
    int rl = strlen(c->root);
    if(starts_with(path, c->root) && path[rl] == '/')
        rel = path + rl + 1;
    if(starts_with(rel, "include/"))
        rel += 8;
    else if(same_dir(path, c->cur))
        rel = base_name(rel);
    snprintf(out, size, "\"%s\"", rel);
}

static int has_ext(const char *path, const char *ext)
{
    int n = strlen(path), k = strlen(ext);
    return n > k && strcmp(path + n - k, ext) == 0;
}

static int visit(const char *path, void *ctx)
{
    struct pcx *c = ctx;
    struct fbuf b = {NULL, 0, 0};
    struct toks t = {NULL, 0, 0};
    char pkg[256], full[4200];
    if(!has_ext(path, c->java ? ".java" : ".h") || (c->cur != NULL && strcmp(path, c->cur) == 0)
       || read_file(path, &b) < 0) {
        free(b.data);
        return 0;
    }
    text_package(b.data, b.len, pkg, sizeof(pkg));
    if(!c->java || (pkg[0] != 0 && strcmp(pkg, c->pkg) != 0))
        toks_text(&t, c->l, b.data, b.len);
    for(int i = 0; i < t.n; i++) {
        const struct tok *k = &t.a[i];
        int nm = strlist_find(c->names, k->s, k->len);
        if(nm < 0 || !(c->java ? i > 0 && k->depth == 0 && tok_in(k - 1, "class interface enum record") : declares(&t, i)))
            continue;
        if(c->java)
            snprintf(full, sizeof(full), "%s.%s", pkg, c->names->a[nm]);
        else
            include_name(c, path, full, sizeof(full));
        strlist_add(&c->cand[nm], full, strlen(full), 1);
    }
    toks_free(&t);
    free(b.data);
    return 0;
}

static void find_candidates(struct project *p, const struct lang *l, const char *cur_path, const struct buffer *b,
                            const struct strlist *names, struct strlist *cand)
{
    struct fbuf ub = {NULL, 0, 0};
    struct pcx cx = {l, cur_path, p->root, is_lang(l, "java"), names, cand, ""};
    struct mline m;
    const char *text[2];
    int len[2];
    load_maps(l, &ub, text, len);
    for(int k = 0; k < 2; k++) {
        for(int pos = 0; map_next(text[k], len[k], &pos, k == 0 ? NULL : l->name, &m); ) {
            for(int i = 0; i < names->n; i++) {
                const char *nm = names->a[i];
                char buf[512];
                if(!names_match(&m, nm, strlen(nm), NULL) || (cx.java && m.modlen == 9 && same(m.mod, "java.lang", 9)))
                    continue;
                if(!cx.java)
                    snprintf(buf, sizeof(buf), "<%.*s>", m.modlen, m.mod);
                else
                    snprintf(buf, sizeof(buf), "%.*s.%s", m.modlen, m.mod, nm);
                strlist_add(&cand[i], buf, strlen(buf), 1);
            }
        }
    }
    free(ub.data);
    if(cx.java)
        buffer_package(b, cx.pkg, sizeof(cx.pkg));
    if(cx.java || cur_path == NULL || !has_ext(cur_path, ".h"))
        project_walk(p, visit, &cx);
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
        load_maps(l, &ub, text, len);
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

static void java_missing(const struct lang *l, const struct buffer *b, struct strlist *names)
{
    struct toks t = {NULL, 0, 0};
    struct strlist known = {NULL, 0, 0};
    for(int r = 0; r < buffer_nlines(b); r++) {
        int len, st = 0, dot;
        char name[512];
        const char *s = buffer_line(b, r, &len);
        if(java_name(s, len, "import", name, sizeof(name), &st) && (dot = last_index(name, '.')) >= 0)
            strlist_add(&known, name + dot + 1, strlen(name + dot + 1), 1);
    }
    toks_buffer(&t, l, b);
    for(int i = 1; i < t.n; i++) {
        if(tok_in(&t.a[i - 1], "class interface enum record"))
            strlist_add(&known, t.a[i].s, t.a[i].len, 1);
    }
    for(int i = 0; i < t.n; i++) {
        const struct tok *k = &t.a[i];
        if(k->s[0] >= 'A' && k->s[0] <= 'Z' && k->len < 200 && !lang_is_word(l, k->s, k->len)
           && (k->col == 0 || k->s[-1] != '.') && strlist_find(&known, k->s, k->len) < 0)
            strlist_add(names, k->s, k->len, 1);
    }
    toks_free(&t);
    strlist_free(&known);
}

static int c_use(const struct toks *t, int i, const struct lang *l)
{
    const struct tok *k = &t->a[i];
    if(k->len >= 200 || in_list(l->keywords, k->s, k->len) || directive(k) != 0)
        return 0;
    if(k->col > 0 && (k->s[-1] == '.' || (k->col > 1 && k->s[-1] == '>' && k->s[-2] == '-')))
        return 0;
    return k->next == '(' || after_tag(t, i) || (k->s[0] >= 'A' && k->s[0] <= 'Z')
        || (k->len > 2 && same(k->s + k->len - 2, "_t", 2))
        || tok_in(k, "stdin stdout stderr errno bool optarg optind opterr optopt");
}

struct reach {
    struct project *p;
    const struct lang *l;
    struct strlist sys;
    struct strlist seen;
    struct strlist known;
};

static void reach_line(struct reach *r, const char *s, int len)
{
    struct fbuf f = {NULL, 0, 0};
    struct toks t = {NULL, 0, 0};
    char name[512];
    const char *path;
    int local;
    if(!c_include(s, len, &local, name, sizeof(name)))
        return;
    if(!local) {
        char sys[520];
        snprintf(sys, sizeof(sys), "<%s>", name);
        strlist_add(&r->sys, sys, strlen(sys), 1);
        return;
    }
    path = find_project_file(r->p, name);
    if(path == NULL || strlist_find(&r->seen, path, strlen(path)) >= 0)
        return;
    strlist_add(&r->seen, path, strlen(path), 0);
    if(read_file(path, &f) == 0) {
        for(int i = 0, j; i < f.len; i = j + 1) {
            j = line_end(f.data, i, f.len);
            reach_line(r, f.data + i, j - i);
        }
        toks_text(&t, r->l, f.data, f.len);
        for(int i = 0; i < t.n; i++) {
            if(declares(&t, i) || (after_tag(&t, i) && t.a[i].next == ';'))
                strlist_add(&r->known, t.a[i].s, t.a[i].len, 0);
        }
    }
    toks_free(&t);
    free(f.data);
}

static int sys_provides(const struct strlist *sys, const char *map, int len, const char *name)
{
    struct mline m;
    char mod[200];
    for(int pos = 0; map_next(map, len, &pos, NULL, &m); ) {
        snprintf(mod, sizeof(mod), "<%.*s>", m.modlen, m.mod);
        if(strlist_find(sys, mod, strlen(mod)) >= 0 && names_match(&m, name, strlen(name), NULL))
            return 1;
    }
    return 0;
}

static void c_missing(struct project *p, const struct lang *l, const struct buffer *b, struct strlist *names)
{
    struct reach r = {p, l, {NULL, 0, 0}, {NULL, 0, 0}, {NULL, 0, 0}};
    struct toks t = {NULL, 0, 0};
    for(int row = 0; row < buffer_nlines(b); row++) {
        int len;
        const char *s = buffer_line(b, row, &len);
        reach_line(&r, s, len);
    }
    toks_buffer(&t, l, b);
    for(int i = 0; i < t.n; i++) {
        const struct tok *k = &t.a[i];
        char name[200];
        if(!k->body && (declares(&t, i) || (after_tag(&t, i) && k->next == ';')))
            strlist_add(&r.known, k->s, k->len, 0);
        if(!c_use(&t, i, l) || strlist_find(names, k->s, k->len) >= 0 || strlist_find(&r.known, k->s, k->len) >= 0)
            continue;
        copy_name(k->s, 0, k->len, name, sizeof(name));
        if(!sys_provides(&r.sys, c_map, sizeof(c_map) - 1, name) && !sys_provides(&r.sys, c_also, sizeof(c_also) - 1, name))
            strlist_add(names, name, k->len, 0);
    }
    toks_free(&t);
    strlist_free(&r.sys);
    strlist_free(&r.seen);
    strlist_free(&r.known);
}

static int any_in(const struct strlist *a, const struct strlist *b)
{
    for(int i = 0; i < a->n; i++) {
        if(strlist_find(b, a->a[i], strlen(a->a[i])) >= 0)
            return 1;
    }
    return 0;
}

void imports_add_missing(struct project *p, const struct lang *l, const char *cur_path, struct buffer *b,
                         const char *(*pick)(void *ctx, const char *name, const struct strlist *cand), void *ctx,
                         struct strlist *added, int *first)
{
    struct strlist names = {NULL, 0, 0}, todo = {NULL, 0, 0}, *cand;
    *first = -1;
    if(!imports_supported(l))
        return;
    if(is_lang(l, "java"))
        java_missing(l, b, &names);
    else
        c_missing(p, l, b, &names);
    cand = xcalloc(names.n + 1, sizeof(struct strlist));
    if(names.n > 0)
        find_candidates(p, l, cur_path, b, &names, cand);
    for(int i = 0; i < names.n; i++) {
        if(cand[i].n == 1)
            strlist_add(&todo, cand[i].a[0], strlen(cand[i].a[0]), 1);
    }
    for(int i = 0; i < names.n; i++) {
        const char *m = cand[i].n > 1 && !any_in(&cand[i], &todo) ? pick(ctx, names.a[i], &cand[i]) : NULL;
        if(m != NULL)
            strlist_add(&todo, m, strlen(m), 1);
    }
    buffer_group_begin(b);
    for(int i = 0; i < todo.n; i++) {
        int where = 0;
        if(add_module(b, l, todo.a[i], &where) != 0)
            continue;
        strlist_add(added, todo.a[i], strlen(todo.a[i]), 1);
        if(*first < 0 || where < *first)
            *first = where;
    }
    buffer_group_end(b);
    for(int i = 0; i < names.n; i++)
        strlist_free(&cand[i]);
    free(cand);
    strlist_free(&names);
    strlist_free(&todo);
}
