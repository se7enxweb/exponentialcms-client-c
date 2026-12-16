/*
 * exp_net_socket.c - the socket transport: BSD sockets (POSIX systems, or lwIP with EXP_LWIP), TLS 1.2/1.3 through
 * Mbed TLS (2.28, 3.6 or 4.x), and the HTTP/1.1 of the core (exp_client.c). For systems without libcurl, and for
 * FreeRTOS with lwIP. EXP_NO_TLS leaves Mbed TLS out (plain http:// only).
 *
 * The POSIX and lwIP sibling of exp_net_mbedtls.c in the Win32 and DOS clients (Winsock, Watt-32): the same
 * connection, TLS set-up and error messages, with getaddrinfo() (IPv4 and IPv6) instead of gethostbyname().
 *
 * Root certificates: the PEM text of exp_net_set_ca_pem(), else the file of exp_net_set_ca_file(), else the file the
 * environment variable EXP_CA_FILE names, else the first bundle found at the usual places of Linux distributions, the
 * BSDs, macOS and illumos. Random numbers: Mbed TLS's platform entropy (getrandom, /dev/urandom) through CTR_DRBG
 * with 2.28 and 3.6, through PSA with 4.x; on lwIP the program gives a hardware source through
 * MBEDTLS_ENTROPY_HARDWARE_ALT (see embedded/freertos-lwip).
 *
 * SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
 * SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(EXP_LWIP)
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#define exp_closesocket lwip_close
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netdb.h>
#include <unistd.h>
#define exp_closesocket close
#endif

#ifndef EXP_NO_TLS
#include "mbedtls/version.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/error.h"
#if MBEDTLS_VERSION_MAJOR >= 4
#define EXP_PSA_RNG 1            /* 4.x: the random generator is PSA's own */
#define EXP_PSA_INIT 1
#else
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#if MBEDTLS_VERSION_MAJOR >= 3 && defined(MBEDTLS_PSA_CRYPTO_C)
#define EXP_PSA_INIT 1           /* 3.6: TLS 1.3 needs PSA started */
#endif
#endif
#ifdef EXP_PSA_INIT
#include "psa/crypto.h"
#endif
#endif

#include "exp_internal.h"

#ifdef MSG_NOSIGNAL
#define EXP_SEND_FLAGS MSG_NOSIGNAL   /* a closed connection is an error, not a SIGPIPE */
#else
#define EXP_SEND_FLAGS 0
#endif

struct ExpConn {
    int sock;
#ifndef EXP_NO_TLS
    int tls;
    mbedtls_ssl_context ssl;
#endif
};

static int net_open = 0;
static char net_error[200] = "";
static char *ca_path = NULL;
#ifndef EXP_NO_TLS
static const char *ca_text = NULL;
#endif

#ifndef EXP_NO_TLS
static int tls_ready = 0;                 /* the generator is seeded */
#ifndef EXP_PSA_RNG
static mbedtls_entropy_context entropy;
static mbedtls_ctr_drbg_context drbg;
#endif
static int roots_loaded = 0;
static mbedtls_x509_crt roots;
static int conf_ready[2] = { 0, 0 };      /* [0] without verification, [1] with */
static mbedtls_ssl_config conf[2];

/* Where the systems keep their bundle of root certificates. */
static const char *const ca_bundles[] = {
    "/etc/ssl/certs/ca-certificates.crt",                  /* Debian, Ubuntu, Alpine, Arch, Gentoo */
    "/etc/pki/tls/certs/ca-bundle.crt",                    /* Fedora, RHEL */
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",   /* Fedora, RHEL */
    "/etc/ssl/ca-bundle.pem",                              /* openSUSE */
    "/etc/ssl/cert.pem",                                   /* OpenBSD, macOS, Alpine, FreeBSD, NetBSD */
    "/usr/local/share/certs/ca-root-nss.crt",              /* FreeBSD (ca_root_nss), DragonFly */
    "/usr/pkg/etc/openssl/certs/ca-certificates.crt",      /* pkgsrc */
    "/etc/openssl/certs/ca-certificates.crt",              /* NetBSD (mozilla-rootcerts) */
    "/etc/ssl/cacert.pem",                                 /* OmniOS, SmartOS */
    "/etc/certs/CA/cacert.pem",                            /* Solaris */
    "/opt/local/etc/openssl/cert.pem",                     /* MacPorts */
    "/usr/local/etc/ssl/cert.pem",                         /* Homebrew (Intel) */
    "/opt/homebrew/etc/ca-certificates/cert.pem",          /* Homebrew (Apple silicon) */
    NULL
};
#endif

