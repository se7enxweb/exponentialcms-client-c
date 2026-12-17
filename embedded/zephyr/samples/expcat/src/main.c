/*
 * expcat for Zephyr: once the network is up, reads the version and the children of the content root of a site and
 * prints them on the console. The site's root certificate (PEM) goes into CA_PEM below, or is registered by the
 * board's own code under CONFIG_EXPONENTIALCMS_TLS_SEC_TAG.
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <zephyr/kernel.h>

#include "exponential/exp_client.h"

#define SITE "https://www.example.com"

/* The root certificate of SITE's certificate chain (PEM), or NULL when the board registers it. */
static const char *const CA_PEM = NULL;

int main(void)
{
    ExpClient *client;
    ExpVersion *version;
    ExpContentPage *page;
    long i;

    k_sleep(K_SECONDS(5));   /* DHCP */
    if (CA_PEM != NULL) {
        exp_net_set_ca_pem(CA_PEM);
    }
    client = exp_client_new(SITE);
    if (client == NULL) {
        printf("expcat: not a URL: %s\n", SITE);
        return 0;
    }
    version = exp_get_version(client, NULL);
    if (version == NULL) {
        printf("expcat: %s\n", exp_client_error(client));
    } else {
        printf("kernel %s, API %ld, contract %s\n", version->kernel, version->api, version->schema_hash);
        exp_free(version);
    }
    page = exp_list_children(client, 2, NULL, NULL, 10, EXP_UNSET, NULL, NULL, NULL, NULL, EXP_UNSET, NULL);
    if (page != NULL) {
        for (i = 0; i < page->items_count; i++) {
            printf("%6ld  %s\n", page->items[i]->main_location_id, page->items[i]->name);
        }
        exp_free(page);
    }
    exp_client_free(client);
    return 0;
}
