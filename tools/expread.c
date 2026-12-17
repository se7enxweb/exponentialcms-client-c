/*
 * expread - a curses reader for an Exponential installation (libexponentialcms).
 *
 *   expread [-k] <url> [location]        (location defaults to 2, the content root)
 *
 * The screen lists the children of a location. Up/Down (or k/j), PgUp/PgDn, Home/End move; Enter reads the item
 * (its class, address and its string and rich text fields, wrapped to the screen); in the text, Up/Down/PgUp/PgDn
 * scroll, Right or c opens the item's children and Left, Backspace or q goes back to the list. Left or Backspace in
 * the list goes up to the parent list; q leaves. Text is UTF-8 (link with ncursesw where there is a choice). The
 * same reader as EXPREAD of the DOS client, on curses. See expread(1).
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <curses.h>

#include "exponential/exp_client.h"

#define MAX_DEPTH 64
#define MAX_LINES 4000

static ExpClient *client;
static const char *site;

/* ------------------------------------------------------------------ screen */

/* The bytes of the first cols characters of UTF-8 text (one column per character). */
static int fit(const char *text, int cols)
{
    const unsigned char *p = (const unsigned char *) text;
    int chars = 0;

    while (*p != '\0') {
        if ((*p & 0xC0) != 0x80) {
            if (chars == cols) {
                break;
            }
            chars++;
        }
        p++;
    }
    return (int) ((const char *) p - text);
}

static void line_at(int row, int attr, const char *text)
{
    int cols = COLS;

    move(row, 0);
    clrtoeol();
    if (attr != 0) {
        attron(attr);
    }
    if (attr & A_REVERSE) {
        int i;
        for (i = 0; i < cols; i++) {
            mvaddch(row, i, ' ');
        }
    }
    mvaddnstr(row, 0, (char *) (text != NULL ? text : ""), fit(text != NULL ? text : "", cols - 1));   /* X/Open curses: char * */
    if (attr != 0) {
        attroff(attr);
    }
}

static void bars(const char *title, const char *help)
{
    line_at(0, A_REVERSE | A_BOLD, title);
    line_at(LINES - 1, A_REVERSE, help);
}

static void status(const char *text)
{
    line_at(LINES - 2, A_DIM, text);
    refresh();
}

/* ------------------------------------------------------------------ the text of an item */

typedef struct {
    char *lines[MAX_LINES];
    int count;
} Lines;

static void lines_free(Lines *l)
{
    int i;

    for (i = 0; i < l->count; i++) {
        free(l->lines[i]);
    }
    l->count = 0;
}

static void lines_add(Lines *l, const char *text, int len)
{
    char *s;

    if (l->count >= MAX_LINES || (s = (char *) malloc((size_t) len + 1)) == NULL) {
        return;
    }
    memcpy(s, text, (size_t) len);
    s[len] = '\0';
    l->lines[l->count++] = s;
}

/* Wraps UTF-8 text to width characters at spaces; a newline ends a line. */
static void wrap(Lines *l, const char *text, int width)
{
    const char *p = text, *start, *space;
    int n;

    while (*p != '\0') {
        start = p;
        space = NULL;
        n = 0;
        while (*p != '\0' && *p != '\n' && n < width) {
            if (*p == ' ') {
                space = p;
            }
            if ((*(const unsigned char *) p & 0xC0) != 0x80 && *p != '\r') {
                n++;
            }
            p++;
        }
        while ((*(const unsigned char *) p & 0xC0) == 0x80) {
            p++;   /* never split a character */
        }
        if (*p != '\0' && *p != '\n' && space != NULL) {
            p = space + 1;   /* break at the last space */
            lines_add(l, start, (int) (space - start));
        } else {
            lines_add(l, start, (int) (p - start));
            if (*p == '\n') {
                p++;
            }
        }
    }
}