int exp_net_open(void)
{
    net_open = 1;
    return 1;
}

void exp_net_close(void)
{
    if (!net_open) {
        return;
    }
#ifndef EXP_NO_TLS
    if (conf_ready[0]) {
        mbedtls_ssl_config_free(&conf[0]);
    }
    if (conf_ready[1]) {
        mbedtls_ssl_config_free(&conf[1]);
    }
    if (roots_loaded) {
        mbedtls_x509_crt_free(&roots);
    }
    if (tls_ready) {
#ifndef EXP_PSA_RNG
        mbedtls_ctr_drbg_free(&drbg);
        mbedtls_entropy_free(&entropy);
#endif
#ifdef EXP_PSA_INIT
        mbedtls_psa_crypto_free();
#endif
    }
    conf_ready[0] = conf_ready[1] = roots_loaded = tls_ready = 0;
#endif
    free(ca_path);
    ca_path = NULL;
    net_open = 0;
}

const char *exp_net_error(void)
{
    return net_error;
}

const char *exp_net_transport(void)
{
#ifdef EXP_NO_TLS
    return "plain";
#else
    return "mbedtls";
#endif
}

int exp_net_set_ca_file(const char *path)
{
#ifdef EXP_NO_TLS
    (void) path;
    return 0;
#else
    char *copy = NULL;

    if (path != NULL) {
        copy = (char *) malloc(strlen(path) + 1);
        if (copy == NULL) {
            return 0;
        }
        strcpy(copy, path);
    }
    free(ca_path);
    ca_path = copy;
    return 1;
#endif
}

int exp_net_set_ca_pem(const char *pem)
{
#ifdef EXP_NO_TLS
    (void) pem;
    return 0;
#else
    ca_text = pem;
    return 1;
#endif
}

static void set_error(char *error, int error_size, const char *text)
{
    strncpy(error, text, (size_t) error_size - 1);
    error[error_size - 1] = '\0';
}

#ifndef EXP_NO_TLS

static void tls_message(const char *what, int rc, char *error, int error_size)
{
    char reason[100], text[220];

    mbedtls_strerror(rc, reason, sizeof(reason));
    sprintf(text, "%.80s: %.100s (-0x%04X)", what, reason, (unsigned) -rc);
    set_error(error, error_size, text);
}

/* The root certificate file: exp_net_set_ca_file(), EXP_CA_FILE, else the first system bundle that exists. */
static const char *ca_file(void)
{
    const char *env = getenv("EXP_CA_FILE");
    FILE *f;
    int i;

    if (ca_path != NULL) {
        return ca_path;
    }
    if (env != NULL && env[0] != '\0') {
        return env;
    }
    for (i = 0; ca_bundles[i] != NULL; i++) {
        f = fopen(ca_bundles[i], "r");
        if (f != NULL) {
            fclose(f);
            return ca_bundles[i];
        }
    }
    return NULL;
}

