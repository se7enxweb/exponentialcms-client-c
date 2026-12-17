/*
 * exp_net_esp_idf.c - the ESP-IDF transport (EXP_NATIVE_HTTP): esp_http_client does the exchange, TLS through
 * esp-tls (Mbed TLS), the root certificates from ESP-IDF's certificate bundle (CONFIG_MBEDTLS_CERTIFICATE_BUNDLE),
 * or the PEM text given to exp_net_set_ca_pem(). Used by the component in embedded/esp-idf.
 *
 * Certificate verification can only be turned off when the project allows it (CONFIG_ESP_TLS_INSECURE and
 * CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY); otherwise exp_client_set_verify(client, 0) has no effect.
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "sdkconfig.h"

#include "exp_internal.h"

#define EXP_MAX_BODY (CONFIG_EXPONENTIALCMS_MAX_ANSWER_KB * 1024UL)

static char net_error[120] = "";
static const char *ca_pem = NULL;

typedef struct {
    char *data;
    unsigned long len;
    unsigned long cap;
    int too_large;
    char *served_schema;
    int schema_size;
    char *etag;
    int etag_size;
} ExpEspAnswer;

int exp_net_open(void)
{
    return 1;
}

void exp_net_close(void)
{
}

const char *exp_net_error(void)
{
    return net_error;
}

const char *exp_net_transport(void)
{
    return "esp-idf";
}

int exp_net_set_ca_file(const char *path)
{
    (void) path;
    return 0;   /* no files: exp_net_set_ca_pem(), or the certificate bundle */
}

int exp_net_set_ca_pem(const char *pem)
{
    ca_pem = pem;
    return 1;
}

static esp_err_t on_event(esp_http_client_event_t *event)
{
    ExpEspAnswer *a = (ExpEspAnswer *) event->user_data;
    unsigned long n, cap;
    char *grown;
    size_t len;

    if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key != NULL && event->header_value != NULL
        && strcasecmp(event->header_key, "X-Exponential-Schema") == 0) {
        len = strlen(event->header_value);
        if (len >= (size_t) a->schema_size) {
            len = (size_t) a->schema_size - 1;
        }
        memcpy(a->served_schema, event->header_value, len);
        a->served_schema[len] = '\0';
    } else if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key != NULL && event->header_value != NULL
               && a->etag != NULL && a->etag_size > 0 && strcasecmp(event->header_key, "ETag") == 0) {
        len = strlen(event->header_value);
        if (len >= (size_t) a->etag_size) {
            len = (size_t) a->etag_size - 1;
        }
        memcpy(a->etag, event->header_value, len);
        a->etag[len] = '\0';
    } else if (event->event_id == HTTP_EVENT_ON_DATA && event->data_len > 0 && !a->too_large) {
        n = (unsigned long) event->data_len;
        if (a->len + n + 1 > a->cap) {
            cap = a->cap == 0 ? 4096UL : a->cap;
            while (a->len + n + 1 > cap) {
                cap *= 2;
            }
            grown = cap > EXP_MAX_BODY + 1024UL ? NULL : (char *) realloc(a->data, cap);
            if (grown == NULL) {
                a->too_large = 1;
                return ESP_OK;
            }
            a->data = grown;
            a->cap = cap;
        }
        memcpy(a->data + a->len, event->data, n);
        a->len += n;
        a->data[a->len] = '\0';
    }
    return ESP_OK;
}

static esp_http_client_method_t method_of(const char *method)
{
    if (method == NULL || strcmp(method, "GET") == 0) {
        return HTTP_METHOD_GET;
    }
    if (strcmp(method, "POST") == 0) {
        return HTTP_METHOD_POST;
    }
    if (strcmp(method, "PUT") == 0) {
        return HTTP_METHOD_PUT;
    }
    if (strcmp(method, "PATCH") == 0) {
        return HTTP_METHOD_PATCH;
    }
    return HTTP_METHOD_DELETE;
}

static void copy_error(char *error, int error_size, const char *text)
{
    strncpy(error, text, (size_t) error_size - 1);
    error[error_size - 1] = '\0';
}

char *exp__http_native(const ExpHttpRequest *request, unsigned long *body_len, int *status,
                       char *served_schema, int schema_size, char *error, int error_size)
{
    esp_http_client_config_t config;
    esp_http_client_handle_t client;
    ExpEspAnswer answer;
    esp_err_t rc;
    char *url, *bearer = NULL;
    char text[160];

    *status = 0;
    *body_len = 0;
    served_schema[0] = '\0';
    error[0] = '\0';
    memset(&answer, 0, sizeof(answer));
    answer.served_schema = served_schema;
    answer.schema_size = schema_size;
    answer.etag = request->etag;
    answer.etag_size = request->etag_size;
    if (request->etag != NULL && request->etag_size > 0) {
        request->etag[0] = '\0';
    }
    url = (char *) malloc(strlen(request->host) + strlen(request->path) + 24);
    if (url == NULL) {
        copy_error(error, error_size, "out of memory");
        return NULL;
    }
    sprintf(url, "%s://%s:%u%s", request->tls ? "https" : "http", request->host, (unsigned) request->port,
            request->path);

    memset(&config, 0, sizeof(config));
    config.url = url;
    config.method = method_of(request->method);
    config.timeout_ms = request->timeout * 1000;
    config.event_handler = on_event;
    config.user_data = &answer;
    config.user_agent = request->user_agent;
    config.disable_auto_redirect = true;
    config.buffer_size = 2048;
    if (request->tls) {
        if (ca_pem != NULL) {
            config.cert_pem = ca_pem;
        } else if (request->verify) {
            config.crt_bundle_attach = esp_crt_bundle_attach;
        }
    }
    client = esp_http_client_init(&config);
    if (client == NULL) {
        free(url);
        copy_error(error, error_size, "esp_http_client_init failed (out of memory?)");
        return NULL;
    }
    esp_http_client_set_header(client, "Accept", "application/json");
    if (request->api_key != NULL) {
        bearer = (char *) malloc(strlen(request->api_key) + 8);
        if (bearer != NULL) {
            sprintf(bearer, "Bearer %s", request->api_key);
            esp_http_client_set_header(client, "Authorization", bearer);
        }
    }
    if (request->siteaccess != NULL) {
        esp_http_client_set_header(client, "X-Siteaccess", request->siteaccess);
    }
    if (request->if_none_match != NULL) {
        esp_http_client_set_header(client, "If-None-Match", request->if_none_match);
    }
    if (request->body != NULL) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, request->body, (int) request->body_len);
    }
    rc = esp_http_client_perform(client);
    if (rc == ESP_OK) {
        *status = esp_http_client_get_status_code(client);
    }
    esp_http_client_cleanup(client);
    free(bearer);
    free(url);
    if (rc != ESP_OK || answer.too_large) {
        if (answer.too_large) {
            copy_error(error, error_size, "the answer is too large or memory is short");
        } else {
            sprintf(text, "%.80s: %.60s", request->host, esp_err_to_name(rc));
            copy_error(error, error_size, text);
        }
        free(answer.data);
        return NULL;
    }
    if (answer.data == NULL) {
        answer.data = (char *) malloc(1);
        if (answer.data == NULL) {
            copy_error(error, error_size, "out of memory");
            return NULL;
        }
        answer.data[0] = '\0';
    }
    *body_len = answer.len;
    return answer.data;
}
