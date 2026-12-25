#include "tsuro_native.h"

#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_text(unsigned char *out, size_t cap, const char *text) {
    if (!out || cap == 0) return;
    size_t n = strlen(text);
    if (n >= cap) n = cap - 1;
    memcpy(out, text, n);
    out[n] = 0;
}

int tsuro_native_printers(unsigned char *out, size_t out_cap) {
    put_text(out, out_cap, "Impressao nativa indisponivel no Windows");
    return -1;
}

int tsuro_native_spool(const unsigned char *printer, size_t printer_len,
                       const unsigned char *pdf, size_t pdf_len,
                       const unsigned char *title, size_t title_len,
                       unsigned char *out, size_t out_cap) {
    (void)printer;
    (void)printer_len;
    (void)pdf;
    (void)pdf_len;
    (void)title;
    (void)title_len;
    put_text(out, out_cap, "Impressao nativa indisponivel no Windows");
    return -1;
}

int tsuro_native_verify_cms(const unsigned char *der, size_t der_len,
                            const unsigned char *content, size_t content_len,
                            unsigned char *out, size_t out_cap) {
    (void)der;
    (void)der_len;
    (void)content;
    (void)content_len;
    put_text(out, out_cap, "Verificacao criptografica indisponivel no Windows");
    return -1;
}
/* --- OS appearance probe for ThemePref.System (1 dark, 0 light, -1 unknown). --- */

int tsuro_native_prefers_dark(void) {
    const char *value = getenv("TSURO_OS_THEME");
    if (value && value[0]) {
        if (_stricmp(value, "dark") == 0) return 1;
        if (_stricmp(value, "light") == 0) return 0;
    }
    DWORD light = 1;
    DWORD size = sizeof(light);
    LONG r = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    if (r != ERROR_SUCCESS) return -1;
    return light == 0 ? 1 : 0;
}


/* --- SHA-256 of a downloaded update through Windows CNG. --- */

typedef struct {
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_HASH_HANDLE hash;
    PUCHAR object;
    ULONG hash_len;
} Sha256Ctx;

static void sha256_close(Sha256Ctx *ctx) {
    if (ctx->hash) BCryptDestroyHash(ctx->hash);
    if (ctx->object) free(ctx->object);
    if (ctx->alg) BCryptCloseAlgorithmProvider(ctx->alg, 0);
    memset(ctx, 0, sizeof(*ctx));
}

static int sha256_open(Sha256Ctx *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    ULONG result = 0;
    ULONG object_len = 0;
    if (BCryptOpenAlgorithmProvider(&ctx->alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0) return -1;
    if (BCryptGetProperty(ctx->alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object_len,
                          sizeof(object_len), &result, 0) < 0) {
        sha256_close(ctx);
        return -1;
    }
    if (BCryptGetProperty(ctx->alg, BCRYPT_HASH_LENGTH, (PUCHAR)&ctx->hash_len,
                          sizeof(ctx->hash_len), &result, 0) < 0 ||
        ctx->hash_len != 32u || object_len == 0) {
        sha256_close(ctx);
        return -1;
    }
    ctx->object = (PUCHAR)malloc(object_len);
    if (!ctx->object ||
        BCryptCreateHash(ctx->alg, &ctx->hash, ctx->object, object_len, NULL, 0, 0) < 0) {
        sha256_close(ctx);
        return -1;
    }
    return 0;
}

static int sha256_update(Sha256Ctx *ctx, const unsigned char *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        size_t remain = len - off;
        ULONG chunk = remain > (size_t)0x40000000u ? 0x40000000u : (ULONG)remain;
        if (BCryptHashData(ctx->hash, (PUCHAR)(data + off), chunk, 0) < 0) return -1;
        off += chunk;
    }
    return 0;
}

static int sha256_finish(Sha256Ctx *ctx, unsigned char *out) {
    unsigned char md[32];
    if (ctx->hash_len != 32u || BCryptFinishHash(ctx->hash, md, 32u, 0) < 0) return -1;
    static const char hex[] = "0123456789abcdef";
    for (unsigned int i = 0; i < 32u; i++) {
        out[2u * i] = (unsigned char)hex[md[i] >> 4];
        out[2u * i + 1u] = (unsigned char)hex[md[i] & 15u];
    }
    out[64] = 0;
    return 64;
}

/* Writes 64 lowercase hex digits and returns 64, or -1 on CNG failure. */
int tsuro_native_sha256(const unsigned char *data, size_t len, unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap < 65 || (!data && len > 0)) return -1;
    Sha256Ctx ctx;
    if (sha256_open(&ctx) != 0) return -1;
    int rc = -1;
    if (sha256_update(&ctx, data, len) == 0) rc = sha256_finish(&ctx, out);
    sha256_close(&ctx);
    return rc;
}

/* Streams the file in 64 KiB blocks through CNG and writes 64 lowercase hex
   digits, or returns -1 when the file cannot be read or CNG fails. */
int tsuro_native_sha256_file(const unsigned char *path, size_t path_len,
                             unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap < 65 || !path || path_len == 0 || path_len >= 4096) return -1;
    char file[4096];
    memcpy(file, path, path_len);
    file[path_len] = 0;
    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, (int)path_len, NULL, 0);
    if (wlen <= 0 || wlen >= 4096) return -1;
    wchar_t wfile[4096];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, (int)path_len, wfile, wlen) != wlen)
        return -1;
    wfile[wlen] = 0;
    FILE *fp = _wfopen(wfile, L"rb");
    if (!fp) return -1;
    Sha256Ctx ctx;
    if (sha256_open(&ctx) != 0) {
        fclose(fp);
        return -1;
    }
    unsigned char buf[65536];
    size_t got;
    int ok = 1;
    while (ok && (got = fread(buf, 1, sizeof(buf), fp)) > 0) {
        if (sha256_update(&ctx, buf, got) != 0) ok = 0;
    }
    if (ferror(fp)) ok = 0;
    fclose(fp);
    int rc = -1;
    if (ok && sha256_finish(&ctx, out) == 64) rc = 64;
    sha256_close(&ctx);
    return rc;
}

int tsuro_native_set_default_reader(void) {
    HINSTANCE r = ShellExecuteA(NULL, "open", "ms-settings:defaultapps", NULL, NULL,
                                SW_SHOWNORMAL);
    return ((intptr_t)r > 32) ? 4 : -1;
}
