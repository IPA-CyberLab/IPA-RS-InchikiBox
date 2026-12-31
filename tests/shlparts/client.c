// String operations only. No names from this table go to filesystem APIs.
#include "../pathslots/output.h"
API int PathIsRelativeW(const W *);
API int PathIsFileSpecW(const W *);
API int PathIsRootW(const W *);
API int PathIsUNCW(const W *);
API int PathGetDriveNumberW(const W *);
API const W *PathFindFileNameW(const W *);
API const W *PathFindExtensionW(const W *);
API const W *PathFindNextComponentW(const W *);
API const W *PathSkipRootW(const W *);
API int PathRemoveFileSpecW(W *);
API W *PathRemoveBackslashW(W *);
API int PathStripToRootW(W *);
static const W examples[][40] = {L"",
                                 L"leaf",
                                 L"file.txt",
                                 L"file.x y",
                                 L".profile",
                                 L"z:",
                                 L"C:leaf",
                                 L"C:\\",
                                 L"\\",
                                 L"\\file",
                                 L"dir\\",
                                 L"dir\\sub\\",
                                 L"a.b/name",
                                 L"C:\\表\\file.ext",
                                 L"C:/a.b/c",
                                 L"\\\\box",
                                 L"\\\\box\\drive",
                                 L"\\\\box\\drive\\file"};
static W work[260];
static W *copy(const W *s) {
    for (D i = 0; i < 40; i++) {
        work[i] = s[i];
        if (!s[i])
            return work;
    }
    ExitProcess(10);
}
static void field(D value) {
    append(",");
    number(value);
}
static void offset(const W *s, const W *p) {
    if (!p) {
        field(99);
        return;
    }
    CHECK((Q)p >= (Q)s && (Q)p <= (Q)(s + 39), 11);
    field(((Q)p - (Q)s) / 2);
}
static void changed(int result) {
    D n = 0;
    while (n < 40 && work[n])
        ++n;
    CHECK(n < 40, 12);
    field(n + (result ? 40 : 0));
}
void start(void) {
    for (D i = 0; i < sizeof examples / sizeof examples[0]; ++i) {
        const W *s = examples[i];
        if (i)
            append("/");
        number(!!PathIsRelativeW(s) + 2 * !!PathIsFileSpecW(s) + 4 * !!PathIsRootW(s) +
               8 * !!PathIsUNCW(s) + 16 * (1 + PathGetDriveNumberW(s)));
        offset(s, PathFindFileNameW(s));
        offset(s, PathFindExtensionW(s));
        offset(s, PathFindNextComponentW(s));
        offset(s, PathSkipRootW(s));
        changed(PathRemoveFileSpecW(copy(s)));
        offset(work, PathRemoveBackslashW(copy(s)));
        changed(PathStripToRootW(copy(s)));
    }
    finish(0);
}
