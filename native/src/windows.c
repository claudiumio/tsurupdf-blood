#include "tsuro_native.h"

#include <windows.h>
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


int tsuro_native_sha256(const unsigned char *data, size_t len, unsigned char *out, size_t out_cap) {
    (void)data;
    (void)len;
    put_text(out, out_cap, "");
    return -1;
}

int tsuro_native_sha256_file(const unsigned char *path, size_t path_len, unsigned char *out, size_t out_cap) {
    (void)path;
    (void)path_len;
    put_text(out, out_cap, "");
    return -1;
}

int tsuro_native_set_default_reader(void) {
    HINSTANCE r = ShellExecuteA(NULL, "open", "ms-settings:defaultapps", NULL, NULL,
                                SW_SHOWNORMAL);
    return ((intptr_t)r > 32) ? 4 : -1;
}
