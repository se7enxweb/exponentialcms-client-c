/*
 * expcat - read an Exponential installation from the command line (libexponentialcms).
 *
 *   expcat [-k] [-t seconds] <url> version
 *   expcat [-k] [-t seconds] <url> content <id>
 *   expcat [-k] [-t seconds] <url> location <id>
 *   expcat [-k] [-t seconds] <url> children <location id> [limit]
 *   expcat [-k] [-t seconds] <url> search <text> [limit]
 *   expcat [-k] [-t seconds] <url> resolve <path>
 *   expcat -V
 *
 * <url> is the site ("https://www.example.com"). The environment variables EXP_API_KEY and EXP_SITEACCESS add an API
 * key and a siteaccess; EXP_CA_FILE names a file of root certificates. -k turns certificate verification off (a test
 * installation with a self-signed certificate only). Text is written as UTF-8. The same program as the expcat of the
 * Amiga, Win32 and DOS clients. See expcat(1).
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "exponential/exp_client.h"

/* A string for the output: "" for NULL. */
static const char *out(const char *text)
{
    return text != NULL ? text : "";
}

/* Writes one formatted piece of UTF-8 text to stdout. */
static void say(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vfprintf(stdout, format, args);
    va_end(args);
}

static void print_content(const ExpContent *c)
{
    const ExpJson *f;
    const char *text;

    say("%s\n", out(c->name));
    say("  id %ld, class %s", c->id, out(c->class_identifier));
    if (c->location != NULL) {
        say(", location %ld (parent %ld)", c->location->id, c->location->parent_id);
    }
    say("\n  %s\n", out(c->url));
    if (c->fields == NULL) {
        return;
    }
    for (f = c->fields->child; f != NULL; f = f->next) {
        text = NULL;
        if (f->type == EXP_JSON_STRING) {
            text = f->string;
        } else if (f->type == EXP_JSON_OBJECT) {
            text = exp_json_string(exp_json_get(f, "text"), NULL);   /* a rich text field */
        }
        if (text != NULL && text[0] != '\0') {
            say("  %.100s: %s\n", f->key, out(text));
        }
    }
}

static void print_page(const ExpContentPage *page)
{
    long i;

    for (i = 0; i < page->items_count; i++) {
        const ExpContent *c = page->items[i];
        say("%6ld  %-20.20s %s\n", c->location != NULL ? c->location->id : c->main_location_id,
            out(c->class_identifier), out(c->name));
    }
    say("%ld of %ld\n", page->items_count, page->total);
}

static int usage(void)
{
    fprintf(stderr, "expcat %s (libexponentialcms, transport %s, contract %s)\n"
            "usage: expcat [-k] [-t seconds] <url> version | content <id> | location <id>\n"
            "                 | children <id> [limit] | search <text> [limit] | resolve <path>\n"
            "       expcat -V\n", EXP_CLIENT_VERSION, exp_net_transport(), EXP_SCHEMA_HASH);
    return 2;
}

int main(int argc, char **argv)
{
    ExpClient *client;
    const char *command;
    int rc = 0, verify = 1, timeout = 0;
    void *answer = NULL;

    while (argc > 1 && argv[1][0] == '-') {
        if (strcmp(argv[1], "-V") == 0) {
            printf("expcat %s (libexponentialcms, transport %s, contract %s)\n", EXP_CLIENT_VERSION,
                   exp_net_transport(), EXP_SCHEMA_HASH);
            return 0;
        } else if (strcmp(argv[1], "-k") == 0) {
            verify = 0;
        } else if (strcmp(argv[1], "-t") == 0 && argc > 2) {
            timeout = atoi(argv[2]);
            argc--;
            argv++;
        } else {
            return usage();
        }
        argc--;
        argv++;
    }
    if (argc < 3) {
        return usage();
    }
    if (!exp_net_open()) {
        fprintf(stderr, "expcat: %s\n", exp_net_error());
        return 1;
    }
    client = exp_client_new(argv[1]);
    if (client == NULL) {
        fprintf(stderr, "expcat: not an http:// or https:// address: %s\n", argv[1]);
        return 2;
    }
    exp_client_set_verify(client, verify);
    if (timeout > 0) {
        exp_client_set_timeout(client, timeout);
    }
    if (getenv("EXP_API_KEY") != NULL) {
        exp_client_set_api_key(client, getenv("EXP_API_KEY"));
    }
    if (getenv("EXP_SITEACCESS") != NULL) {
        exp_client_set_siteaccess(client, getenv("EXP_SITEACCESS"));
    }
    command = argv[2];

    if (strcmp(command, "version") == 0) {
        ExpVersion *v = exp_get_version(client, NULL);
        if ((answer = v) != NULL) {
            say("kernel %s, API %ld, siteaccess %s, %ld classes\n", out(v->kernel), v->api, out(v->siteaccess), v->classes);
            say("contract %s (this client: %s)\n", out(v->schema_hash), EXP_SCHEMA_HASH);
        }
    } else if ((strcmp(command, "content") == 0 || strcmp(command, "location") == 0) && argc > 3) {
        ExpContent *c = command[0] == 'c' ? exp_get_content(client, atol(argv[3]), NULL, NULL, NULL)
                                          : exp_get_location(client, atol(argv[3]), NULL, NULL, NULL);
        if ((answer = c) != NULL) {
            print_content(c);
        }
    } else if (strcmp(command, "children") == 0 && argc > 3) {
        ExpContentPage *p = exp_list_children(client, atol(argv[3]), NULL, NULL, argc > 4 ? atol(argv[4]) : 25,
                                              EXP_UNSET, NULL, NULL, NULL, NULL, EXP_UNSET, NULL);
        if ((answer = p) != NULL) {
            print_page(p);
        }
    } else if (strcmp(command, "search") == 0 && argc > 3) {
        ExpContentPage *p = exp_search(client, argv[3], NULL, EXP_UNSET, NULL, NULL, argc > 4 ? atol(argv[4]) : 25,
                                       EXP_UNSET, NULL, NULL);
        if ((answer = p) != NULL) {
            print_page(p);
        }
    } else if (strcmp(command, "resolve") == 0 && argc > 3) {
        ExpContent *c = exp_resolve(client, argv[3], NULL, NULL);
        if ((answer = c) != NULL) {
            print_content(c);
        }
    } else {
        exp_client_free(client);
        return usage();
    }

    if (answer == NULL) {
        fprintf(stderr, "expcat: %s\n", exp_client_error(client));
        rc = 1;
    } else if (exp_client_served_schema(client)[0] != '\0'
               && strcmp(exp_client_served_schema(client), EXP_SCHEMA_HASH) != 0) {
        fprintf(stderr, "expcat: note: the site serves contract %s, this client was made from %s\n",
                exp_client_served_schema(client), EXP_SCHEMA_HASH);
    }
    exp_free(answer);
    exp_client_free(client);
    exp_net_close();
    return rc;
}
