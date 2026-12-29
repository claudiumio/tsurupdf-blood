#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "tsuro_native.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void put_text(unsigned char *out, size_t cap, const char *text) {
    if (!out || cap == 0) return;
    size_t n = strlen(text);
    if (n >= cap) n = cap - 1;
    memcpy(out, text, n);
    out[n] = 0;
}

static size_t append_bytes(unsigned char *out, size_t cap, size_t used,
                           const char *text, size_t len) {
    if (!out || cap == 0) return 0;
    if (used >= cap - 1) {
        out[cap - 1] = 0;
        return cap - 1;
    }
    size_t room = cap - 1 - used;
    if (len > room) len = room;
    memcpy(out + used, text, len);
    used += len;
    out[used] = 0;
    return used;
}

static size_t append_clean(unsigned char *out, size_t cap, size_t used,
                           const char *text) {
    if (!out || cap == 0) return 0;
    for (size_t i = 0; text[i]; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c < 0x20 || c == 0x7f) c = ' ';
        if (used + 1 >= cap) {
            out[cap - 1] = 0;
            return cap - 1;
        }
        out[used++] = c;
    }
    out[used] = 0;
    return used;
}

/* --- CUPS, loaded dynamically so no CUPS headers are required at build time. --- */

typedef struct CupsDest {
    char *name;
    char *instance;
    int is_default;
    int num_options;
    void *options;
} CupsDest;

typedef int (*CupsGetDestsFn)(CupsDest **dests);
typedef void (*CupsFreeDestsFn)(int num_dests, CupsDest *dests);
typedef const char *(*CupsLastErrorStringFn)(void);
typedef int (*CupsPrintFileFn)(const char *printer, const char *filename,
                               const char *title, int num_options,
                               void *options);

typedef struct {
    CupsGetDestsFn get_dests;
    CupsFreeDestsFn free_dests;
    CupsLastErrorStringFn last_error_string;
    CupsPrintFileFn print_file;
} CupsApi;

static CupsApi cups;
static int cups_state = 0;

static int load_cups(void) {
    if (cups_state != 0) return cups_state;
    cups_state = -1;
    const char *names[] = {
        "libcups.so.2",
        "/usr/lib/x86_64-linux-gnu/libcups.so.2",
        "/usr/lib64/libcups.so.2",
        "/usr/lib/libcups.so.2",
        "libcups.2.dylib",
        "/usr/lib/libcups.2.dylib",
        "libcups.dylib",
        NULL,
    };
    void *h = NULL;
    for (int i = 0; names[i]; i++) {
        h = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        if (h) break;
    }
    if (!h) return cups_state;

    cups.get_dests = (CupsGetDestsFn)dlsym(h, "cupsGetDests");
    cups.free_dests = (CupsFreeDestsFn)dlsym(h, "cupsFreeDests");
    cups.last_error_string = (CupsLastErrorStringFn)dlsym(h, "cupsLastErrorString");
    cups.print_file = (CupsPrintFileFn)dlsym(h, "cupsPrintFile");
    if (!cups.get_dests || !cups.free_dests || !cups.print_file) {
        dlclose(h);
        memset(&cups, 0, sizeof(cups));
        return cups_state;
    }
    cups_state = 1;
    return cups_state;
}

int tsuro_native_printers(unsigned char *out, size_t out_cap) {
    if (!out || out_cap == 0) return -1;
    out[0] = 0;
    if (load_cups() != 1) {
        put_text(out, out_cap, "CUPS indisponivel neste sistema");
        return -1;
    }
    CupsDest *dests = NULL;
    int n = cups.get_dests(&dests);
    if (n < 0) n = 0;
    size_t used = 0;
    for (int i = 0; i < n; i++) {
        if (!dests[i].name || !dests[i].name[0]) continue;
        if (dests[i].is_default) {
            used = append_bytes(out, out_cap, used, "1\t", 2);
        } else {
            used = append_bytes(out, out_cap, used, "0\t", 2);
        }
        used = append_clean(out, out_cap, used, dests[i].name);
        used = append_bytes(out, out_cap, used, "\n", 1);
    }
    if (dests) cups.free_dests(n, dests);
    if (used < out_cap) out[used] = 0;
    return used > (size_t)INT_MAX ? INT_MAX : (int)used;
}

