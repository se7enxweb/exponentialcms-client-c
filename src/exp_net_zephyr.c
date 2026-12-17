/*
 * exp_net_zephyr.c - the Zephyr transport (EXP_NATIVE_HTTP): Zephyr's HTTP client (http_client_req) over its socket
 * API, TLS through TLS sockets (Mbed TLS underneath). Used by the module in embedded/zephyr.
 *
 * Root certificates are Zephyr TLS credentials: the program registers its CA certificate with tls_credential_add()
 * under CONFIG_EXPONENTIALCMS_TLS_SEC_TAG, or gives PEM text to exp_net_set_ca_pem() (it is registered under that
 * tag on the first https:// request; Mbed TLS wants it NUL-terminated, as a C string is).
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/http/client.h>
#if defined(CONFIG_NET_SOCKETS_SOCKOPT_TLS)
#include <zephyr/net/tls_credentials.h>
#endif

#include "exp_internal.h"

#define EXP_MAX_BODY (CONFIG_EXPONENTIALCMS_MAX_ANSWER_KB * 1024UL)

static char net_error[120] = "";
static const char *ca_pem = NULL;
static int ca_added = 0;

typedef struct {
    char *data;
    unsigned long len;
    unsigned long cap;
    int too_large;
    int status;
    int in_schema;            /* the header being read is X-Exponential-Schema */
    int in_etag;              /* the header being read is ETag */
    int last_was_value;
    char field[32];
    unsigned field_len;
    char *served_schema;
    int schema_size;
    char *etag;
    int etag_size;
} ExpZephyrAnswer;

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
    return "zephyr";
}

int exp_net_set_ca_file(const char *path)
{
    (void) path;
    return 0;
}

int exp_net_set_ca_pem(const char *pem)
{
#if defined(CONFIG_NET_SOCKETS_SOCKOPT_TLS)
    ca_pem = pem;
    return 1;
#else
    (void) pem;
    return 0;
#endif
}

static ExpZephyrAnswer *answer_of(struct http_parser *parser)
{
    struct http_request *req = CONTAINER_OF(parser, struct http_request, internal.parser);

    return (ExpZephyrAnswer *) req->internal.user_data;
}

/* Header names and values may come in pieces: a name is complete when its value starts. */
static int on_header_field(struct http_parser *parser, const char *at, size_t length)
{
    ExpZephyrAnswer *a = answer_of(parser);

    if (a->last_was_value) {
        a->field_len = 0;
        a->last_was_value = 0;
    }
    while (length > 0 && a->field_len < sizeof(a->field) - 1) {
        a->field[a->field_len++] = *at++;
        length--;
    }
    a->field[a->field_len] = '\0';
    return 0;
}

static int on_header_value(struct http_parser *parser, const char *at, size_t length)
{
    ExpZephyrAnswer *a = answer_of(parser);
    size_t have;

    if (!a->last_was_value) {
        a->last_was_value = 1;
        a->in_schema = strcasecmp(a->field, "X-Exponential-Schema") == 0;
        if (a->in_schema) {
            a->served_schema[0] = '\0';
        }
        a->in_etag = a->etag != NULL && a->etag_size > 0 && strcasecmp(a->field, "ETag") == 0;
        if (a->in_etag) {
            a->etag[0] = '\0';
        }
    }
    if (a->in_etag) {
        have = strlen(a->etag);
        if (have + length >= (size_t) a->etag_size) {
            length = (size_t) a->etag_size - 1 - have;
        }
        memcpy(a->etag + have, at, length);
        a->etag[have + length] = '\0';
        return 0;
    }
    if (a->in_schema) {
        have = strlen(a->served_schema);
        if (have + length >= (size_t) a->schema_size) {
            length = (size_t) a->schema_size - 1 - have;
        }
        memcpy(a->served_schema + have, at, length);
        a->served_schema[have + length] = '\0';
    }
    return 0;
}

static const struct http_parser_settings header_callbacks = {
    .on_header_field = on_header_field,
    .on_header_value = on_header_value,
};

