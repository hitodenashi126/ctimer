/*
 * timer.c - count up / count down timer with ncurses
 *
 * Build:  gcc -Wall -Wextra -o timer timer.c -lncurses -lm
 *
 * Usage:
 *   ./timer                    interactive menu (no arguments)
 *   ./timer -t up              stopwatch (count up)
 *   ./timer -t down -d 25:00   countdown from 25 minutes
 *   ./timer -d 90              countdown from 90 seconds (-t down implied)
 *   ./timer -t down            asks for the duration in the UI
 *
 * Duration formats: 90 | 5:00 | 1:30:00 | 1h30m | 45s
 * Keys: SPACE pause/resume, r reset, q quit
 */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <getopt.h>
#include <math.h>
#include <ncurses.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define MAX_SECS 359999L /* 99:59:59 */

typedef enum { COUNT_UP, COUNT_DOWN } Mode;

enum { C_RUN = 1, C_DONE, C_PAUSE, C_TITLE };

/* 3x5 pixel font: digits 0-9 and ':' (index 10) */
static const char *GLYPH[11][5] = {
    {"111", "101", "101", "101", "111"}, {"010", "110", "010", "010", "111"},
    {"111", "001", "111", "100", "111"}, {"111", "001", "111", "001", "111"},
    {"101", "101", "111", "001", "001"}, {"111", "100", "111", "001", "111"},
    {"111", "100", "111", "101", "111"}, {"111", "001", "001", "001", "001"},
    {"111", "101", "111", "101", "111"}, {"111", "101", "111", "001", "111"},
    {"0", "1", "0", "1", "0"},
};

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* ---------- duration parsing ---------- */

/* Returns seconds (1..MAX_SECS) or -1 on error. */
static long parse_duration(const char *s) {
    char buf[64];
    long total = 0;
    strncpy(buf, s, sizeof buf - 1);
    buf[sizeof buf - 1] = '\0';

    if (strchr(buf, ':')) {
        char *save, *tok;
        int n = 0;
        for (tok = strtok_r(buf, ":", &save); tok; tok = strtok_r(NULL, ":", &save)) {
            char *end;
            long v = strtol(tok, &end, 10);
            if (n == 3 || end == tok || *end || v < 0) return -1;
            total = total * 60 + v;
            n++;
        }
    } else {
        char *p = buf;
        bool any = false;
        while (*p) {
            char *end;
            long v;
            if (isspace((unsigned char)*p)) { p++; continue; }
            v = strtol(p, &end, 10);
            if (end == p || v < 0) return -1;
            any = true;
            while (isspace((unsigned char)*end)) end++;
            switch (tolower((unsigned char)*end)) {
            case 'h': total += v * 3600; end++; break;
            case 'm': total += v * 60; end++; break;
            case 's': total += v; end++; break;
            case '\0': total += v; break;
            default: return -1;
            }
            p = end;
        }
        if (!any) return -1;
    }
    return (total <= 0 || total > MAX_SECS) ? -1 : total;
}

/* ---------- drawing ---------- */

static int glyph_index(char c) { return c == ':' ? 10 : c - '0'; }
static int glyph_w(int g) { return g == 10 ? 1 : 3; }

static int big_width(const char *text) {
    int w = 0;
    size_t n = strlen(text);
    for (size_t i = 0; i < n; i++)
        w += glyph_w(glyph_index(text[i])) * 2 + (i + 1 < n ? 2 : 0);
    return w;
}

static void center(int y, const char *s, int attr) {
    int x = (COLS - (int)strlen(s)) / 2;
    attron(attr);
    mvaddstr(y, x < 0 ? 0 : x, s);
    attroff(attr);
}

static void draw_big(int y, const char *text, int attr) {
    int w = big_width(text);
    if (w > COLS || LINES < 11) { /* terminal too small: plain text */
        center(LINES / 2, text, attr | A_BOLD);
        return;
    }
    int x = (COLS - w) / 2;
    attron(attr | A_REVERSE);
    for (size_t i = 0; text[i]; i++) {
        int g = glyph_index(text[i]), gw = glyph_w(g);
        for (int r = 0; r < 5; r++)
            for (int c = 0; c < gw; c++)
                if (GLYPH[g][r][c] == '1') mvaddstr(y + r, x + c * 2, "  ");
        x += gw * 2 + 2;
    }
    attroff(attr | A_REVERSE);
}