int tsuro_native_spool(const unsigned char *printer, size_t printer_len,
                       const unsigned char *pdf, size_t pdf_len,
                       const unsigned char *title, size_t title_len,
                       unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap == 0 || !printer || printer_len == 0 ||
        !pdf || pdf_len == 0) {
        put_text(out, out_cap, "Trabalho de impressao invalido");
        return -1;
    }
    if (load_cups() != 1) {
        put_text(out, out_cap, "CUPS indisponivel neste sistema");
        return -1;
    }

    char *printer_s = (char *)malloc(printer_len + 1);
    if (!printer_s) {
        put_text(out, out_cap, "Sem memoria para imprimir");
        return -1;
    }
    memcpy(printer_s, printer, printer_len);
    printer_s[printer_len] = 0;

    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0] || strlen(tmp) > 900) tmp = "/tmp";
    char path[1024];
    snprintf(path, sizeof(path), "%s/tsuro-print-XXXXXX", tmp);
    int fd = mkstemp(path);
    if (fd < 0) {
        int e = errno;
        char msg[160];
        snprintf(msg, sizeof(msg), "Nao foi possivel criar arquivo temporario: %s", strerror(e));
        put_text(out, out_cap, msg);
        free(printer_s);
        return -1;
    }

    size_t off = 0;
    int write_failed = 0;
    while (off < pdf_len) {
        ssize_t w = write(fd, pdf + off, pdf_len - off);
        if (w < 0) {
            if (errno == EINTR) continue;
            write_failed = errno;
            break;
        }
        if (w == 0) {
            write_failed = EIO;
            break;
        }
        off += (size_t)w;
    }
    close(fd);
    if (write_failed) {
        char msg[160];
        snprintf(msg, sizeof(msg), "Falha ao gravar arquivo temporario: %s", strerror(write_failed));
        put_text(out, out_cap, msg);
        unlink(path);
        free(printer_s);
        return -1;
    }

    size_t title_cap = title_len + 1;
    if (title_cap < 9) title_cap = 9;
    char *title_s = (char *)malloc(title_cap);
    if (!title_s) {
        put_text(out, out_cap, "Sem memoria para imprimir");
        unlink(path);
        free(printer_s);
        return -1;
    }
    if (title && title_len > 0) memcpy(title_s, title, title_len);
    title_s[title_len] = 0;
    if (title_s[0] == 0) memcpy(title_s, "TsuruPDF", 9);

    int job = cups.print_file(printer_s, path, title_s, 0, NULL);
    unlink(path);
    free(title_s);
    free(printer_s);
    if (job <= 0) {
        const char *err = cups.last_error_string ? cups.last_error_string() : NULL;
        if (err && err[0]) {
            char msg[256];
            snprintf(msg, sizeof(msg), "CUPS: %s", err);
            put_text(out, out_cap, msg);
        } else {
            put_text(out, out_cap, "Nao foi possivel enviar o trabalho a impressora");
        }
        return -1;
    }
    return job;
}

/* --- OpenSSL libcrypto, loaded dynamically for detached CMS/PKCS#7 verification. --- */

typedef void *(*D2iPkcs7Fn)(void **px, const unsigned char **in, long len);
typedef void (*Pkcs7FreeFn)(void *p7);
typedef int (*Pkcs7VerifyFn)(void *p7, void *certs, void *store, void *indata,
                             void *out, int flags);
typedef void *(*Pkcs7Get0SignersFn)(void *p7, void *certs, int flags);
typedef int (*SkNumFn)(const void *st);
typedef void *(*SkValueFn)(const void *st, int i);
typedef void (*SkFreeFn)(void *st);
typedef void *(*X509GetSubjectNameFn)(const void *x509);
typedef char *(*X509NameOnelineFn)(const void *name, char *buf, int size);
typedef const void *(*X509GetTimeFn)(const void *x509);
typedef int (*X509CmpCurrentTimeFn)(const void *tm);
typedef void *(*BioNewMemBufFn)(const void *buf, int len);
typedef void *(*BioNewFn)(void *method);
typedef void *(*BioSMemFn)(void);
typedef void (*BioFreeFn)(void *bio);
typedef unsigned long (*ErrGetErrorFn)(void);
typedef void (*ErrErrorStringNFn)(unsigned long e, char *buf, size_t len);
typedef const void *(*EvpSha256Fn)(void);
typedef int (*EvpDigestFn)(const void *data, size_t count, unsigned char *md,
                           unsigned int *size, const void *type, void *impl);
