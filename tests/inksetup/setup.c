// A private-session package. The arguments choose a guest pair, independently
// of the ISA of the installer and of the Linux host. No child is launched.
#include "../package/files.h"
#include "payload.h"
API U RegOpenKeyExW(H, const W *, U, U, H *);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, H, H *, U *);
API U RegQueryValueExW(H, const W *, U *, U *, void *, U *);
API U RegQueryInfoKeyW(H, W *, U *, U *, U *, U *, U *, U *, U *, U *, U *, void *);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegCloseKey(H);
API U RegDeleteKeyW(H, const W *);
#define ROOT ((H)0xffffffff80000001ull)
#define TYPE L"Inchiki.Note.1"
#define CLASSES L"Software\\Classes\\"
#define OPEN CLASSES TYPE L"\\shell\\open"
#define PROGRAM L"C:\\Inchiki\\Note Pad.exe"
#define COMMAND L"\"" PROGRAM L"\" \"%1\""
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
typedef struct {
    const W *name;
    const B *data;
    U bytes;
} File;
#define APP(path, source)                                                                          \
    { path, source, sizeof source }
static const File normal[] = {APP(L"Inbox.exe", letterbox_x86_64),
                              APP(L"Note Pad.exe", inkpad_aarch64)};
static const File reverse[] = {APP(L"Inbox.exe", letterbox_aarch64),
                               APP(L"Note Pad.exe", inkpad_x86_64)};
_Static_assert(sizeof letterbox_x86_64 < sizeof buffer &&
                   sizeof letterbox_aarch64 < sizeof buffer &&
                   sizeof inkpad_x86_64 < sizeof buffer && sizeof inkpad_aarch64 < sizeof buffer,
               "allow a trailing byte when verifying");
typedef struct {
    const W *key;
    const W *data;
    U bytes, children;
} Setting;
static const Setting settings[] = {
    {CLASSES TYPE, 0, 0, 1},
    {CLASSES TYPE L"\\shell", 0, 0, 1},
    {OPEN, 0, 0, 1},
    {OPEN L"\\command", COMMAND, sizeof COMMAND, 0},
    {CLASSES L".ibd", TYPE, sizeof TYPE, 0},
};
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static const W *option(void) {
    const W *p = GetCommandLineW();
    int quoted = 0;
    while (*p && (quoted || (*p != ' ' && *p != '\t'))) {
        if (*p == '"')
            quoted = !quoted;
        p++;
    }
    while (*p == ' ' || *p == '\t')
        p++;
    return p;
}
static int correct_value(H key, const Setting *s) {
    U children = 0, count = 0;
    if (RegQueryInfoKeyW(key, 0, 0, 0, &children, 0, 0, &count, 0, 0, 0, 0) ||
        children != s->children || count != !!s->data)
        return 0;
    if (!s->data)
        return 1;
    W text[96];
    U size = sizeof text, type;
    if (RegQueryValueExW(key, 0, 0, &type, text, &size) || type != 1 || size != s->bytes)
        return 0;
    for (U i = 0; i < size / 2; ++i)
        if (text[i] != s->data[i])
            return 0;
    return 1;
}
static int intact(const File *pair) {
    for (U i = 0; i < 2; i++)
        if (!verify(pair[i].name, pair[i].data, pair[i].bytes))
            return 0;
    for (U i = 0; i < COUNT(settings); i++) {
        H key;
        if (RegOpenKeyExW(ROOT, settings[i].key, 0, 1, &key))
            return 0;
        int ok = correct_value(key, settings + i);
        if (RegCloseKey(key) || !ok)
            return 0;
    }
    return 1;
}
// Every key counted here was created by this invocation or checked
// immediately before removal. Never recurse or delete the shared parents.
static U undo(const File *pair, U files, U keys, U status) {
    while (keys)
        if (RegDeleteKeyW(ROOT, settings[--keys].key))
            return 6;
    while (files)
        if (!DeleteFileW(pair[--files].name))
            return 7;
    return status;
}
static U deploy(const File *pair) {
    for (U i = 0; i < 2; ++i) {
        U e = install(pair[i].name, pair[i].data, pair[i].bytes);
        if (e)
            return undo(pair, i, 0, e);
    }
    for (U i = 0; i < COUNT(settings); ++i) {
        const Setting *s = settings + i;
        H key;
        U created;
        U e = RegCreateKeyExW(ROOT, s->key, 0, 0, 0, 3, 0, &key, &created);
        if (e)
            return undo(pair, 2, i, 11);
        if (created != 1) {
            U failure = RegCloseKey(key) ? 12 : 183;
            return undo(pair, 2, i, failure);
        }
        if (s->data)
            e = RegSetValueExW(key, 0, 0, 1, s->data, s->bytes);
        if (RegCloseKey(key) || e)
            return undo(pair, 2, i + 1, 13);
    }
    if (!intact(pair))
        return undo(pair, 2, COUNT(settings), 14);
    return 0;
}
void start(void) {
    const W *arg = option();
    if (same(arg, L"--install-x64"))
        ExitProcess(deploy(normal));
    if (same(arg, L"--install-arm64"))
        ExitProcess(deploy(reverse));
    if (same(arg, L"--remove") || same(arg, L"--check")) {
        const File *current = intact(normal) ? normal : intact(reverse) ? reverse : 0;
        if (!current)
            ExitProcess(5);
        if (same(arg, L"--check"))
            ExitProcess(0);
        ExitProcess(undo(current, 2, COUNT(settings), 0));
    }
    ExitProcess(9);
}