static int on_response(struct http_response *rsp, enum http_final_call final, void *user_data)
{
    ExpZephyrAnswer *a = (ExpZephyrAnswer *) user_data;
    unsigned long n, cap;
    char *grown;

    if (rsp->body_frag_start != NULL && rsp->body_frag_len > 0 && !a->too_large) {
        n = (unsigned long) rsp->body_frag_len;
        if (a->len + n + 1 > a->cap) {
            cap = a->cap == 0 ? 2048UL : a->cap;
            while (a->len + n + 1 > cap) {
                cap *= 2;
            }
            grown = cap > EXP_MAX_BODY + 1024UL ? NULL : (char *) realloc(a->data, cap);
            if (grown == NULL) {
                a->too_large = 1;
                return 0;
            }
            a->data = grown;
            a->cap = cap;
        }
        memcpy(a->data + a->len, rsp->body_frag_start, n);
        a->len += n;
        a->data[a->len] = '\0';
    }
    if (final == HTTP_DATA_FINAL) {
        a->status = rsp->http_status_code;
    }
    return 0;
}

static enum http_method method_of(const char *method)
{
    if (method == NULL || strcmp(method, "GET") == 0) {
        return HTTP_GET;
    }
    if (strcmp(method, "POST") == 0) {
        return HTTP_POST;
    }
    if (strcmp(method, "PUT") == 0) {
        return HTTP_PUT;
    }
    if (strcmp(method, "PATCH") == 0) {
        return HTTP_PATCH;
    }
    return HTTP_DELETE;
}

static void copy_error(char *error, int error_size, const char *text)
{
    strncpy(error, text, (size_t) error_size - 1);
    error[error_size - 1] = '\0';
}