typedef void *(*EvpMdCtxNewFn)(void);
typedef void (*EvpMdCtxFreeFn)(void *ctx);
typedef int (*EvpDigestInitExFn)(void *ctx, const void *type, void *impl);
typedef int (*EvpDigestUpdateFn)(void *ctx, const void *data, size_t count);
typedef int (*EvpDigestFinalExFn)(void *ctx, unsigned char *md, unsigned int *size);

typedef struct {
    D2iPkcs7Fn d2i_pkcs7;
    Pkcs7FreeFn pkcs7_free;
    Pkcs7VerifyFn pkcs7_verify;
    Pkcs7Get0SignersFn pkcs7_get0_signers;
    SkNumFn sk_num;
    SkValueFn sk_value;
    SkFreeFn sk_free;
    X509GetSubjectNameFn x509_get_subject_name;
    X509NameOnelineFn x509_name_oneline;
    X509GetTimeFn x509_get0_not_before;
    X509GetTimeFn x509_get0_not_after;
    X509CmpCurrentTimeFn x509_cmp_current_time;
    BioNewMemBufFn bio_new_mem_buf;
    BioNewFn bio_new;
    BioSMemFn bio_s_mem;
    BioFreeFn bio_free;
    ErrGetErrorFn err_get_error;
    ErrErrorStringNFn err_error_string_n;
    EvpSha256Fn evp_sha256;
    EvpDigestFn evp_digest;
    EvpMdCtxNewFn evp_md_ctx_new;
    EvpMdCtxFreeFn evp_md_ctx_free;
    EvpDigestInitExFn evp_digest_init_ex;
    EvpDigestUpdateFn evp_digest_update;
    EvpDigestFinalExFn evp_digest_final_ex;
} CryptoApi;

static CryptoApi crypto;
static int crypto_state = 0;

static void *sym_any(void *h, const char *a, const char *b) {
    void *p = dlsym(h, a);
    if (!p && b) p = dlsym(h, b);
    return p;
}

