// Probe local strings, numeric atoms and exact lifetime. Global
// references are also exercised in the separate, private session test.
#include "../msipkg/output.h"
API W AddAtomW(const W *);
API W AddAtomA(const char *);
API W FindAtomW(const W *);
API W FindAtomA(const char *);
API W DeleteAtom(W);
API D GetAtomNameW(W, W *, int);
API D GetAtomNameA(W, char *, int);
API void SetLastError(D);
API D GetLastError(void);
static W name[300];
static char bytes[50];
static void field(const char *tag, D v) {
    append(tag);
    number(v);
}
static void check_local(void) {
    W a = AddAtomA("InchikiBox");
    CHECK(a >= 0xc000 && a == AddAtomW(L"iNCHIKIbox"), 10);
    CHECK(a == FindAtomW(L"InchikiBOX") && a == FindAtomA("inchikibox"), 11);
    CHECK(GetAtomNameW(a, name, 300) == 10 && same(name, L"InchikiBox"), 12);
    CHECK(GetAtomNameA(a, bytes, 50) == 10 && bytes[0] == 'I' && bytes[9] == 'x' && !bytes[10], 13);
    name[3] = 42;
    SetLastError(37);
    D n = GetAtomNameW(a, name, 4);
    D err = GetLastError();
    field("short=", n);
    field(",", name[3]);
    field(",", err);
    CHECK(!DeleteAtom(a) && FindAtomA("inchikibox") == a, 14);
    CHECK(!DeleteAtom(a), 15);
    SetLastError(37);
    W miss = FindAtomW(L"InchikiBox");
    err = GetLastError();
    field(" absent=", miss);
    field(",", err);
    CHECK(!miss, 16);
    W jp = AddAtomW(L"日本-A");
    CHECK(jp >= 0xc000 && FindAtomW(L"日本-a") == jp, 17);
    CHECK(GetAtomNameW(jp, name, 300) == 4 && same(name, L"日本-A") && !DeleteAtom(jp), 18);
    W i = AddAtomW((const W *)(Q)12);
    CHECK(i == 12 && FindAtomA("#12") == 12 && FindAtomW(L"#0012") == 12, 19);
    CHECK(GetAtomNameW(i, name, 300) == 3 && same(name, L"#12") && !DeleteAtom(i), 20);
    field(" numeric=", i);
    SetLastError(37);
    i = FindAtomW((const W *)(Q)0xc000);
    err = GetLastError();
    field(" range=", i);
    field(",", err);
}
static void capacity(void) {
    W a[64];
    for (D i = 0; i < 64; i++) {
        W label[] = {'t', (W)(0x3041 + i), 0};
        a[i] = AddAtomW(label);
        CHECK(a[i] >= 0xc000, 31);
    }
    CHECK(!AddAtomW(L"extra") && GetLastError() == 8, 32);
    CHECK(FindAtomW(L"tぁ") == a[0], 33);
    for (D i = 0; i < 64; i++)
        CHECK(!DeleteAtom(a[i]), 34);
    for (D i = 0; i < 256; i++)
        name[i] = 'a';
    name[256] = 0;
    CHECK(!AddAtomW(name) && GetLastError() == 206, 35);
    name[255] = 0;
    W last = AddAtomW(name);
    CHECK(last >= 0xc000 && FindAtomW(name) == last && !DeleteAtom(last), 36);
    last = AddAtomW(L"日a");
    CHECK(GetAtomNameA(last, bytes, 2) == 0 && !bytes[0], 37);
    CHECK(GetAtomNameA(last, bytes, 3) == 2 && (B)bytes[0] == 0x93 && (B)bytes[1] == 0xfa &&
              !bytes[2],
          38);
    CHECK(!DeleteAtom(last), 39);
}
void start(void) {
    check_local();
    if (private_profile())
        capacity();
    finish(0);
}
