#ifdef __APPLE__
#include "tsuro_native.h"

#include <objc/message.h>
#include <objc/runtime.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

typedef struct OpenPathNode {
    char *path;
    struct OpenPathNode *next;
} OpenPathNode;

static pthread_mutex_t open_paths_mu = PTHREAD_MUTEX_INITIALIZER;
static OpenPathNode *open_paths_head = NULL;
static OpenPathNode *open_paths_tail = NULL;
static int open_handler_installed = 0;

static void push_open_path(const char *path) {
    if (!path || !path[0]) return;
    size_t len = strlen(path);
    char *copy = (char *)malloc(len + 1);
    if (!copy) return;
    memcpy(copy, path, len + 1);
    OpenPathNode *node = (OpenPathNode *)malloc(sizeof(*node));
    if (!node) {
        free(copy);
        return;
    }
    node->path = copy;
    node->next = NULL;
    pthread_mutex_lock(&open_paths_mu);
    if (open_paths_tail) {
        open_paths_tail->next = node;
    } else {
        open_paths_head = node;
    }
    open_paths_tail = node;
    pthread_mutex_unlock(&open_paths_mu);
}

static void push_url(id url) {
    if (!url) return;
    BOOL is_file = ((BOOL (*)(id, SEL))objc_msgSend)(url, sel_registerName("isFileURL"));
    if (!is_file) return;
    id path = ((id (*)(id, SEL))objc_msgSend)(url, sel_registerName("path"));
    if (!path) return;
    const char *utf8 = ((const char *(*)(id, SEL))objc_msgSend)(path, sel_registerName("UTF8String"));
    if (utf8) push_open_path(utf8);
}

static void push_url_array(id urls) {
    if (!urls) return;
    unsigned long count = ((unsigned long (*)(id, SEL))objc_msgSend)(urls, sel_registerName("count"));
    for (unsigned long i = 0; i < count; i++) {
        id url = ((id (*)(id, SEL, unsigned long))objc_msgSend)(urls, sel_registerName("objectAtIndex:"), i);
        push_url(url);
    }
}

static void push_path_array(id files) {
    if (!files) return;
    unsigned long count = ((unsigned long (*)(id, SEL))objc_msgSend)(files, sel_registerName("count"));
    for (unsigned long i = 0; i < count; i++) {
        id path = ((id (*)(id, SEL, unsigned long))objc_msgSend)(files, sel_registerName("objectAtIndex:"), i);
        if (!path) continue;
        const char *utf8 = ((const char *(*)(id, SEL))objc_msgSend)(path, sel_registerName("UTF8String"));
        if (utf8) push_open_path(utf8);
    }
}

static void ui_application_open_urls(id self, SEL _cmd, id urls) {
    (void)self;
    (void)_cmd;
    push_url_array(urls);
}

static void ui_application_open_files(id self, SEL _cmd, id files) {
    (void)self;
    (void)_cmd;
    push_path_array(files);
}

int tsuro_native_install_open_handler(void) {
    if (open_handler_installed) return 1;
    Class cls = objc_getClass("UiAppDelegate");
    if (!cls) return 0;
    int added = 0;
    if (class_addMethod(cls, sel_registerName("application:openURLs:"), (IMP)ui_application_open_urls, "v@:@")) added = 1;
    if (class_addMethod(cls, sel_registerName("application:openFiles:"), (IMP)ui_application_open_files, "v@:@")) added = 1;
    if (!added) return 0;
    open_handler_installed = 1;
    return 1;
}

int tsuro_native_take_open_path(unsigned char *out, size_t out_cap) {
    if (!out || out_cap == 0) return 0;
    out[0] = 0;
    pthread_mutex_lock(&open_paths_mu);
    OpenPathNode *node = open_paths_head;
    if (node) {
        open_paths_head = node->next;
        if (!open_paths_head) open_paths_tail = NULL;
    }
    pthread_mutex_unlock(&open_paths_mu);
    if (!node) return 0;
    size_t len = strlen(node->path);
    if (len >= out_cap) len = out_cap - 1;
    memcpy(out, node->path, len);
    out[len] = 0;
    free(node->path);
    free(node);
    return (int)len;
}
#endif