static int load_crypto(void) {
    if (crypto_state != 0) return crypto_state;
    crypto_state = -1;
    const char *names[] = {
        "libcrypto.so.3",
        "libcrypto.so.1.1",
        "/usr/lib/x86_64-linux-gnu/libcrypto.so.3",
        "/usr/lib64/libcrypto.so.3",
        "/usr/lib/libcrypto.so.3",
        "libcrypto.so",
        "/usr/lib/libcrypto.3.dylib",
        "libcrypto.3.dylib",
        "/opt/homebrew/opt/openssl@3/lib/libcrypto.3.dylib",
        "/usr/local/opt/openssl@3/lib/libcrypto.3.dylib",
        "/opt/homebrew/lib/libcrypto.3.dylib",
        "/usr/local/lib/libcrypto.3.dylib",
        "/usr/lib/libcrypto.dylib",
        "libcrypto.dylib",
        "/opt/homebrew/opt/openssl/lib/libcrypto.dylib",
        "/usr/local/opt/openssl/lib/libcrypto.dylib",
        NULL,
    };
    void *h = NULL;
    for (int i = 0; names[i]; i++) {
        h = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        if (h) break;
    }
    if (!h) return crypto_state;

    crypto.d2i_pkcs7 = (D2iPkcs7Fn)sym_any(h, "d2i_PKCS7", NULL);
    crypto.pkcs7_free = (Pkcs7FreeFn)sym_any(h, "PKCS7_free", NULL);
    crypto.pkcs7_verify = (Pkcs7VerifyFn)sym_any(h, "PKCS7_verify", NULL);
    crypto.pkcs7_get0_signers = (Pkcs7Get0SignersFn)sym_any(h, "PKCS7_get0_signers", NULL);
    crypto.sk_num = (SkNumFn)sym_any(h, "OPENSSL_sk_num", "sk_num");
    crypto.sk_value = (SkValueFn)sym_any(h, "OPENSSL_sk_value", "sk_value");
    crypto.sk_free = (SkFreeFn)sym_any(h, "OPENSSL_sk_free", "sk_free");
    crypto.x509_get_subject_name = (X509GetSubjectNameFn)sym_any(h, "X509_get_subject_name", NULL);
    crypto.x509_name_oneline = (X509NameOnelineFn)sym_any(h, "X509_NAME_oneline", NULL);
    crypto.x509_get0_not_before = (X509GetTimeFn)sym_any(h, "X509_get0_notBefore", "X509_get_notBefore");
    crypto.x509_get0_not_after = (X509GetTimeFn)sym_any(h, "X509_get0_notAfter", "X509_get_notAfter");
    crypto.x509_cmp_current_time = (X509CmpCurrentTimeFn)sym_any(h, "X509_cmp_current_time", NULL);
    crypto.bio_new_mem_buf = (BioNewMemBufFn)sym_any(h, "BIO_new_mem_buf", NULL);
    crypto.bio_new = (BioNewFn)sym_any(h, "BIO_new", NULL);
    crypto.bio_s_mem = (BioSMemFn)sym_any(h, "BIO_s_mem", NULL);
    crypto.bio_free = (BioFreeFn)sym_any(h, "BIO_free", NULL);
    crypto.err_get_error = (ErrGetErrorFn)sym_any(h, "ERR_get_error", NULL);
    crypto.err_error_string_n = (ErrErrorStringNFn)sym_any(h, "ERR_error_string_n", NULL);
    crypto.evp_sha256 = (EvpSha256Fn)sym_any(h, "EVP_sha256", NULL);
    crypto.evp_digest = (EvpDigestFn)sym_any(h, "EVP_Digest", NULL);
    crypto.evp_md_ctx_new = (EvpMdCtxNewFn)sym_any(h, "EVP_MD_CTX_new", NULL);
    crypto.evp_md_ctx_free = (EvpMdCtxFreeFn)sym_any(h, "EVP_MD_CTX_free", NULL);
    crypto.evp_digest_init_ex = (EvpDigestInitExFn)sym_any(h, "EVP_DigestInit_ex", NULL);
    crypto.evp_digest_update = (EvpDigestUpdateFn)sym_any(h, "EVP_DigestUpdate", NULL);
    crypto.evp_digest_final_ex = (EvpDigestFinalExFn)sym_any(h, "EVP_DigestFinal_ex", NULL);

    if (!crypto.d2i_pkcs7 || !crypto.pkcs7_free || !crypto.pkcs7_verify ||
        !crypto.bio_new_mem_buf || !crypto.bio_free || !crypto.x509_get_subject_name ||
        !crypto.x509_name_oneline) {
        dlclose(h);
        memset(&crypto, 0, sizeof(crypto));
        return crypto_state;
    }
    crypto_state = 1;
    return crypto_state;
}

static void crypto_error_detail(char *buf, size_t cap) {
    if (!buf || cap == 0) return;
    buf[0] = 0;
    if (!crypto.err_get_error || !crypto.err_error_string_n) return;
    unsigned long e = crypto.err_get_error();
    if (e) crypto.err_error_string_n(e, buf, cap);
}

