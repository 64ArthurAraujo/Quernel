/**
 * WARNING - Running this menuconfig from its own folder will not work because of the include path
 * run from the parent makefile (make menuconfig)
 */
#include <ctype.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_PATH "include/quernel/config.h"
#define MAX_LINES 2048
#define MAX_OPTS 512

/* ------------------------------------------------------------------ */
/* Dependencies: `opt` is only editable while `dep` is enabled.        */
/* If `dep` is off, `opt` is greyed out and saved as 0.                */
/* ------------------------------------------------------------------ */
static const struct
{
    const char *opt, *dep;
} deps[] = {
    {"QUER_QTEST_VERBOSE", "QUER_QTEST"},
};

typedef enum
{
    T_BOOL,
    T_INT,
    T_STR
} type_t;

typedef struct
{
    char name[64];
    char value[128];
    char desc[256];
    type_t type;
    int line;     /* index into lines[]            */
    int vstart;   /* column where the value starts */
    int vlen;     /* length of the original value  */
    int orig_val; /* for change tracking           */
    char orig[128];
} opt_t;

static char *lines[MAX_LINES];
static int nlines;
static opt_t opts[MAX_OPTS];
static int nopts;
static const char *path = DEFAULT_PATH;

/* ------------------------------------------------------------------ */
/* Parsing                                                             */
/* ------------------------------------------------------------------ */

static int is_number(const char *s)
{
    char *end;
    if (!*s)
        return 0;
    strtol(s, &end, 0);
    return *end == '\0';
}

static void parse_define(int idx)
{
    const char *l = lines[idx];
    const char *p = l;

    while (isspace((unsigned char)*p))
        p++;
    if (*p != '#')
        return;
    p++;
    while (isspace((unsigned char)*p))
        p++;
    if (strncmp(p, "define", 6) != 0 || !isspace((unsigned char)p[6]))
        return;
    p += 6;
    while (isspace((unsigned char)*p))
        p++;

    /* name */
    const char *ns = p;
    while (*p && !isspace((unsigned char)*p) && *p != '(')
        p++;
    size_t nl = (size_t)(p - ns);
    if (nl == 0 || nl >= sizeof(opts[0].name) || *p == '(')
        return;
    while (isspace((unsigned char)*p))
        p++;
    if (!*p || (p[0] == '/' && p[1] == '*'))
        return; /* include guard etc. */

    /* value */
    const char *vs = p;
    if (*p == '"')
    {
        p++;
        while (*p && *p != '"')
        {
            if (*p == '\\' && p[1])
                p++;
            p++;
        }
        if (*p == '"')
            p++;
    }
    else
    {
        while (*p && !isspace((unsigned char)*p) && !(p[0] == '/' && p[1] == '*'))
            p++;
    }
    size_t vl = (size_t)(p - vs);
    if (vl == 0 || vl >= sizeof(opts[0].value) || nopts >= MAX_OPTS)
        return;

    opt_t *o = &opts[nopts++];
    memset(o, 0, sizeof(*o));
    memcpy(o->name, ns, nl);
    memcpy(o->value, vs, vl);
    o->line = idx;
    o->vstart = (int)(vs - l);
    o->vlen = (int)vl;

    if (!strcmp(o->value, "0") || !strcmp(o->value, "1"))
        o->type = T_BOOL;
    else if (is_number(o->value))
        o->type = T_INT;
    else
        o->type = T_STR;

    /* description from trailing comment */
    const char *c = strstr(p, "/*");
    if (c)
    {
        c += 2;
        while (isspace((unsigned char)*c))
            c++;
        const char *e = strstr(c, "*/");
        size_t dl = e ? (size_t)(e - c) : strlen(c);
        while (dl && isspace((unsigned char)c[dl - 1]))
            dl--;
        if (dl >= sizeof(o->desc))
            dl = sizeof(o->desc) - 1;
        memcpy(o->desc, c, dl);
    }
    strcpy(o->orig, o->value);
}

