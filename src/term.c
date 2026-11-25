#include <stdio.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include "term.h"

static struct termios orig;
static int raw_on;

static const char modes_on[] = "\x1b[?1049h";
static const char modes_off[] = "\x1b[?1049l\x1b[?25h\x1b[0m";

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