static int io_send(void *ctx, const unsigned char *buf, size_t len)
{
    long n = (long) send(*(int *) ctx, (const char *) buf, len, EXP_SEND_FLAGS);

    return n >= 0 ? (int) n : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

static int io_recv(void *ctx, unsigned char *buf, size_t len)
{
    long n = (long) recv(*(int *) ctx, (char *) buf, len, 0);

    return n >= 0 ? (int) n : MBEDTLS_ERR_SSL_INTERNAL_ERROR;   /* 0: the peer closed */
}

/* The configuration for verify (1) or not (0): the generator, the root certificates, TLS 1.2 (and 1.3 with 3.x). */
static mbedtls_ssl_config *config(int verify, char *error, int error_size)
{
#ifndef EXP_PSA_RNG
    static const char personal[] = "libexponentialcms";
#endif
    char what[260];
    const char *file = NULL;
    int rc;

    verify = verify ? 1 : 0;
    if (conf_ready[verify]) {
        return &conf[verify];
    }
    if (!tls_ready) {
#ifdef EXP_PSA_INIT
        if (psa_crypto_init() != PSA_SUCCESS) {
            set_error(error, error_size, "TLS: the crypto library did not start (no random numbers?)");
            return NULL;
        }
#endif
#ifndef EXP_PSA_RNG
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&drbg);
        rc = mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, (const unsigned char *) personal,
                                   sizeof(personal) - 1);
        if (rc != 0) {
            tls_message("TLS: no random numbers", rc, error, error_size);
            mbedtls_ctr_drbg_free(&drbg);
            mbedtls_entropy_free(&entropy);
            return NULL;
        }
#endif
        tls_ready = 1;
    }
    if (verify && !roots_loaded) {
        mbedtls_x509_crt_init(&roots);
        if (ca_text != NULL) {
            rc = mbedtls_x509_crt_parse(&roots, (const unsigned char *) ca_text, strlen(ca_text) + 1);
        } else {
            file = ca_file();
#if defined(MBEDTLS_FS_IO)
            rc = file != NULL ? mbedtls_x509_crt_parse_file(&roots, file) : MBEDTLS_ERR_X509_FILE_IO_ERROR;
#else
            rc = MBEDTLS_ERR_X509_FILE_IO_ERROR;   /* no files here: exp_net_set_ca_pem() */
#endif
        }
        if (rc < 0 || roots.version == 0) {
            sprintf(what, "TLS: no root certificates in %.160s (exp_net_set_ca_file() or EXP_CA_FILE)",
                    ca_text != NULL ? "the PEM text" : file != NULL ? file : "any known place");
            tls_message(what, rc < 0 ? rc : MBEDTLS_ERR_X509_FILE_IO_ERROR, error, error_size);
            mbedtls_x509_crt_free(&roots);
            return NULL;
        }
        roots_loaded = 1;   /* rc > 0: some certificates were not understood; the rest are used */
    }
    mbedtls_ssl_config_init(&conf[verify]);
    rc = mbedtls_ssl_config_defaults(&conf[verify], MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                     MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc != 0) {
        tls_message("TLS", rc, error, error_size);
        mbedtls_ssl_config_free(&conf[verify]);
        return NULL;
    }
#if MBEDTLS_VERSION_MAJOR >= 3
    mbedtls_ssl_conf_min_tls_version(&conf[verify], MBEDTLS_SSL_VERSION_TLS1_2);
#else
    mbedtls_ssl_conf_min_version(&conf[verify], MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
#endif
#ifndef EXP_PSA_RNG
    mbedtls_ssl_conf_rng(&conf[verify], mbedtls_ctr_drbg_random, &drbg);
#endif
    if (verify) {
        mbedtls_ssl_conf_authmode(&conf[verify], MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&conf[verify], &roots, NULL);
    } else {
        mbedtls_ssl_conf_authmode(&conf[verify], MBEDTLS_SSL_VERIFY_NONE);
    }
    conf_ready[verify] = 1;
    return &conf[verify];
}

#endif /* EXP_NO_TLS */

static void set_timeouts(int sock, int timeout)
{
    struct timeval tv;

    tv.tv_sec = timeout;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *) &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *) &tv, sizeof(tv));
#ifdef SO_NOSIGPIPE
    {
        int on = 1;
        setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, (const char *) &on, sizeof(on));
    }
#endif
}