static void item_text(const ExpContent *c, Lines *l, int width)
{
    const ExpJson *f;
    const char *s;
    char head[200];

    sprintf(head, "%.60s, content %ld, location %ld", c->class_name != NULL ? c->class_name : "", c->id,
            c->location != NULL ? c->location->id : c->main_location_id);
    wrap(l, head, width);
    if (c->url != NULL) {
        wrap(l, c->url, width);
    }
    for (f = c->fields != NULL ? c->fields->child : NULL; f != NULL; f = f->next) {
        s = NULL;
        if (f->type == EXP_JSON_STRING) {
            s = f->string;
        } else if (f->type == EXP_JSON_OBJECT) {
            s = exp_json_string(exp_json_get(f, "text"), NULL);   /* a rich text field */
        }
        if (s == NULL || s[0] == '\0') {
            continue;
        }
        lines_add(l, "", 0);
        sprintf(head, "[%.60s]", f->key);
        lines_add(l, head, (int) strlen(head));
        wrap(l, s, width);
    }
}

/* Shows the item; returns 1 when its children are wanted, 0 to go back to the list, -1 to quit. */
static int read_item(const ExpContent *c)
{
    static Lines l;
    int top = 0, i, k, rows, result = 0;
    char title[300];

    l.count = 0;
    item_text(c, &l, COLS > 4 ? COLS - 2 : 2);
    sprintf(title, " %.250s", c->name != NULL ? c->name : "");
    for (;;) {
        rows = LINES - 2;
        erase();
        bars(title, " Up/Down PgUp/PgDn scroll   Right/c children   Left/q back   Q quit");
        for (i = 0; i < rows && top + i < l.count; i++) {
            move(1 + i, 1);
            addnstr(l.lines[top + i], fit(l.lines[top + i], COLS - 2));
        }
        refresh();
        k = getch();
        if ((k == KEY_UP || k == 'k') && top > 0) {
            top--;
        } else if ((k == KEY_DOWN || k == 'j') && top + rows < l.count) {
            top++;
        } else if (k == KEY_PPAGE) {
            top = top > rows ? top - rows : 0;
        } else if ((k == KEY_NPAGE || k == ' ') && top + rows < l.count) {
            top += rows;
        } else if (k == KEY_HOME) {
            top = 0;
        } else if (k == KEY_RIGHT || k == 'c' || k == '\n' || k == KEY_ENTER) {
            result = 1;
            break;
        } else if (k == KEY_LEFT || k == KEY_BACKSPACE || k == 127 || k == 8 || k == 'q' || k == 27) {
            result = 0;
            break;
        } else if (k == 'Q') {
            result = -1;
            break;
        }
    }
    lines_free(&l);
    return result;
}

/* ------------------------------------------------------------------ the list */

static ExpContentPage *load(long location)
{
    char message[300];
    ExpContentPage *page;

    sprintf(message, " Loading location %ld from %.200s ...", location, site);
    status(message);
    page = exp_list_children(client, location, NULL, NULL, 200, EXP_UNSET, NULL, NULL, NULL, NULL, EXP_UNSET, NULL);
    if (page == NULL) {
        sprintf(message, " %.250s", exp_client_error(client));
        status(message);
    }
    return page;
}

static void draw_list(const ExpContentPage *page, long location, int top, int sel, int depth)
{
    char title[400], row[600], name[400];
    int i, rows = LINES - 4, name_cols = COLS - 26;
    long n;

    if (name_cols < 10) {
        name_cols = 10;
    }
    erase();
    sprintf(title, " expread %s   %.200s   location %ld", EXP_CLIENT_VERSION, site, location);
    bars(title, depth > 1 ? " Up/Down move   Enter read   Left/Backspace up   q quit"
                          : " Up/Down move   Enter read   q quit");
    for (i = 0; i < rows; i++) {
        n = top + i;
        if (n < page->items_count) {
            const ExpContent *c = page->items[n];
            const char *nm = c->name != NULL ? c->name : "";
            int b = fit(nm, name_cols), pad = name_cols - (int) 0;
            int chars = 0, j;
            for (j = 0; j < b; j++) {
                if ((((const unsigned char *) nm)[j] & 0xC0) != 0x80) {
                    chars++;
                }
            }
            pad = name_cols - chars;
            memcpy(name, nm, (size_t) b);
            name[b] = '\0';
            sprintf(row, " %s%*s %-16.16s %6ld", name, pad, "", c->class_identifier != NULL ? c->class_identifier : "",
                    c->location != NULL ? c->location->id : c->main_location_id);
            line_at(2 + i, n == sel ? A_REVERSE : 0, row);
        }
    }
    sprintf(row, " %ld of %ld children", page->items_count, page->total);
    status(row);
}

