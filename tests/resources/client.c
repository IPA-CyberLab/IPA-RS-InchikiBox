#include "../editor/windows.h"
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API H FindResourceW(H, const W *, const W *);
API H FindResourceA(H, const char *, const char *);
API H FindResourceExW(H, const W *, const W *, W);
API H FindResourceExA(H, const char *, const char *, W);
API U SizeofResource(H, H);
API H LoadResource(H, H);
API const W *LockResource(H);
API Word VirtualQuery(const W *, Word *, Word);
API int LoadStringW(H, U, W *, int);
API int LoadStringA(H, U, char *, int);
API int EnumResourceTypesW(H, int (*)(H, const W *, Word), Word);
API int EnumResourceNamesW(H, const W *, int (*)(H, const W *, const W *, Word), Word);
API int EnumResourceLanguagesW(H, const W *, const W *, int (*)(H, const W *, const W *, W, Word),
                               Word);
#define ID(n) ((const W *)(Word)(n))
static U report[96], used;
static H self;
static void note(U value) {
    if (used >= 95)
        ExitProcess(99);
    report[used++] = value;
}
static void result(U ok) {
    U error = GetLastError();
    note(ok);
    note(error);
}
static void sample(H r) {
    note(!!r);
    if (!r)
        return;
    U size = SizeofResource(self, r);
    note(size);
    H h = LoadResource(0, r);
    const W *data = LockResource(h);
    note(h && data == h);
    if (!data)
        return;
    for (U i = 0; i < size / 2 && i < 4; i++)
        note(data[i]);
}
static U label(const W *s) {
    if ((Word)s < 65536)
        return (U)(Word)s;
    U hash = 0;
    while (*s)
        hash = hash * 31 + *s++;
    return hash;
}
static int each_type(H module, const W *type, Word data) {
    note(module == self && data == 0x7123456789ull);
    note(label(type));
    return 1;
}
static int each_name(H module, const W *type, const W *name, Word data) {
    note(module == self && type == ID(10) && data == 0x823456789aull);
    note(label(name));
    return 1;
}
static int each_language(H module, const W *type, const W *name, W language, Word data) {
    note(module == self && type == ID(10) && name == ID(7) && data == 0x93456789abull);
    note(language);
    return 1;
}
static int stop(H module, const W *type, Word data) {
    note(module == self && !!type && data == 91);
    return 0;
}
static void text(U id, int n) {
    W b[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    SetLastError(29);
    result(LoadStringW(self, id, b, n));
    for (U i = 0; i < 4; i++)
        note(b[i]);
}
void start(void) {
    self = GetModuleHandleW(0);
    H ja = FindResourceExW(0, ID(10), ID(7), 0x411);
    sample(ja);
    sample(FindResourceExA(self, "#10", "#7", 0x409));
    sample(FindResourceW(self, L"index", L"ibdata"));
    sample(FindResourceA(0, "note", "#10"));
    note(FindResourceExW(self, L"#10", L"#7", 0x411) == ja);
    SetLastError(29);
    result(!!FindResourceW(0, ID(99), ID(10)));
    SetLastError(29);
    result(!!FindResourceW(self, ID(7), ID(234)));
    SetLastError(29);
    result(!!FindResourceExW(self, ID(10), ID(7), 0x407));
    text(17, 8);
    text(17, 3);
    text(17, 1);
    text(19, 8);
    text(2345, 8);
    const W *raw = 0;
    note(LoadStringW(0, 33, (W *)&raw, 0));
    if (raw) {
        Word q[6];
        note(raw[0]);
        note(raw[1]);
        note(VirtualQuery(raw, q, 48) == 48 && (H)q[1] == self && (q[4] >> 32) == 2);
    }
    char ansi[5] = {1, 2, 3, 4, 5};
    note(LoadStringA(self, 49, ansi, sizeof ansi));
    for (U i = 0; i < sizeof ansi; i++)
        note(ansi[i]);
    note(EnumResourceTypesW(self, each_type, 0x7123456789ull));
    note(EnumResourceNamesW(self, ID(10), each_name, 0x823456789aull));
    note(EnumResourceLanguagesW(self, ID(10), ID(7), each_language, 0x93456789abull));
    SetLastError(29);
    result(EnumResourceTypesW(self, stop, 91));
    report[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) && n == sizeof report ? 0 : 98);
}
