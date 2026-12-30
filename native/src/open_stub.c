#include "tsuro_native.h"

int tsuro_native_install_open_handler(void) {
    return 0;
}

int tsuro_native_take_open_path(unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    return 0;
}