static int load(void)
{
    FILE *f = fopen(path, "r");
    if (!f)
    {
        perror(path);
        return -1;
    }

    char buf[1024];
    while (nlines < MAX_LINES && fgets(buf, sizeof(buf), f))
    {
        buf[strcspn(buf, "\r\n")] = '\0';
        lines[nlines] = strdup(buf);
        parse_define(nlines);
        nlines++;
    }
    fclose(f);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Option helpers                                                      */
/* ------------------------------------------------------------------ */

static opt_t *find(const char *name)
{
    for (int i = 0; i < nopts; i++)
        if (!strcmp(opts[i].name, name))
            return &opts[i];
    return NULL;
}

static int is_on(const opt_t *o) { return strcmp(o->value, "0") != 0; }

static const char *dep_of(const opt_t *o)
{
    for (size_t i = 0; i < sizeof(deps) / sizeof(deps[0]); i++)
        if (!strcmp(deps[i].opt, o->name))
            return deps[i].dep;
    return NULL;
}

static int editable(const opt_t *o)
{
    const char *d = dep_of(o);
    if (!d)
        return 1;
    opt_t *p = find(d);
    return !p || (editable(p) && is_on(p));
}

static int modified(void)
{
    for (int i = 0; i < nopts; i++)
        if (strcmp(opts[i].value, opts[i].orig))
            return 1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Saving                                                              */
/* ------------------------------------------------------------------ */

static int save(void)
{
    char bak[512], tmp[512];
    snprintf(bak, sizeof(bak), "%s.old", path);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    /* disabled bool options are forced off, like Linux does */
    for (int i = 0; i < nopts; i++)
        if (opts[i].type == T_BOOL && !editable(&opts[i]))
            strcpy(opts[i].value, "0");

    FILE *f = fopen(tmp, "w");
    if (!f)
        return -1;

    for (int i = 0; i < nlines; i++)
    {
        opt_t *o = NULL;
        for (int j = 0; j < nopts; j++)
            if (opts[j].line == i)
            {
                o = &opts[j];
                break;
            }

        if (o)
            fprintf(f, "%.*s%s%s\n", o->vstart, lines[i], o->value,
                    lines[i] + o->vstart + o->vlen);
        else
            fprintf(f, "%s\n", lines[i]);
    }
    fclose(f);

    rename(path, bak); /* keep config.h.old */
    if (rename(tmp, path) != 0)
        return -1;
    return 0;
}

static void reload_after_save(void)
{
    for (int i = 0; i < nlines; i++)
        free(lines[i]);
    nlines = nopts = 0;
    load();
}

/* ------------------------------------------------------------------ */
/* UI                                                                  */
/* ------------------------------------------------------------------ */

enum
{
    C_TITLE = 1,
    C_SEL,
    C_HELP,
    C_DIM,
    C_MOD,
    C_BOX
};

static char status[160];

static void put_center(WINDOW *w, int y, const char *s)
{
    int W = getmaxx(w);
    mvwprintw(w, y, (W - (int)strlen(s)) / 2, "%s", s);
}

static int dialog_prompt(const char *title, char *buf, size_t sz)
{
    int H, W;
    getmaxyx(stdscr, H, W);
    int w = W < 64 ? W - 2 : 60, h = 6;
    WINDOW *d = newwin(h, w, (H - h) / 2, (W - w) / 2);
    keypad(d, TRUE);
    wbkgd(d, COLOR_PAIR(C_BOX));
    box(d, 0, 0);
    wattron(d, A_BOLD);
    mvwprintw(d, 0, 2, " %s ", title);
    wattroff(d, A_BOLD);
    mvwprintw(d, 4, 2, "Enter = accept   Esc = cancel");
    mvwprintw(d, 2, 2, "> ");
    wrefresh(d);

    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s", buf);
    int len = (int)strlen(tmp), ok = 0, maxlen = w - 6;
    if (maxlen > (int)sz - 1)
        maxlen = (int)sz - 1;

    curs_set(1);
    for (;;)
    {
        mvwprintw(d, 2, 4, "%-*s", w - 6, "");
        mvwprintw(d, 2, 4, "%s", tmp);
        wmove(d, 2, 4 + len);
        wrefresh(d);
        int ch = wgetch(d);
        if (ch == '\n' || ch == KEY_ENTER)
        {
            ok = 1;
            break;
        }
        if (ch == 27)
            break;
        if ((ch == KEY_BACKSPACE || ch == 127 || ch == 8) && len > 0)
            tmp[--len] = '\0';
        else if (ch >= 32 && ch < 127 && len < maxlen)
        {
            tmp[len++] = (char)ch;
            tmp[len] = '\0';
        }
    }
    curs_set(0);
    delwin(d);
    if (ok)
        snprintf(buf, sz, "%s", tmp);
    return ok;
}

/* returns 'y', 'n' or 'c' */
static int dialog_save_changes(void)
{
    int H, W;
    getmaxyx(stdscr, H, W);
    int w = 46, h = 6;
    WINDOW *d = newwin(h, w, (H - h) / 2, (W - w) / 2);
    wbkgd(d, COLOR_PAIR(C_BOX));
    box(d, 0, 0);
    put_center(d, 1, "Do you wish to save your changes?");
    put_center(d, 3, "<Y>es    <N>o    <C>ancel");
    wrefresh(d);
    int r;
    for (;;)
    {
        int ch = tolower(wgetch(d));
        if (ch == 'y' || ch == 'n' || ch == 'c')
        {
            r = ch;
            break;
        }
        if (ch == 27)
        {
            r = 'c';
            break;
        }
    }
    delwin(d);
    return r;
}

static void show_help(void)
{
    int H, W;
    getmaxyx(stdscr, H, W);
    int w = W < 66 ? W - 2 : 64, h = 15;
    WINDOW *d = newwin(h, w, (H - h) / 2, (W - w) / 2);
    wbkgd(d, COLOR_PAIR(C_BOX));
    box(d, 0, 0);
    wattron(d, A_BOLD);
    mvwprintw(d, 0, 2, " Help ");
    wattroff(d, A_BOLD);
    int y = 2;
    mvwprintw(d, y++, 3, "Up/Down, j/k   Move selection");
    mvwprintw(d, y++, 3, "PgUp/PgDn      Move by page");
    mvwprintw(d, y++, 3, "Home/End, g/G  Jump to first/last option");
    mvwprintw(d, y++, 3, "Space / Enter  Toggle bool, or edit int/string");
    mvwprintw(d, y++, 3, "y / n          Enable / disable a bool option");
    mvwprintw(d, y++, 3, "s              Save to %.*s", w - 20, path);
    mvwprintw(d, y++, 3, "q / Esc        Quit");
    y++;
    mvwprintw(d, y++, 3, "[*] enabled   [ ] disabled   (N) integer");
    mvwprintw(d, y++, 3, "\"...\" string   - - greyed = depends on a disabled option");
    put_center(d, h - 2, "Press any key");
    wrefresh(d);
    wgetch(d);
    delwin(d);
}

static void draw(int sel, int top, int rows)
{
    int H, W;
    getmaxyx(stdscr, H, W);
    erase();

    /* title */
    attron(COLOR_PAIR(C_TITLE) | A_BOLD);
    mvhline(0, 0, ' ', W);
    mvprintw(0, 1, "Quernel Menuconfig");
    attroff(COLOR_PAIR(C_TITLE) | A_BOLD);
    attron(A_DIM);
    mvprintw(1, 1, "%.*s%s", W - 12, path, modified() ? "  (modified)" : "");
    attroff(A_DIM);

    /* list frame */
    attron(COLOR_PAIR(C_BOX));
    for (int y = 2; y < 2 + rows + 2; y++)
        mvhline(y, 0, ' ', W);
    attroff(COLOR_PAIR(C_BOX));
    attron(COLOR_PAIR(C_BOX) | A_BOLD);
    mvprintw(2, 2, "Options");
    attroff(COLOR_PAIR(C_BOX) | A_BOLD);

    for (int r = 0; r < rows; r++)
    {
        int i = top + r;
        if (i >= nopts)
            break;
        opt_t *o = &opts[i];
        int ed = editable(o);
        int changed = strcmp(o->value, o->orig) != 0;
        char line[300];

        switch (o->type)
        {
        case T_BOOL:
            snprintf(line, sizeof(line), "[%c] %s", is_on(o) && ed ? '*' : ' ', o->name);
            break;
        case T_INT:
            snprintf(line, sizeof(line), "(%s) %s", o->value, o->name);
            break;
        default:
            snprintf(line, sizeof(line), "%s = %s", o->name, o->value);
            break;
        }

        int y = 3 + r;
        int attr = COLOR_PAIR(C_BOX);
        if (!ed)
            attr = COLOR_PAIR(C_DIM) | A_DIM;
        if (i == sel)
            attr = COLOR_PAIR(C_SEL) | A_BOLD;

        attron(attr);
        mvhline(y, 2, ' ', W - 4);
        mvprintw(y, 3, "%.*s", W - 8, line);
        if (changed)
            mvprintw(y, W - 4, "*");
        attroff(attr);
    }

    if (nopts > rows)
    {
        mvprintw(2, W - 12, "%3d/%-3d", sel + 1, nopts);
    }

    /* description pane */
    int dy = 3 + rows;
    mvhline(dy, 0, ACS_HLINE, W);
    mvprintw(dy, 2, " Help ");
    if (nopts)
    {
        opt_t *o = &opts[sel];
        mvprintw(dy + 1, 2, "%s", o->name);
        attron(A_DIM);
        printw("  [%s]", o->type == T_BOOL ? "bool" : o->type == T_INT ? "int"
                                                                       : "string");
        attroff(A_DIM);
        mvprintw(dy + 2, 2, "%.*s", W - 4, o->desc[0] ? o->desc : "(no description)");
        const char *d = dep_of(o);
        if (d)
            mvprintw(dy + 3, 2, "Depends on: %s%s", d, editable(o) ? "" : "  (currently disabled)");
    }

    /* footer */
    attron(COLOR_PAIR(C_HELP));
    mvhline(H - 1, 0, ' ', W);
    mvprintw(H - 1, 1, "%s", status[0] ? status : "[Space] toggle  [y/n] set  [s] save  [?] help  [q] quit");
    attroff(COLOR_PAIR(C_HELP));
    refresh();
}

static void toggle(opt_t *o)
{
    char buf[128];

    if (!editable(o))
    {
        snprintf(status, sizeof(status), "%s is disabled: enable %s first.", o->name, dep_of(o));
        return;
    }
    if (o->type == T_BOOL)
    {
        strcpy(o->value, is_on(o) ? "0" : "1");
        return;
    }

    snprintf(buf, sizeof(buf), "%s", o->value);
    if (o->type == T_STR)
    { /* edit without quotes */
        size_t n = strlen(buf);
        if (n >= 2 && buf[0] == '"')
        {
            memmove(buf, buf + 1, n - 2);
            buf[n - 2] = '\0';
        }
    }
    if (!dialog_prompt(o->name, buf, sizeof(buf) - 2))
        return;

    if (o->type == T_INT)
    {
        if (!is_number(buf))
        {
            snprintf(status, sizeof(status), "'%s' is not a valid integer.", buf);
            return;
        }
        snprintf(o->value, sizeof(o->value), "%s", buf);
    }
    else
    {
        snprintf(o->value, sizeof(o->value), "\"%s\"", buf);
    }
}

static void set_bool(opt_t *o, int on)
{
    if (o->type != T_BOOL)
        return;
    if (!editable(o))
    {
        snprintf(status, sizeof(status), "%s is disabled: enable %s first.", o->name, dep_of(o));
        return;
    }
    strcpy(o->value, on ? "1" : "0");
}

int main(int argc, char **argv)
{
    if (argc > 1)
        path = argv[1];
    if (load() != 0)
        return 1;
    if (nopts == 0)
    {
        fprintf(stderr, "%s: no options found\n", path);
        return 1;
    }

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    set_escdelay(25);
    if (has_colors())
    {
        start_color();
        use_default_colors();
        init_pair(C_TITLE, COLOR_WHITE, COLOR_BLUE);
        init_pair(C_SEL, COLOR_BLACK, COLOR_CYAN);
        init_pair(C_HELP, COLOR_BLACK, COLOR_WHITE);
        init_pair(C_DIM, COLOR_WHITE, -1);
        init_pair(C_MOD, COLOR_YELLOW, -1);
        init_pair(C_BOX, COLOR_WHITE, -1);
    }

    int sel = 0, top = 0, done = 0, saved = 0;

    while (!done)
    {
        int H = getmaxy(stdscr);
        int rows = H - 3 - 5; /* title(3) + help pane + footer */
        if (rows < 3)
            rows = 3;
        if (sel < top)
            top = sel;
        if (sel >= top + rows)
            top = sel - rows + 1;

        draw(sel, top, rows);
        status[0] = '\0';

        int ch = getch();
        switch (ch)
        {
        case KEY_UP:
        case 'k':
            if (sel > 0)
                sel--;
            break;
        case KEY_DOWN:
        case 'j':
            if (sel < nopts - 1)
                sel++;
            break;
        case KEY_PPAGE:
            sel -= rows;
            if (sel < 0)
                sel = 0;
            break;
        case KEY_NPAGE:
            sel += rows;
            if (sel >= nopts)
                sel = nopts - 1;
            break;
        case KEY_HOME:
        case 'g':
            sel = 0;
            break;
        case KEY_END:
        case 'G':
            sel = nopts - 1;
            break;
        case ' ':
        case '\n':
        case KEY_ENTER:
            toggle(&opts[sel]);
            break;
        case 'y':
        case 'Y':
            set_bool(&opts[sel], 1);
            break;
        case 'n':
        case 'N':
            set_bool(&opts[sel], 0);
            break;
        case '?':
        case 'h':
            show_help();
            break;
        case 's':
        case 'S':
            if (save() == 0)
            {
                reload_after_save();
                saved = 1;
                snprintf(status, sizeof(status), "Configuration saved to %s (backup: %s.old)", path, path);
            }
            else
            {
                snprintf(status, sizeof(status), "ERROR: could not write %s", path);
            }
            break;
        case 'q':
        case 'Q':
        case 27:
            if (modified())
            {
                int r = dialog_save_changes();
                if (r == 'c')
                    break;
                if (r == 'y')
                {
                    if (save() != 0)
                    {
                        snprintf(status, sizeof(status), "ERROR: could not write %s", path);
                        break;
                    }
                    saved = 1;
                }
            }
            done = 1;
            break;
        case KEY_RESIZE:
            break;
        }
    }

    endwin();
    if (saved)
        printf("Configuration written to %s\n", path);
    else
        printf("No changes saved.\n");
    return 0;
}