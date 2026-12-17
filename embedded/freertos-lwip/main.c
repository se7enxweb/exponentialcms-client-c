/*
 * The FreeRTOS + lwIP + Mbed TLS example of libexponentialcms: one task brings up lwIP (DHCP), then reads the
 * version and the children of the content root of a site over https://, through the socket transport
 * (src/exp_net_socket.c built with EXP_LWIP).
 *
 * What a board gives, marked BOARD below: the Ethernet driver (board_ethernet_init and its link output), the
 * entropy source of Mbed TLS (mbedtls_hardware_poll: the chip's TRNG), the clock (mbedtls_ms_time, and time() for
 * certificate dates) and the console behind printf. The stand-ins here only make the example link.
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "lwip/tcpip.h"
#include "lwip/netif.h"
#include "lwip/dhcp.h"
#include "lwip/etharp.h"
#include "netif/ethernet.h"

#include "mbedtls/build_info.h"
#include "mbedtls/platform_time.h"

#include "exponential/exp_client.h"

#define SITE "https://www.example.com"

/* The root certificate of SITE's chain (PEM); there are no files on the board. */
static const char CA_PEM[] =
    "-----BEGIN CERTIFICATE-----\n"
    "(the PEM of the root certificate)\n"
    "-----END CERTIFICATE-----\n";

static struct netif board_netif;

/* BOARD: hand a frame to the Ethernet controller. */
static err_t board_link_output(struct netif *netif, struct pbuf *p)
{
    (void) netif;
    (void) p;
    return ERR_OK;
}

/* BOARD: set up the Ethernet controller; frames it receives go to netif->input. */
static err_t board_ethernet_init(struct netif *netif)
{
    static const u8_t mac[6] = { 0x02, 0x00, 0x00, 0x45, 0x58, 0x50 };

    netif->name[0] = 'e';
    netif->name[1] = 'n';
    netif->output = etharp_output;
    netif->linkoutput = board_link_output;
    netif->mtu = 1500;
    netif->hwaddr_len = 6;
    memcpy(netif->hwaddr, mac, 6);
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET | NETIF_FLAG_LINK_UP;
    return ERR_OK;
}

/* BOARD: the entropy of Mbed TLS. Read the chip's true random number generator here; this stand-in is NOT random. */
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen);
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen)
{
    static unsigned long x = 2463534242UL;
    size_t i;

    (void) data;
    for (i = 0; i < len; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        x ^= (unsigned long) xTaskGetTickCount();
        output[i] = (unsigned char) x;
    }
    *olen = len;
    return 0;
}

/* BOARD: milliseconds for Mbed TLS (from the tick count here; a real-time clock is better). */
mbedtls_ms_time_t mbedtls_ms_time(void)
{
    return (mbedtls_ms_time_t) xTaskGetTickCount() * (1000 / configTICK_RATE_HZ);
}

static void expcat_task(void *arg)
{
    ExpClient *client;
    ExpVersion *version;
    ExpContentPage *page;
    long i;

    (void) arg;
    tcpip_init(NULL, NULL);
    LOCK_TCPIP_CORE();
    netif_add(&board_netif, NULL, NULL, NULL, NULL, board_ethernet_init, tcpip_input);
    netif_set_default(&board_netif);
    netif_set_up(&board_netif);
    dhcp_start(&board_netif);
    UNLOCK_TCPIP_CORE();
    while (!dhcp_supplied_address(&board_netif)) {
        vTaskDelay(pdMS_TO_TICKS(250));
    }

    exp_net_set_ca_pem(CA_PEM);
    client = exp_client_new(SITE);
    if (client != NULL) {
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
    }
    vTaskDelete(NULL);
}

int main(void)
{
    xTaskCreate(expcat_task, "expcat", 4096, NULL, 2, NULL);   /* 16 KiB of stack: Mbed TLS's handshake */
    vTaskStartScheduler();
    for (;;) {
    }
}