int tsuro_native_verify_cms(const unsigned char *der, size_t der_len,
                            const unsigned char *content, size_t content_len,
                            unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap == 0) return -1;
    if (!der || der_len == 0) {
        put_text(out, out_cap, "Assinatura sem conteudo CMS");
        return 2;
    }
    if (content_len > (size_t)INT_MAX || der_len > (size_t)LONG_MAX) {
        put_text(out, out_cap, "Documento grande demais para verificacao");
        return 2;
    }
    if (!content || content_len == 0) {
        put_text(out, out_cap, "Conteudo assinado ausente");
        return 2;
    }
    if (load_crypto() != 1) {
        put_text(out, out_cap, "OpenSSL indisponivel neste sistema");
        return -1;
    }

    const unsigned char *p = der;
    void *p7 = crypto.d2i_pkcs7(NULL, &p, (long)der_len);
    if (!p7) {
        char detail[200];
        crypto_error_detail(detail, sizeof(detail));
        char msg[256];
        snprintf(msg, sizeof(msg), "CMS invalido ou nao suportado%s%s",
                 detail[0] ? ": " : "", detail);
        put_text(out, out_cap, msg);
        return 2;
    }

    char subject[512];
    subject[0] = 0;
    int clock_code = 0;
    if (crypto.pkcs7_get0_signers && crypto.sk_num && crypto.sk_value && crypto.sk_free) {
        void *signers = crypto.pkcs7_get0_signers(p7, NULL, 0);
        if (signers) {
            int n = crypto.sk_num(signers);
            if (n > 0) {
                void *cert = crypto.sk_value(signers, 0);
                if (cert) {
                    void *name = crypto.x509_get_subject_name(cert);
                    if (name) crypto.x509_name_oneline(name, subject, (int)sizeof(subject));
                    if (crypto.x509_get0_not_before && crypto.x509_get0_not_after &&
                        crypto.x509_cmp_current_time) {
                        const void *not_before = crypto.x509_get0_not_before(cert);
                        const void *not_after = crypto.x509_get0_not_after(cert);
                        if (not_before && not_after) {
                            if (crypto.x509_cmp_current_time(not_before) > 0) {
                                clock_code = 4;
                            } else if (crypto.x509_cmp_current_time(not_after) < 0) {
                                clock_code = 3;
                            }
                        }
                    }
                }
            }
            crypto.sk_free(signers);
        }
    }

    void *bio = crypto.bio_new_mem_buf(content, (int)content_len);
    if (!bio) {
        crypto.pkcs7_free(p7);
        put_text(out, out_cap, "Falha ao preparar conteudo assinado");
        return 1;
    }

    size_t used = 0;
    if (subject[0]) {
        used = append_bytes(out, out_cap, used, "subject=", 8);
        used = append_clean(out, out_cap, used, subject);
        used = append_bytes(out, out_cap, used, "\n", 1);
    }

    int ok = crypto.pkcs7_verify(p7, NULL, NULL, bio, NULL, 0x20 | 0x80);
    crypto.bio_free(bio);
    crypto.pkcs7_free(p7);

    if (ok == 1) {
        if (clock_code != 0) {
            const char *clock_detail = clock_code == 4
                ? "certificate_not_yet_valid" : "certificate_expired";
            used = append_bytes(out, out_cap, used, "detail=", 7);
            used = append_clean(out, out_cap, used, clock_detail);
            used = append_bytes(out, out_cap, used, "\n", 1);
            return clock_code;
        }
        return 0;
    }

    char detail[200];
    crypto_error_detail(detail, sizeof(detail));
    if (detail[0]) {
        used = append_bytes(out, out_cap, used, "detail=", 7);
        used = append_clean(out, out_cap, used, detail);
        used = append_bytes(out, out_cap, used, "\n", 1);
    }
    return 1;
}
/* --- SHA-256 of a downloaded update. --- */

/* Writes 64 lowercase hex digits and returns 64, or -1 without libcrypto. */
int tsuro_native_sha256(const unsigned char *data, size_t len, unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap < 65 || (!data && len > 0)) return -1;
    if (load_crypto() != 1 || !crypto.evp_sha256 || !crypto.evp_digest) return -1;
    unsigned char md[64];
    unsigned int n = 0;
    if (crypto.evp_digest(data, len, md, &n, crypto.evp_sha256(), NULL) != 1 || n != 32) return -1;
    static const char hex[] = "0123456789abcdef";
    for (unsigned int i = 0; i < n; i++) {
        out[2 * i] = (unsigned char)hex[md[i] >> 4];
        out[2 * i + 1] = (unsigned char)hex[md[i] & 15];
    }
    out[64] = 0;
    return 64;
}

/* Streams the file in 64 KiB blocks through libcrypto and writes 64 lowercase
   hex digits, or returns -1 when the file or libcrypto is unavailable. */
int tsuro_native_sha256_file(const unsigned char *path, size_t path_len,
                             unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap < 65 || !path || path_len == 0 || path_len >= 4096) return -1;
    char file[4096];
    memcpy(file, path, path_len);
    file[path_len] = 0;
    if (load_crypto() != 1 || !crypto.evp_sha256 || !crypto.evp_md_ctx_new ||
        !crypto.evp_md_ctx_free || !crypto.evp_digest_init_ex ||
        !crypto.evp_digest_update || !crypto.evp_digest_final_ex) return -1;
    FILE *fp = fopen(file, "rb");
    if (!fp) return -1;
    void *ctx = crypto.evp_md_ctx_new();
    if (!ctx) {
        fclose(fp);
        return -1;
    }
    int ok = crypto.evp_digest_init_ex(ctx, crypto.evp_sha256(), NULL);
    unsigned char buf[65536];
    while (ok == 1) {
        size_t got = fread(buf, 1, sizeof(buf), fp);
        if (got == 0) break;
        ok = crypto.evp_digest_update(ctx, buf, got);
    }
    int read_err = ferror(fp);
    fclose(fp);
    unsigned char md[64];
    unsigned int n = 0;
    if (!ok || read_err || crypto.evp_digest_final_ex(ctx, md, &n) != 1 || n != 32) {
        crypto.evp_md_ctx_free(ctx);
        return -1;
    }
    crypto.evp_md_ctx_free(ctx);
    static const char hex[] = "0123456789abcdef";
    for (unsigned int i = 0; i < n; i++) {
        out[2 * i] = (unsigned char)hex[md[i] >> 4];
        out[2 * i + 1] = (unsigned char)hex[md[i] & 15];
    }
    out[64] = 0;
    return 64;
}

