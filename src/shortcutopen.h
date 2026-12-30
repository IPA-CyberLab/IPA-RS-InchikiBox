// Same read and validation for ShellExecute and IPersistFile.
// The caller cannot see a partially parsed or still-open object.
#pragma once
#include "shellread.h"
// The maximum is 3784 bytes: fixed header, local LinkInfo with an ASCII
// and a wide path, four counted wide strings, one environment block and
// the final zero. Only the writer's canonical variant supports edits.
enum { ShellLinkMax = 76 + 59 + 259 * 3 + 4 * 520 + 788 + 4 };
_Static_assert(ShellLinkMax <= FileBytes, "shortcut fits one bounded transfer");
static u32 read_shortcut(const Name *path, u32 access, u32 share, ShellLinkValues *value) {
    u32 error = 0;
    Message m = {.op = OpenDisk, .a = access, .b = share, .c = 3};
    put_path(&m, path);
    u64 h = rpc(&m);
    if (h == ~0ul)
        return last_error;
    m = (Message){.op = SizeDisk, .value = h};
    if (!rpc(&m))
        error = last_error;
    else if (m.b || !m.a || m.a > ShellLinkMax)
        error = BadExe;
    else {
        unsigned n = m.a;
        m = (Message){.op = ReadAtDisk, .value = h, .n = n, .c = 1};
        if (!rpc(&m))
            error = last_error;
        else if (m.n != n || shell_link_read(value, m.data, n) != n)
            error = BadExe;
    }
    m = (Message){.op = CloseObject, .value = h};
    if (!rpc(&m) && !error)
        error = last_error;
    return error;
}