static int open_socket(const ExpHttpRequest *request, char *error, int error_size)
{
    struct zsock_addrinfo hints, *found = NULL, *ai;
    char service[8], text[160];
    int sock = -1, rc;
#if defined(CONFIG_NET_SOCKETS_SOCKOPT_TLS)
    sec_tag_t tags[] = { CONFIG_EXPONENTIALCMS_TLS_SEC_TAG };
    int verify = request->verify ? ZSOCK_TLS_PEER_VERIFY_REQUIRED : ZSOCK_TLS_PEER_VERIFY_NONE;
#endif

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = NET_AF_UNSPEC;
    hints.ai_socktype = NET_SOCK_STREAM;
    sprintf(service, "%u", (unsigned) request->port);
    rc = zsock_getaddrinfo(request->host, service, &hints, &found);
    if (rc != 0 || found == NULL) {
        sprintf(text, "the host %.100s is not known", request->host);
        copy_error(error, error_size, text);
        return -1;
    }
    for (ai = found; ai != NULL; ai = ai->ai_next) {
        if (request->tls) {
#if defined(CONFIG_NET_SOCKETS_SOCKOPT_TLS)
            sock = zsock_socket(ai->ai_family, NET_SOCK_STREAM, NET_IPPROTO_TLS_1_2);
            if (sock < 0) {
                continue;
            }
            if (zsock_setsockopt(sock, ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST, tags, sizeof(tags)) < 0
                || zsock_setsockopt(sock, ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME, request->host, strlen(request->host) + 1) < 0
                || zsock_setsockopt(sock, ZSOCK_SOL_TLS, ZSOCK_TLS_PEER_VERIFY, &verify, sizeof(verify)) < 0) {
                zsock_close(sock);
                sock = -1;
                continue;
            }
#else
            copy_error(error, error_size, "this build has no TLS (CONFIG_NET_SOCKETS_SOCKOPT_TLS)");
            break;
#endif
        } else {
            sock = zsock_socket(ai->ai_family, NET_SOCK_STREAM, NET_IPPROTO_TCP);
            if (sock < 0) {
                continue;
            }
        }
        if (zsock_connect(sock, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;
        }
        zsock_close(sock);
        sock = -1;
    }
    zsock_freeaddrinfo(found);
    if (sock < 0 && error[0] == '\0') {
        sprintf(text, "could not connect to %.100s:%u", request->host, (unsigned) request->port);
        copy_error(error, error_size, text);
    }
    return sock;
}

char *exp__http_native(const ExpHttpRequest *request, unsigned long *body_len, int *status,
                       char *served_schema, int schema_size, char *error, int error_size)
{
    struct http_request req;
    ExpZephyrAnswer answer;
    static uint8_t recv_buf[CONFIG_EXPONENTIALCMS_RECV_BUFFER];
    char port[8], text[120];
    char *agent, *bearer = NULL, *site = NULL, *inm = NULL;
    const char *headers[8];
    int sock, rc, n = 0;

    *status = 0;
    *body_len = 0;
    served_schema[0] = '\0';
    error[0] = '\0';
#if defined(CONFIG_NET_SOCKETS_SOCKOPT_TLS)
    if (request->tls && ca_pem != NULL && !ca_added) {
        rc = tls_credential_add(CONFIG_EXPONENTIALCMS_TLS_SEC_TAG, TLS_CREDENTIAL_CA_CERTIFICATE, ca_pem,
                                strlen(ca_pem) + 1);
        if (rc < 0 && rc != -EEXIST) {
            sprintf(text, "TLS: the CA certificate was not taken (%d)", rc);
            copy_error(error, error_size, text);
            return NULL;
        }
        ca_added = 1;
    }
#endif
    sock = open_socket(request, error, error_size);
    if (sock < 0) {
        return NULL;
    }
    memset(&answer, 0, sizeof(answer));
    answer.served_schema = served_schema;
    answer.schema_size = schema_size;
    answer.etag = request->etag;
    answer.etag_size = request->etag_size;
    if (request->etag != NULL && request->etag_size > 0) {
        request->etag[0] = '\0';
    }

    agent = (char *) malloc(strlen(request->user_agent) + 16);
    if (agent != NULL) {
        sprintf(agent, "User-Agent: %s\r\n", request->user_agent);
        headers[n++] = agent;
    }
    headers[n++] = "Accept: application/json\r\nConnection: close\r\n";
    if (request->api_key != NULL && (bearer = (char *) malloc(strlen(request->api_key) + 32)) != NULL) {
        sprintf(bearer, "Authorization: Bearer %s\r\n", request->api_key);
        headers[n++] = bearer;
    }
    if (request->siteaccess != NULL && (site = (char *) malloc(strlen(request->siteaccess) + 20)) != NULL) {
        sprintf(site, "X-Siteaccess: %s\r\n", request->siteaccess);
        headers[n++] = site;
    }
    if (request->if_none_match != NULL && (inm = (char *) malloc(strlen(request->if_none_match) + 20)) != NULL) {
        sprintf(inm, "If-None-Match: %s\r\n", request->if_none_match);
        headers[n++] = inm;
    }
    if (request->body != NULL) {
        headers[n++] = "Content-Type: application/json\r\n";   /* Content-Length comes from payload_len */
    } else if (request->method != NULL && strcmp(request->method, "GET") != 0) {
        headers[n++] = "Content-Length: 0\r\n";
    }
    headers[n] = NULL;

    sprintf(port, "%u", (unsigned) request->port);
    memset(&req, 0, sizeof(req));
    req.method = method_of(request->method);
    if (request->body != NULL) {
        req.payload = request->body;
        req.payload_len = (size_t) request->body_len;
    }
    req.url = request->path;
    req.host = request->host;
    req.port = (request->tls ? request->port != 443 : request->port != 80) ? port : NULL;
    req.protocol = "HTTP/1.1";
    req.header_fields = headers;
    req.response = on_response;
    req.http_cb = &header_callbacks;
    req.recv_buf = recv_buf;
    req.recv_buf_len = sizeof(recv_buf);

    rc = http_client_req(sock, &req, request->timeout * 1000, &answer);
    zsock_close(sock);
    free(agent);
    free(bearer);
    free(site);
    free(inm);
    if (rc < 0 || answer.too_large || answer.status == 0) {
        if (answer.too_large) {
            copy_error(error, error_size, "the answer is too large or memory is short");
        } else {
            sprintf(text, "%.80s: the request failed (%d)", request->host, rc);
            copy_error(error, error_size, text);
        }
        free(answer.data);
        return NULL;
    }
    *status = answer.status;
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