/* --- Default PDF reader registration. --- */

#ifdef __APPLE__
int tsuro_native_set_default_reader(void) {
    return 3;
}
#else
static int reader_desktop_entry_in(const char *base) {
    if (!base || !base[0]) return 0;
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/applications/tsurupdf.desktop", base);
    if (n <= 0 || (size_t)n >= sizeof(path)) return 0;
    return access(path, R_OK) == 0;
}

static int reader_desktop_entry_installed(void) {
    const char *data_home = getenv("XDG_DATA_HOME");
    if (data_home && data_home[0]) {
        if (reader_desktop_entry_in(data_home)) return 1;
    } else {
        const char *home = getenv("HOME");
        if (home && home[0]) {
            char base[900];
            int n = snprintf(base, sizeof(base), "%s/.local/share", home);
            if (n > 0 && (size_t)n < sizeof(base) && reader_desktop_entry_in(base)) return 1;
        }
    }
    const char *dirs = getenv("XDG_DATA_DIRS");
    if (!dirs || !dirs[0]) dirs = "/usr/local/share:/usr/share:/app/share";
    const char *p = dirs;
    while (*p) {
        const char *end = strchr(p, ':');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len > 0 && len < 1024) {
            char base[1024];
            memcpy(base, p, len);
            base[len] = 0;
            if (reader_desktop_entry_in(base)) return 1;
        }
        if (!end) break;
        p = end + 1;
    }
    return 0;
}

int tsuro_native_set_default_reader(void) {
    if (!reader_desktop_entry_installed()) return 1;
    pid_t pid = fork();
    if (pid < 0) return 2;
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > 2) close(devnull);
        }
        execlp("xdg-mime", "xdg-mime", "default", "tsurupdf.desktop", "application/pdf",
               (char *)NULL);
        _exit(127);
    }
    /* Bound the click wait so a stuck xdg-mime cannot freeze the window. */
    int status = 0;
    int done = 0;
    int elapsed_ms = 0;
    while (!done && elapsed_ms < 1000) {
        pid_t waited = waitpid(pid, &status, WNOHANG);
        if (waited == pid) {
            done = 1;
            break;
        }
        if (waited < 0) {
            if (errno == EINTR) continue;
            return 2;
        }
        struct timespec pause = { 0, 10 * 1000 * 1000 };
        if (nanosleep(&pause, NULL) < 0 && errno != EINTR) return 2;
        elapsed_ms += 10;
    }
    if (!done) {
        kill(pid, SIGKILL);
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) return 2;
        }
        return 2;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 0;
    return 2;
}
#endif

/* --- Opening external links (http, https, mailto, tel only). --- */

static int url_scheme_allowed(const char *url, size_t len) {
    static const char *const schemes[] = {"http:", "https:", "mailto:", "tel:"};
    if (!url || len == 0 || len > 4096 || memchr(url, 0, len) != NULL) return 0;
    for (size_t s = 0; s < sizeof(schemes) / sizeof(schemes[0]); s++) {
        size_t n = strlen(schemes[s]);
        if (len <= n) continue;
        size_t i = 0;
        for (; i < n; i++) {
            unsigned char c = (unsigned char)url[i];
            if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
            if (c != (unsigned char)schemes[s][i]) break;
        }
        if (i == n) return 1;
    }
    return 0;
}

/* Opens an allowed URL with the system handler (open on macOS, xdg-open on
   Linux) without a shell, so the URL is never interpreted by a command line.
   Returns 0 when the opener ran or is still running, -1 on a rejected URL or
   failure. */
