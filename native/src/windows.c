#include "tsuro_native.h"

#include <stdio.h>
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
