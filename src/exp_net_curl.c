/*
 * exp_net_curl.c - the libcurl transport (EXP_NATIVE_HTTP): curl does the whole exchange, with TLS through whatever
 * curl was built with (OpenSSL, LibreSSL, mbedTLS, wolfSSL, GnuTLS, Secure Transport). The default transport of
 * libexponentialcms on POSIX systems.
 *
 * Root certificates: curl's own default (the system's store), or the file of exp_net_set_ca_file() or of the
 * environment variable EXP_CA_FILE, or PEM text in memory through exp_net_set_ca_pem() (libcurl 7.77 and later).
 * Proxies come from the usual environment variables (http_proxy, https_proxy, no_proxy), as in every curl program.
 * Redirects are not followed, as in the socket transport: the API answers without them.
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <curl/curl.h>

#include "exp_internal.h"

#define EXP_MAX_BODY (8UL * 1024UL * 1024UL)

static int net_open = 0;
static char net_error[200] = "";
static char *ca_file = NULL;
static const char *ca_pem = NULL;

typedef struct {
    char *data;
    unsigned long len;
    unsigned long cap;
    int too_large;
    char *served_schema;
    int schema_size;
} ExpCurlAnswer;

int exp_net_open(void)
{
    CURLcode rc;

    if (net_open) {
        return 1;
    }
    rc = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (rc != CURLE_OK) {
        sprintf(net_error, "libcurl did not start: %.150s", curl_easy_strerror(rc));
        return 0;
    }
    net_open = 1;
    return 1;
}

void exp_net_close(void)
{
    if (!net_open) {
        return;
    }
    curl_global_cleanup();
    free(ca_file);
    ca_file = NULL;
    net_open = 0;
}

const char *exp_net_error(void)
{
    return net_error;
}

const char *exp_net_transport(void)
{
    return "curl";
}

int exp_net_set_ca_file(const char *path)
{
    char *copy = NULL;

    if (path != NULL) {
        copy = (char *) malloc(strlen(path) + 1);
        if (copy == NULL) {
            return 0;
        }
        strcpy(copy, path);
    }
    free(ca_file);
    ca_file = copy;
    return 1;
}

int exp_net_set_ca_pem(const char *pem)
{
#if LIBCURL_VERSION_NUM >= 0x074d00
    ca_pem = pem;
    return 1;
#else
    (void) pem;
    return 0;   /* CURLOPT_CAINFO_BLOB came with libcurl 7.77 */
#endif
}

static size_t on_body(char *data, size_t size, size_t count, void *user)
{
    ExpCurlAnswer *a = (ExpCurlAnswer *) user;
    unsigned long n = (unsigned long) (size * count);
    unsigned long cap;
    char *grown;

    if (a->len + n + 1 > a->cap) {
        cap = a->cap == 0 ? 16384UL : a->cap;
        while (a->len + n + 1 > cap) {
            cap *= 2;
        }
        if (cap > EXP_MAX_BODY + 65536UL) {
            a->too_large = 1;
            return 0;   /* curl stops with CURLE_WRITE_ERROR */
        }
        grown = (char *) realloc(a->data, cap);
        if (grown == NULL) {
            a->too_large = 1;
            return 0;
        }
        a->data = grown;
        a->cap = cap;
    }
    memcpy(a->data + a->len, data, n);
    a->len += n;
    a->data[a->len] = '\0';
    return (size_t) n;
}

static size_t on_header(char *line, size_t size, size_t count, void *user)
{
    static const char name[] = "x-exponential-schema:";
    ExpCurlAnswer *a = (ExpCurlAnswer *) user;
    size_t n = size * count, i, len = sizeof(name) - 1;
    const char *v, *end;

    if (n > len) {
        for (i = 0; i < len; i++) {
            if (tolower((unsigned char) line[i]) != name[i]) {
                return n;
            }
        }
        v = line + len;
        end = line + n;
        while (v < end && (*v == ' ' || *v == '\t')) {
            v++;
        }
        while (end > v && (end[-1] == '\r' || end[-1] == '\n' || end[-1] == ' ')) {
            end--;
        }
        i = (size_t) (end - v);
        if (i >= (size_t) a->schema_size) {
            i = (size_t) a->schema_size - 1;
        }
        memcpy(a->served_schema, v, i);
        a->served_schema[i] = '\0';
    }
    return n;
}