int tsuro_native_open_url(const unsigned char *url, size_t url_len) {
    if (!url_scheme_allowed((const char *)url, url_len)) return -1;
    char buf[4100];
    if (url_len >= sizeof(buf)) return -1;
    memcpy(buf, url, url_len);
    buf[url_len] = 0;
#ifdef __APPLE__
    const char *opener = "open";
#else
    const char *opener = "xdg-open";
#endif
    int fds[2];
    if (pipe(fds) != 0) return -1;
    /* Close-on-exec on the write end: a successful exec closes it and the
       parent reads EOF; a failed exec writes its errno instead. */
    int fd_flags = fcntl(fds[1], F_GETFD);
    if (fd_flags >= 0) {
        int set = fcntl(fds[1], F_SETFD, fd_flags | FD_CLOEXEC);
        (void)set;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return -1;
    }
    if (pid == 0) {
        close(fds[0]);
        /* Double fork so the opener is reparented to init and reaped there,
           never left as a zombie of the app. */
        pid_t detached = fork();
        if (detached != 0) {
            close(fds[1]);
            _exit(detached < 0 ? 126 : 0);
        }
        setsid();
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > 2) close(devnull);
        }
        execlp(opener, opener, buf, (char *)NULL);
        int exec_errno = errno;
        ssize_t wrote = write(fds[1], &exec_errno, sizeof(exec_errno));
        (void)wrote;
        _exit(127);
    }
    close(fds[1]);
    int exec_errno = 0;
    ssize_t got = 0;
    do {
        got = read(fds[0], &exec_errno, sizeof(exec_errno));
    } while (got < 0 && errno == EINTR);
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    if (!(WIFEXITED(status) && WEXITSTATUS(status) == 0)) return -1;
    if (got == (ssize_t)sizeof(exec_errno)) return -1;
    return 0;
}

/* --- OS appearance probe for ThemePref.System (1 dark, 0 light, -1 unknown). --- */

static int env_prefers_dark(void) {
    const char *value = getenv("TSURO_OS_THEME");
    if (!value || !value[0]) return -1;
    char low[16];
    size_t n = strlen(value);
    if (n >= sizeof(low)) n = sizeof(low) - 1;
    for (size_t i = 0; i < n; i++) {
        char c = value[i];
        low[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    }
    low[n] = 0;
    if (strstr(low, "dark")) return 1;
    if (strstr(low, "light")) return 0;
    return -1;
}

static int probe_dark_command(const char *cmd, int *known) {
    *known = 0;
    FILE *pipe = popen(cmd, "r");
    if (!pipe) return -1;
    char buf[256];
    int saw = 0;
    int dark = 0;
    while (fgets(buf, sizeof(buf), pipe)) {
        saw = 1;
        char low[256];
        size_t n = strlen(buf);
        if (n >= sizeof(low)) n = sizeof(low) - 1;
        for (size_t i = 0; i < n; i++) {
            char c = buf[i];
            low[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        }
        low[n] = 0;
        if (strstr(low, "dark")) dark = 1;
    }
    int status = pclose(pipe);
    if (saw && status == 0) *known = 1;
    return dark;
}

int tsuro_native_prefers_dark(void) {
    int env = env_prefers_dark();
    if (env >= 0) return env;
#ifdef __APPLE__
    int known = 0;
    int dark = probe_dark_command("defaults read -g AppleInterfaceStyle 2>/dev/null", &known);
    if (dark) return 1;
    if (known) return 0;
    return -1;
#else
    int known = 0;
    int dark = probe_dark_command("gsettings get org.gnome.desktop.interface color-scheme 2>/dev/null", &known);
    if (known) {
        if (dark) return 1;
        int theme_known = 0;
        int theme_dark = probe_dark_command("gsettings get org.gnome.desktop.interface gtk-theme 2>/dev/null", &theme_known);
        if (theme_known) return theme_dark ? 1 : 0;
        return 0;
    }
    const char *gtk = getenv("GTK_THEME");
    if (gtk && gtk[0]) {
        char low[128];
        size_t n = strlen(gtk);
        if (n >= sizeof(low)) n = sizeof(low) - 1;
        for (size_t i = 0; i < n; i++) {
            char c = gtk[i];
            low[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        }
        low[n] = 0;
        return strstr(low, "dark") ? 1 : 0;
    }
    return -1;
#endif
}