static void fmt_time(long s, char *out, size_t n) {
    snprintf(out, n, "%02ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
}

/* ---------- screens ---------- */

static void run_timer(Mode mode, long total) {
    double elapsed = 0, last = now_s();
    bool paused = false, done = false;
    char text[16];

    timeout(100);
    for (;;) {
        double t = now_s();
        long shown;
        int pair;

        if (!paused && !done) elapsed += t - last;
        last = t;

        if (mode == COUNT_UP) {
            shown = (long)elapsed;
            if (shown > MAX_SECS) shown = MAX_SECS;
        } else {
            double rem = total - elapsed;
            if (rem <= 0) {
                rem = 0;
                if (!done) { done = true; beep(); flash(); }
            }
            shown = (long)ceil(rem);
        }

        pair = done ? C_DONE : paused ? C_PAUSE : C_RUN;
        fmt_time(shown, text, sizeof text);

        erase();
        center(LINES / 2 - 5, mode == COUNT_UP ? "COUNT UP" : "COUNT DOWN",
               COLOR_PAIR(C_TITLE) | A_BOLD);
        if (!done || ((long)(t * 2) % 2 == 0)) /* blink when finished */
            draw_big(LINES / 2 - 2, text, COLOR_PAIR(pair));
        if (done)
            center(LINES / 2 + 4, "TIME'S UP!", COLOR_PAIR(C_DONE) | A_BOLD);
        else if (paused)
            center(LINES / 2 + 4, "PAUSED", COLOR_PAIR(C_PAUSE) | A_BOLD);
        center(LINES - 1, "[space] pause/resume   [r] reset   [q] quit", A_DIM);
        refresh();

        switch (getch()) {
        case 'q': case 'Q': return;
        case ' ': if (!done) paused = !paused; break;
        case 'r': case 'R':
            elapsed = 0; done = false; paused = false; last = now_s();
            break;
        }
    }
}

/* returns 0 on selection, -1 on quit */
static int menu_mode(Mode *m) {
    static const char *items[] = {"Count up   (stopwatch)", "Count down (timer)"};
    int sel = 0;

    timeout(-1);
    for (;;) {
        erase();
        center(LINES / 2 - 4, "T I M E R", COLOR_PAIR(C_TITLE) | A_BOLD);
        center(LINES / 2 - 2, "Choose timer type:", A_NORMAL);
        for (int i = 0; i < 2; i++)
            center(LINES / 2 + i, items[i], i == sel ? A_REVERSE | A_BOLD : A_NORMAL);
        center(LINES - 1, "[up/down] move   [enter] select   [q] quit", A_DIM);
        refresh();

        switch (getch()) {
        case KEY_UP: case 'k': sel = 0; break;
        case KEY_DOWN: case 'j': sel = 1; break;
        case '1': *m = COUNT_UP; return 0;
        case '2': *m = COUNT_DOWN; return 0;
        case '\n': case KEY_ENTER:
            *m = sel ? COUNT_DOWN : COUNT_UP;
            return 0;
        case 'q': case 'Q': return -1;
        }
    }
}

/* returns seconds, or -1 if the user cancelled (empty input) */
static long prompt_duration(void) {
    char buf[64];
    const char *err = NULL;
    const char *label = "Duration (e.g. 25:00, 90, 1h30m): ";

    timeout(-1);
    for (;;) {
        int x = (COLS - (int)strlen(label) - 12) / 2;
        if (x < 0) x = 0;
        erase();
        center(LINES / 2 - 3, "COUNT DOWN", COLOR_PAIR(C_TITLE) | A_BOLD);
        mvaddstr(LINES / 2, x, label);
        if (err) center(LINES / 2 + 2, err, COLOR_PAIR(C_DONE));
        center(LINES - 1, "[enter] start   (empty = quit)", A_DIM);
        move(LINES / 2, x + (int)strlen(label));
        refresh();

        echo();
        curs_set(1);
        getnstr(buf, sizeof buf - 1);
        noecho();
        curs_set(0);

        if (buf[0] == '\0') return -1;
        long v = parse_duration(buf);
        if (v > 0) return v;
        err = "Invalid duration (1s to 99:59:59)";
    }
}

/* ---------- main ---------- */

static void usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s [-t up|down] [-d DURATION]\n"
            "  -t, --type up|down     timer type: count up or count down\n"
            "  -d, --duration TIME    countdown length: 90, 5:00, 1:30:00, 1h30m\n"
            "  -h, --help             show this help\n"
            "With no arguments an interactive menu is shown.\n",
            prog);
}

int main(int argc, char **argv) {
    static const struct option opts[] = {{"type", required_argument, NULL, 't'},
                                         {"duration", required_argument, NULL, 'd'},
                                         {"help", no_argument, NULL, 'h'},
                                         {NULL, 0, NULL, 0}};
    Mode mode = COUNT_UP;
    bool have_mode = false;
    long total = 0;
    int c;

    while ((c = getopt_long(argc, argv, "t:d:h", opts, NULL)) != -1) {
        switch (c) {
        case 't':
            if (!strcasecmp(optarg, "up") || !strcasecmp(optarg, "u")) mode = COUNT_UP;
            else if (!strcasecmp(optarg, "down") || !strcasecmp(optarg, "d")) mode = COUNT_DOWN;
            else { fprintf(stderr, "Invalid type '%s' (use up or down)\n", optarg); usage(argv[0]); return 1; }
            have_mode = true;
            break;
        case 'd':
            total = parse_duration(optarg);
            if (total < 0) { fprintf(stderr, "Invalid duration '%s'\n", optarg); return 1; }
            break;
        case 'h': usage(argv[0]); return 0;
        default: usage(argv[0]); return 1;
        }
    }
    if (optind < argc) { usage(argv[0]); return 1; }

    bool interactive = (argc == 1);
    if (!have_mode && total > 0) mode = COUNT_DOWN;

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(C_RUN, COLOR_GREEN, -1);
        init_pair(C_DONE, COLOR_RED, -1);
        init_pair(C_PAUSE, COLOR_YELLOW, -1);
        init_pair(C_TITLE, COLOR_CYAN, -1);
    }

    if (interactive && menu_mode(&mode) < 0) goto out;
    if (mode == COUNT_DOWN && total == 0) {
        total = prompt_duration();
        if (total < 0) goto out;
    }
    run_timer(mode, total);

out:
    endwin();
    return 0;
}
