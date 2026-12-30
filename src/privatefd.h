#pragma once
enum { StateNoFollow = Audit == 0xc000003e ? 0x20000 : 0x8000 };
// Keep parent resolution inside the launcher's chosen directory chain.
// Only the trusted launch path is used. No component comes from guest I/O.
// Legacy volumes keep their existing handling of intermediate symlinks.
static long open_private_fd(const char *path, int flags) {
    enum { StateDirectory = Audit == 0xc000003e ? 0x10000 : 0x4000 };
    const int search = 0x200000 | 0x80000 | StateNoFollow | StateDirectory;
    int base = -100;
    if (*path == '/') {
        base = call(OpenAt, -100, "/", search);
        if (base < 3)
            return base;
    }
    long result = -22;
    unsigned at = 0;
    while (at < 4096) {
        while (at < 4096 && path[at] == '/')
            at++;
        char component[256];
        unsigned length = 0;
        while (at < 4096 && path[at] && path[at] != '/') {
            if (length == sizeof component - 1)
                goto finish;
            component[length++] = path[at++];
        }
        if (!length || at == 4096 || (length == 2 && component[0] == '.' && component[1] == '.'))
            break;
        component[length] = 0;
        if (!path[at]) {
            result = sys(OpenAt, base, (long)component, flags, 0600, 0);
            break;
        }
        if (length == 1 && component[0] == '.')
            continue;
        long next = call(OpenAt, base, component, search);
        if (next < 3) {
            result = next;
            break;
        }
        if (base >= 3 && call(Close, base, 0, 0))
            path_close_error();
        base = next;
    }
finish:
    if (base >= 3 && call(Close, base, 0, 0))
        path_close_error();
    return result;
}