static void finish(void)
{
    endwin();
}

int main(int argc, char **argv)
{
    long history[MAX_DEPTH];
    int depth = 1, top = 0, sel = 0, k, r, rows, verify = 1;
    ExpContentPage *page, *below;
    const ExpContent *c;

    if (argc > 1 && strcmp(argv[1], "-k") == 0) {
        verify = 0;
        argc--;
        argv++;
    }
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "expread %s - usage: expread [-k] <url> [location]\n", EXP_CLIENT_VERSION);
        return 2;
    }
    setlocale(LC_ALL, "");
    if (!exp_net_open()) {
        fprintf(stderr, "expread: %s\n", exp_net_error());
        return 1;
    }
    client = exp_client_new(argv[1]);
    if (client == NULL) {
        fprintf(stderr, "expread: not an http:// or https:// address: %s\n", argv[1]);
        return 2;
    }
    exp_client_set_verify(client, verify);
    if (getenv("EXP_API_KEY") != NULL) {
        exp_client_set_api_key(client, getenv("EXP_API_KEY"));
    }
    if (getenv("EXP_SITEACCESS") != NULL) {
        exp_client_set_siteaccess(client, getenv("EXP_SITEACCESS"));
    }
    site = argv[1];
    history[0] = argc > 2 ? atol(argv[2]) : 2;

    initscr();
    atexit(finish);
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    page = load(history[0]);
    if (page == NULL) {
        endwin();
        fprintf(stderr, "expread: %s\n", exp_client_error(client));
        return 1;
    }
    for (;;) {
        rows = LINES - 4;
        if (rows < 1) {
            rows = 1;
        }
        if (sel < top) {
            top = sel;
        } else if (sel >= top + rows) {
            top = sel - rows + 1;
        }
        draw_list(page, history[depth - 1], top, sel, depth);
        k = getch();
        if ((k == KEY_UP || k == 'k') && sel > 0) {
            sel--;
        } else if ((k == KEY_DOWN || k == 'j') && sel + 1 < page->items_count) {
            sel++;
        } else if (k == KEY_PPAGE) {
            sel = sel > rows ? sel - rows : 0;
        } else if (k == KEY_NPAGE) {
            sel = sel + rows < page->items_count ? sel + rows : (int) page->items_count - 1;
        } else if (k == KEY_HOME) {
            sel = 0;
        } else if (k == KEY_END) {
            sel = (int) page->items_count - 1;
        } else if ((k == '\n' || k == KEY_ENTER || k == KEY_RIGHT) && sel < page->items_count) {
            c = page->items[sel];
            r = read_item(c);
            if (r < 0) {
                break;
            }
            if (r == 1 && depth < MAX_DEPTH) {
                long id = c->location != NULL ? c->location->id : c->main_location_id;
                below = load(id);
                if (below != NULL && below->items_count > 0) {
                    exp_free(page);
                    page = below;
                    history[depth++] = id;
                    sel = top = 0;
                } else if (below != NULL) {
                    exp_free(below);
                    status(" This item has no children.");
                    getch();
                } else {
                    getch();
                }
            }
        } else if ((k == KEY_LEFT || k == KEY_BACKSPACE || k == 127 || k == 8) && depth > 1) {
            below = load(history[depth - 2]);
            if (below != NULL) {
                exp_free(page);
                page = below;
                depth--;
                sel = top = 0;
            } else {
                getch();
            }
        } else if (k == 'q' || k == 'Q' || k == 27) {
            break;
        }
        if (sel < 0) {
            sel = 0;
        }
    }
    exp_free(page);
    endwin();
    exp_client_free(client);
    exp_net_close();
    return 0;
}
