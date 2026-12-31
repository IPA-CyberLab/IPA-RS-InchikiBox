// Lexical boundary probes. HRESULT codes and two pointer/length checks.
// No file or share is opened.
#include "../pathslots/output.h"
API D PathCchAddExtension(W *, Q, const W *);
API D PathCchRenameExtension(W *, Q, const W *);
API D PathCchRemoveExtension(W *, Q);
API D PathCchFindExtension(const W *, Q, const W **);
API D PathCchAddBackslash(W *, Q);
API D PathCchRemoveBackslash(W *, Q);
API D PathCchCanonicalize(W *, Q, const W *);
API D PathCchCanonicalizeEx(W *, Q, const W *, D);
static const W roots[][24] = {L"", L"C:\\", L"\\\\?\\C:\\", L"\\\\n\\x\\", L"\\\\?\\UNC\\n\\x\\"};
static const D lengths[] = {32, 257, 258, 259, 260, 261, 262, 266, 321};
enum { Capacity = 384 };
static W buf[Capacity], clean[Capacity];
static void code(D hr) {
    switch (hr) {
    case 0:
    case 1:
        number(hr);
        break;
    case 0x80070057:
        number(2);
        break;
    case 0x8007007a:
        number(3);
        break;
    case 0x800700ce:
        number(4);
        break;
    default:
        ExitProcess(33);
    }
}
static void path(const W *root, D n) {
    D i = 0;
    while (root[i]) {
        buf[i] = root[i];
        ++i;
    }
    for (; i < n; ++i)
        buf[i] = (n - i) % 16 == 0 && i && buf[i - 1] != 92 ? '\\' : 0x8868;
    buf[n] = 0;
}
static void check(const W *root, D n) {
    const W *p = 0;
    path(root, n);
    code(PathCchAddExtension(buf, Capacity, L".文"));
    number(buf[n] == '.' && buf[n + 1] == 0x6587 && buf[n + 2] == 0);
    path(root, n);
    buf[n - 2] = '.';
    D hr = PathCchFindExtension(buf, Capacity, &p);
    number(!hr && p == buf + n - 2);
    code(PathCchRenameExtension(buf, Capacity, L"x"));
    path(root, n);
    buf[n - 2] = '.';
    code(PathCchRemoveExtension(buf, Capacity));
    path(root, n);
    code(PathCchAddBackslash(buf, Capacity));
    path(root, n);
    buf[n - 1] = '\\';
    code(PathCchRemoveBackslash(buf, Capacity));
    path(root, n);
    code(PathCchCanonicalize(clean, Capacity, buf));
    code(PathCchCanonicalizeEx(clean, Capacity, buf, 3));
}
void start(void) {
    for (D i = 0; i < sizeof roots / sizeof roots[0]; ++i)
        for (D j = 0; j < sizeof lengths / sizeof lengths[0]; ++j) {
            if (i || j)
                append("/");
            check(roots[i], lengths[j]);
        }
    finish(0);
}
