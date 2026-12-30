#ifndef TSURO_NATIVE_H
#define TSURO_NATIVE_H

#include <stddef.h>

int tsuro_native_printers(unsigned char *out, size_t out_cap);
int tsuro_native_spool(const unsigned char *printer, size_t printer_len,
                       const unsigned char *pdf, size_t pdf_len,
                       const unsigned char *title, size_t title_len,
                       unsigned char *out, size_t out_cap);
int tsuro_native_verify_cms(const unsigned char *der, size_t der_len,
                            const unsigned char *content, size_t content_len,
                            unsigned char *out, size_t out_cap);
int tsuro_native_prefers_dark(void);
int tsuro_native_set_default_reader(void);
int tsuro_native_open_url(const unsigned char *url, size_t url_len);
int tsuro_native_sha256(const unsigned char *data, size_t len, unsigned char *out, size_t out_cap);
int tsuro_native_sha256_file(const unsigned char *path, size_t path_len, unsigned char *out, size_t out_cap);
int tsuro_native_install_open_handler(void);
int tsuro_native_take_open_path(unsigned char *out, size_t out_cap);

#endif
