#include "../filehandoff/api.h"
typedef struct {
    D status, pad;
    Q result;
} Io;
typedef struct {
    D flags, pad;
    Q directory;
    D bytes;
    W chars[40];
} Rename;
_Static_assert(__builtin_offsetof(Rename, chars) == 20, "FILE_RENAME_INFO");
API int SetFileInformationByHandle(Q, D, const void *, D);
API D NtSetInformationFile(Q, Io *, const void *, D, D);
static D rename_to(Q h, int native, const W *name, D flags) {
    Rename r;
    r.flags = flags;
    r.pad = 0;
    r.directory = 0;
    D count = 0;
    do {
        CHECK(count < 40, 51);
        r.chars[count] = name[count];
    } while (name[count++]);
    r.bytes = 2 * (count - 1);
    if (native) {
        Io result;
        return NtSetInformationFile(h, &result, &r, 20 + 2 * count, 65);
    }
    return SetFileInformationByHandle(h, 22, &r, 20 + 2 * count) ? 0 : GetLastError();
}
static Q identity(Q h) {
    D info[13];
    CHECK(h != BAD && GetFileInformationByHandle(h, info), 52);
    return ((Q)info[11] << 32) | info[12];
}
