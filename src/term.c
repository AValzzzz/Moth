#include <stdio.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include "term.h"

static struct termios orig;
static int raw_on;
static struct mouse last_mouse;

static const char modes_on[] = "\x1b[?1049h\x1b[?2004h\x1b[?1002h\x1b[?1006h\x1b[>1u";
static const char modes_off[] = "\x1b[<u\x1b[?1006l\x1b[?1002l\x1b[?2004l\x1b[?1049l\x1b[?25h\x1b[0m";

int term_enable_raw(void)
{
    struct termios t;
    if(tcgetattr(STDIN_FILENO, &orig) < 0)
        return -1;
    t = orig;
    t.c_iflag &= ~(IXON | ICRNL);
    t.c_oflag &= ~OPOST;
    t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 1;
    if(tcsetattr(STDIN_FILENO, TCSAFLUSH, &t) < 0)
        return -1;
    raw_on = 1;
    return write_all(STDOUT_FILENO, modes_on, sizeof(modes_on) - 1);
}

void term_disable_raw(void)
{
    if(!raw_on)
        return;
    write_all(STDOUT_FILENO, modes_off, sizeof(modes_off) - 1);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig);
    raw_on = 0;
}

void die(const char *msg)
{
    term_disable_raw();
    fprintf(stderr, "oki: %s\n", msg);
    abort();
}

int term_size(int *rows, int *cols)
{
    struct winsize ws;
    if(ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) < 0 || ws.ws_row == 0 || ws.ws_col == 0)
        return -1;
    *rows = ws.ws_row;
    *cols = ws.ws_col;
    return 0;
}

static int getb(void)
{
    unsigned char c;
    return read(STDIN_FILENO, &c, 1) == 1 ? c : -1;
}

static struct key plain(int c)
{
    struct key k = {KEY_NONE, 0};
    int n, cp;
    if(c == 13) {
        k.code = KEY_ENTER;
    } else if(c == 9) {
        k.code = KEY_TAB;
    } else if(c == 127 || c == 8) {
        k.code = KEY_BACKSPACE;
    } else if(c < 32) {
        k.code = c + (c >= 1 && c <= 26 ? 96 : 64);
        k.mods = MOD_CTRL;
    } else if((n = utf8_start(c, &cp)) >= 0) {
        for(int i = 0; i < n && cp >= 0; i++) {
            int d = getb();
            cp = d < 0 || !is_cont(d) ? -1 : cp << 6 | (d & 0x3F);
        }
        if(cp >= 0)
            k.code = cp;
    }
    return k;
}

static int arrow(int f)
{
    switch(f) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    case 'H': return KEY_HOME;
    case 'F': return KEY_END;
    default: return KEY_NONE;
    }
}

static struct key read_paste(struct fbuf *paste)
{
    struct key k = {KEY_PASTE, 0};
    int m = 0, c;
    paste->len = 0;
    while(m < 6 && (c = getb()) >= 0) {
        char ch = c;
        fbuf_put(paste, &ch, 1);
        m = c == "\x1b[201~"[m] ? m + 1 : c == 27;
    }
    if(m == 6)
        paste->len -= 6;
    return k;
}

static struct key mouse_key(const int p[3], int down)
{
    struct key k = {KEY_MOUSE, 0};
    int b = p[0];
    k.mods = (b & 4 ? MOD_SHIFT : 0) | (b & 8 ? MOD_ALT : 0) | (b & 16 ? MOD_CTRL : 0);
    last_mouse.x = p[1] - 1;
    last_mouse.y = p[2] - 1;
    last_mouse.btn = b & 67;
    last_mouse.drag = (b & 32) != 0;
    last_mouse.down = down;
    return k;
}

struct mouse term_mouse(void) { return last_mouse; }