ExpConn *exp__conn_open(const char *host, unsigned short port, int tls, int verify, int timeout,
                        char *error, int error_size)
{
    ExpConn *conn;
    struct addrinfo hints, *found = NULL, *ai;
    char service[8], text[200];
    int rc;
#ifndef EXP_NO_TLS
    mbedtls_ssl_config *cfg = NULL;
    unsigned int flags;
    char what[160];
#endif

    error[0] = '\0';
#ifdef EXP_NO_TLS
    (void) verify;
    if (tls) {
        set_error(error, error_size, "this build has no TLS: use an http:// address");
        return NULL;
    }
#endif
    if (!exp_net_open()) {
        set_error(error, error_size, net_error);
        return NULL;
    }
#ifndef EXP_NO_TLS
    if (tls && (cfg = config(verify, error, error_size)) == NULL) {
        return NULL;
    }
#endif
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    sprintf(service, "%u", (unsigned) port);
    rc = getaddrinfo(host, service, &hints, &found);
    if (rc != 0 || found == NULL) {
        sprintf(text, "the host %.100s is not known", host);
        set_error(error, error_size, text);
        return NULL;
    }
    conn = (ExpConn *) calloc(1, sizeof(ExpConn));
    if (conn == NULL) {
        freeaddrinfo(found);
        set_error(error, error_size, "out of memory");
        return NULL;
    }
    conn->sock = -1;
    for (ai = found; ai != NULL; ai = ai->ai_next) {
        conn->sock = (int) socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (conn->sock < 0) {
            continue;
        }
        set_timeouts(conn->sock, timeout);
        if (connect(conn->sock, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;
        }
        exp_closesocket(conn->sock);
        conn->sock = -1;
    }
    freeaddrinfo(found);
    if (conn->sock < 0) {
        sprintf(text, "could not connect to %.100s:%u", host, (unsigned) port);
        set_error(error, error_size, text);
        free(conn);
        return NULL;
    }
#ifndef EXP_NO_TLS
    if (tls) {
        mbedtls_ssl_init(&conn->ssl);
        conn->tls = 1;
        rc = mbedtls_ssl_setup(&conn->ssl, cfg);
        if (rc == 0) {
            rc = mbedtls_ssl_set_hostname(&conn->ssl, host);   /* SNI, and the name the certificate must have */
        }
        if (rc != 0) {
            tls_message("TLS", rc, error, error_size);
            exp__conn_close(conn);
            return NULL;
        }
        mbedtls_ssl_set_bio(&conn->ssl, &conn->sock, io_send, io_recv, NULL);
        while ((rc = mbedtls_ssl_handshake(&conn->ssl)) != 0) {
            if (rc != MBEDTLS_ERR_SSL_WANT_READ && rc != MBEDTLS_ERR_SSL_WANT_WRITE) {
                flags = mbedtls_ssl_get_verify_result(&conn->ssl);
                if (rc == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED && flags != 0) {
                    sprintf(what, "TLS with %.60s: the certificate %s", host,
                            (flags & MBEDTLS_X509_BADCERT_EXPIRED) ? "has expired (is the clock right?)"
                            : (flags & MBEDTLS_X509_BADCERT_FUTURE) ? "is not valid yet (is the clock right?)"
                            : (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) ? "is for another host name"
                            : (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED) ? "is not from a known authority"
                            : "is not valid");
                    set_error(error, error_size, what);
                } else {
                    sprintf(what, "TLS with %.80s failed", host);
                    tls_message(what, rc, error, error_size);
                }
                exp__conn_close(conn);
                return NULL;
            }
        }
    }
#endif
    return conn;
}

long exp__conn_write(ExpConn *conn, const char *data, long len)
{
    long done = 0, n;

    while (done < len) {
#ifndef EXP_NO_TLS
        if (conn->tls) {
            n = mbedtls_ssl_write(&conn->ssl, (const unsigned char *) data + done, (size_t) (len - done));
            if (n == MBEDTLS_ERR_SSL_WANT_READ || n == MBEDTLS_ERR_SSL_WANT_WRITE) {
                continue;
            }
        } else
#endif
        {
            n = (long) send(conn->sock, data + done, (size_t) (len - done), EXP_SEND_FLAGS);
        }
        if (n <= 0) {
            return -1;
        }
        done += n;
    }
    return done;
}

long exp__conn_read(ExpConn *conn, char *buffer, long size)
{
    long n;

#ifndef EXP_NO_TLS
    if (conn->tls) {
        for (;;) {
            n = mbedtls_ssl_read(&conn->ssl, (unsigned char *) buffer, (size_t) size);
            if (n > 0) {
                return n;
            }
            if (n == MBEDTLS_ERR_SSL_WANT_READ || n == MBEDTLS_ERR_SSL_WANT_WRITE
#ifdef MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET
                || n == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET
#endif
                ) {
                continue;   /* TLS 1.3 sends tickets after the handshake: read on */
            }
            /* the end: close_notify, or the server closed the connection after the answer */
            return n == 0 || n == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || n == MBEDTLS_ERR_SSL_CONN_EOF ? 0 : -1;
        }
    }
#endif
    n = (long) recv(conn->sock, buffer, (size_t) size, 0);
    return n < 0 ? -1 : n;
}

void exp__conn_close(ExpConn *conn)
{
    if (conn == NULL) {
        return;
    }
#ifndef EXP_NO_TLS
    if (conn->tls) {
        mbedtls_ssl_close_notify(&conn->ssl);
        mbedtls_ssl_free(&conn->ssl);
    }
#endif
    if (conn->sock >= 0) {
        exp_closesocket(conn->sock);
    }
    free(conn);
}