static void copy_error(char *error, int error_size, const char *text)
{
    strncpy(error, text, (size_t) error_size - 1);
    error[error_size - 1] = '\0';
}

char *exp__http_native(const ExpHttpRequest *request, unsigned long *body_len, int *status,
                       char *served_schema, int schema_size, char *error, int error_size)
{
    CURL *curl;
    CURLcode rc;
    struct curl_slist *headers = NULL, *grown;
    ExpCurlAnswer answer;
    char *url, *line;
    char curl_error[CURL_ERROR_SIZE];
    char text[300];
    long code = 0;
    const char *env;
    unsigned long need;

    *status = 0;
    *body_len = 0;
    served_schema[0] = '\0';
    error[0] = '\0';
    if (!exp_net_open()) {
        copy_error(error, error_size, net_error);
        return NULL;
    }
    memset(&answer, 0, sizeof(answer));
    answer.served_schema = served_schema;
    answer.schema_size = schema_size;

    need = (unsigned long) (strlen(request->host) + strlen(request->path) + 32);
    url = (char *) malloc(need);
    line = (char *) malloc(need + (request->api_key != NULL ? strlen(request->api_key) : 0)
                           + (request->siteaccess != NULL ? strlen(request->siteaccess) : 0) + 32);
    curl = curl_easy_init();
    if (url == NULL || line == NULL || curl == NULL) {
        copy_error(error, error_size, "out of memory");
        free(url);
        free(line);
        if (curl != NULL) {
            curl_easy_cleanup(curl);
        }
        return NULL;
    }
    sprintf(url, "%s://%s:%u%s", request->tls ? "https" : "http", request->host, (unsigned) request->port,
            request->path);

    headers = curl_slist_append(headers, "Accept: application/json");
    if (headers != NULL && request->api_key != NULL) {
        sprintf(line, "Authorization: Bearer %s", request->api_key);
        grown = curl_slist_append(headers, line);
        headers = grown != NULL ? grown : headers;
    }
    if (headers != NULL && request->siteaccess != NULL) {
        sprintf(line, "X-Siteaccess: %s", request->siteaccess);
        grown = curl_slist_append(headers, line);
        headers = grown != NULL ? grown : headers;
    }
    free(line);

    curl_error[0] = '\0';
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, request->user_agent);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, curl_error);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, (long) request->timeout);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, (long) request->timeout);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");   /* every encoding curl can decode */
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, on_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &answer);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, on_header);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &answer);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, request->verify ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, request->verify ? 2L : 0L);
    env = getenv("EXP_CA_FILE");
    if (ca_file != NULL) {
        curl_easy_setopt(curl, CURLOPT_CAINFO, ca_file);
    } else if (env != NULL && env[0] != '\0') {
        curl_easy_setopt(curl, CURLOPT_CAINFO, env);
    }
#if LIBCURL_VERSION_NUM >= 0x074d00
    if (ca_pem != NULL) {
        struct curl_blob blob;
        blob.data = (void *) ca_pem;
        blob.len = strlen(ca_pem);
        blob.flags = CURL_BLOB_COPY;
        curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &blob);
    }
#endif

    rc = curl_easy_perform(curl);
    if (rc == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
        *status = (int) code;
    } else if (answer.too_large) {
        copy_error(error, error_size, "the answer is too large or memory is short");
    } else {
        sprintf(text, "%.100s: %.180s", request->host, curl_error[0] != '\0' ? curl_error : curl_easy_strerror(rc));
        copy_error(error, error_size, text);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    free(url);
    if (rc != CURLE_OK) {
        free(answer.data);
        return NULL;
    }
    if (answer.data == NULL) {
        answer.data = (char *) malloc(1);   /* an empty body: the core still wants a buffer */
        if (answer.data == NULL) {
            copy_error(error, error_size, "out of memory");
            return NULL;
        }
        answer.data[0] = '\0';
    }
    *body_len = answer.len;
    return answer.data;
}
