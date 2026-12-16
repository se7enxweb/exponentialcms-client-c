/*
 * A program built against an installed libexponentialcms (pkg-config or find_package): it links, makes a client
 * and names the transport.
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <exponential/exp_client.h>

int main(void)
{
    ExpClient *client = exp_client_new("https://www.example.com");

    if (client == NULL || !exp_net_open()) {
        printf("FAIL\n");
        return 1;
    }
    printf("PASS libexponentialcms %s, transport %s, contract %s\n", EXP_CLIENT_VERSION, exp_net_transport(),
           EXP_SCHEMA_HASH);
    exp_client_free(client);
    exp_net_close();
    return 0;
}