static struct key coded(int code, int mods)
{
    static const char pad[] = "0123456789./*-+";
    static const int pad_keys[] = {KEY_ENTER, '=', ',', KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_PGUP, KEY_PGDN,
                                   KEY_HOME, KEY_END, KEY_INSERT, KEY_DELETE};
    enum { PAD = 57399, PAD_KEYS = PAD + sizeof(pad) - 1, PAD_END = PAD_KEYS + sizeof(pad_keys) / sizeof(int) };
    struct key k = {KEY_NONE, mods & 7};
    if(mods & 56)
        return k;
    if(code == 27)
        k.code = KEY_ESC;
    else if(code == 13 || code == 9 || code == 127)
        k.code = plain(code).code;
    else if(code >= PAD && code < PAD_KEYS)
        k.code = pad[code - PAD];
    else if(code >= PAD_KEYS && code < PAD_END)
        k.code = pad_keys[code - PAD_KEYS];
    else if(code >= 32 && code < KEY_NONE && (code < 0xE000 || code > 0xF8FF))
        k.code = code;
    return k;
}

static struct key csi(struct fbuf *paste)
{
    struct key k = {KEY_NONE, 0};
    int p[3] = {0, 0, 0}, idx = 0, lt = 0, c;
    while((c = getb()) >= 0x20 && c <= 0x3F) {
        if(c == ';')
            idx++;
        else if(c == '<')
            lt = 1;
        else if(c >= '0' && c <= '9' && idx < 3)
            p[idx] = p[idx] * 10 + c - '0';
    }
    if(c < 0)
        return k;
    if(lt && (c == 'M' || c == 'm'))
        return mouse_key(p, c == 'M');
    if(p[1] > 1)
        k.mods = (p[1] - 1) & 7;
    if(c == '~') {
        switch(p[0]) {
        case 1: case 7: k.code = KEY_HOME; break;
        case 2: k.code = KEY_INSERT; break;
        case 3: k.code = KEY_DELETE; break;
        case 4: case 8: k.code = KEY_END; break;
        case 5: k.code = KEY_PGUP; break;
        case 6: k.code = KEY_PGDN; break;
        case 200: return read_paste(paste);
        }
    } else if(c == 'u') {
        k = coded(p[0], p[1] > 0 ? p[1] - 1 : 0);
    } else {
        k.code = arrow(c);
    }
    return k;
}

struct key term_read_key(struct fbuf *paste)
{
    struct key k = {KEY_NONE, 0};
    int c = getb();
    if(c < 0)
        return k;
    if(c != 27)
        return plain(c);
    c = getb();
    if(c == '[')
        return csi(paste);
    if(c == 'O') {
        k.code = arrow(getb());
    } else if(c < 0 || c == 27) {
        k.code = KEY_ESC;
        k.mods = c == 27 ? MOD_ALT : 0;
    } else {
        k = plain(c);
        k.mods |= MOD_ALT;
    }
    return k;
}

void term_flush(struct fbuf *f)
{
    if(fbuf_flush(f, STDOUT_FILENO) < 0)
        die("write failed");
}

void term_hide_cursor(struct fbuf *f) { fbuf_puts(f, "\x1b[?25l"); }
void term_show_cursor(struct fbuf *f) { fbuf_puts(f, "\x1b[?25h"); }
void term_clear_line(struct fbuf *f) { fbuf_puts(f, "\x1b[K"); }

void term_move(struct fbuf *f, int row, int col)
{
    char s[32];
    int n = snprintf(s, sizeof(s), "\x1b[%d;%dH", row + 1, col + 1);
    fbuf_put(f, s, n);
}

void term_sgr(struct fbuf *f, const char *params)
{
    fbuf_puts(f, "\x1b[");
    fbuf_puts(f, params);
    fbuf_puts(f, "m");
}

void term_copy(struct fbuf *f, const char *s, int n)
{
    static const char tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    fbuf_puts(f, "\x1b]52;c;");
    for(int i = 0; i < n; i += 3) {
        unsigned int v = (unsigned char)s[i] << 16;
        char q[4];
        if(i + 1 < n)
            v |= (unsigned char)s[i + 1] << 8;
        if(i + 2 < n)
            v |= (unsigned char)s[i + 2];
        q[0] = tab[v >> 18];
        q[1] = tab[(v >> 12) & 63];
        q[2] = i + 1 < n ? tab[(v >> 6) & 63] : '=';
        q[3] = i + 2 < n ? tab[v & 63] : '=';
        fbuf_put(f, q, 4);
    }
    fbuf_puts(f, "\x1b\\");
}
