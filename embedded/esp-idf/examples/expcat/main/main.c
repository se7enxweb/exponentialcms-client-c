/*
 * expcat for ESP-IDF: joins the Wi-Fi network of menuconfig, then reads the version and the children of the
 * content root of the site and logs them.
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

#include "exponential/exp_client.h"

static const char *TAG = "expcat";
static EventGroupHandle_t events;
#define CONNECTED BIT0

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED)) {
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(events, CONNECTED);
    }
}

static void join_wifi(void)
{
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t config;

    events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL));
    memset(&config, 0, sizeof(config));
    strncpy((char *) config.sta.ssid, CONFIG_EXPCAT_WIFI_SSID, sizeof(config.sta.ssid) - 1);
    strncpy((char *) config.sta.password, CONFIG_EXPCAT_WIFI_PASSWORD, sizeof(config.sta.password) - 1);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
    xEventGroupWaitBits(events, CONNECTED, pdFALSE, pdTRUE, portMAX_DELAY);
}

void app_main(void)
{
    ExpClient *client;
    ExpVersion *version;
    ExpContentPage *page;
    long i;
    esp_err_t rc = nvs_flash_init();

    if (rc == ESP_ERR_NVS_NO_FREE_PAGES || rc == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        rc = nvs_flash_init();
    }
    ESP_ERROR_CHECK(rc);
    join_wifi();

    client = exp_client_new(CONFIG_EXPCAT_SITE);
    if (client == NULL) {
        ESP_LOGE(TAG, "not a URL: %s", CONFIG_EXPCAT_SITE);
        return;
    }
    version = exp_get_version(client, NULL);
    if (version == NULL) {
        ESP_LOGE(TAG, "%s", exp_client_error(client));
    } else {
        ESP_LOGI(TAG, "kernel %s, API %ld, contract %s", version->kernel, version->api, version->schema_hash);
        exp_free(version);
    }
    page = exp_list_children(client, 2, NULL, NULL, 10, EXP_UNSET, NULL, NULL, NULL, NULL, EXP_UNSET, NULL);
    if (page != NULL) {
        for (i = 0; i < page->items_count; i++) {
            ESP_LOGI(TAG, "%6ld  %s", page->items[i]->main_location_id, page->items[i]->name);
        }
        exp_free(page);
    }
    exp_client_free(client);
}
