/* macOS only: drives the hook through the Objective-C runtime, without a window. */
#include "../src/macos_open.c"

#include <assert.h>

typedef id (*MsgId)(id, SEL);
typedef id (*MsgStr)(id, SEL, const char *);
typedef id (*MsgObj)(id, SEL, id);
typedef void (*MsgOpen)(id, SEL, id, id);

static id cls_msg(const char *cls, const char *sel) {
    return ((MsgId)objc_msgSend)((id)objc_getClass(cls), sel_registerName(sel));
}

static id string(const char *s) {
    return ((MsgStr)objc_msgSend)((id)objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), s);
}

static id array_of(id object) {
    return ((MsgObj)objc_msgSend)((id)objc_getClass("NSArray"), sel_registerName("arrayWithObject:"), object);
}

static void send_open(id delegate, const char *selector, id list) {
    ((MsgOpen)objc_msgSend)(delegate, sel_registerName(selector), nil, list);
}

static void expect_path(const char *want) {
    unsigned char out[OPEN_PATH_CAP];
    int n = tsuro_native_take_open_path(out, sizeof(out));
    assert(n == (int)strlen(want));
    assert(strcmp((const char *)out, want) == 0);
}

int main(void) {
    cls_msg("NSAutoreleasePool", "new");
    unsigned char out[OPEN_PATH_CAP];

    /* No delegate class yet: the hook reports failure. */
    assert(tsuro_native_install_open_handler() == 0);
    Class cls = objc_allocateClassPair(objc_getClass("NSObject"), "UiAppDelegate", 0);
    assert(cls);
    objc_registerClassPair(cls);
    assert(tsuro_native_install_open_handler() == 1);
    id delegate = cls_msg("UiAppDelegate", "new");

    id url = ((MsgObj)objc_msgSend)((id)objc_getClass("NSURL"), sel_registerName("fileURLWithPath:"), string("/tmp/a b.pdf"));
    send_open(delegate, "application:openURLs:", array_of(url));
    send_open(delegate, "application:openFiles:", array_of(string("/tmp/c.pdf")));
    expect_path("/tmp/a b.pdf");
    expect_path("/tmp/c.pdf");
    assert(tsuro_native_take_open_path(out, sizeof(out)) == 0);

    char path[OPEN_PATH_CAP + 1];
    memset(path, 'x', OPEN_PATH_CAP);
    path[OPEN_PATH_CAP] = 0;
    push_open_path(path);
    push_open_path("");
    assert(tsuro_native_take_open_path(out, sizeof(out)) == 0);

    for (int i = 0; i <= OPEN_QUEUE_MAX; i++) {
        snprintf(path, sizeof(path), "/tmp/%d.pdf", i);
        push_open_path(path);
    }
    for (int i = 1; i <= OPEN_QUEUE_MAX; i++) {
        snprintf(path, sizeof(path), "/tmp/%d.pdf", i);
        expect_path(path);
    }
    assert(tsuro_native_take_open_path(out, sizeof(out)) == 0);
    puts("macos_open ok");
    return 0;
}
