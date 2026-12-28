// Two guest processes use the global table and private named events in
// one session. A second session runs concurrently with a disjoint name.
#include "../msipkg/output.h"
API W AddAtomW(const W *);
API W FindAtomW(const W *);
API W DeleteAtom(W);
API W GlobalAddAtomW(const W *);
API W GlobalAddAtomA(const char *);
API W GlobalFindAtomW(const W *);
API W GlobalFindAtomA(const char *);
API W GlobalDeleteAtom(W);
API D GlobalGetAtomNameW(W, W *, int);
API D GlobalGetAtomNameA(W, char *, int);
API Q CreateEventW(void *, int, int, const W *);
API D WaitForSingleObject(Q, D);
API int SetEvent(Q);
API int ReadFile(Q, void *, D, D *, void *);
static W text[64];
static char bytes[64];
static const W local[] = L"private-日本";
static const W published[] = L"shared-日本";
static void gate(char ch) {
    D n = 0;
    char in = 0;
    CHECK(WriteFile(GetStdHandle(-11), &ch, 1, &n, 0) && n == 1, 9);
    CHECK(ReadFile(GetStdHandle(-10), &in, 1, &n, 0) && n == 1 && in == ch, 10);
}
void start(void) {
    const W *args = GetCommandLineW();
    D n = 0;
    while (args[n])
        n++;
    CHECK(n >= 3 && args[n - 3] == ' ' && (args[n - 1] == 'R' || args[n - 1] == 'B'), 11);
    int red = args[n - 1] == 'R', owner = args[n - 2] == '1';
    CHECK(owner || args[n - 2] == '2', 12);
    const W *own = red ? L"Red" : L"Blue";
    const char *foreign = red ? "Blue" : "Red";
    Q go = CreateEventW(0, 0, 0, L"AtomGo");
    Q done = CreateEventW(0, 0, 0, L"AtomDone");
    CHECK(go && done, 13);
    if (owner) {
        W private = AddAtomW(local);
        W named = GlobalAddAtomA(red ? "Red" : "Blue");
        W a = GlobalAddAtomW(published);
        CHECK(private >= 0xc000 && named >= 0xc000 && a >= 0xc000 && named != a, 14);
        CHECK(!GlobalFindAtomW(local) && !FindAtomW(published), 15);
        gate(red ? 'R' : 'B');
        CHECK(!GlobalFindAtomA(foreign) && SetEvent(go), 16);
        CHECK(WaitForSingleObject(done, 5000) == 0, 17);
        CHECK(!GlobalFindAtomA(foreign) && FindAtomW(local) == private, 18);
        gate('!');
        CHECK(!GlobalDeleteAtom(a) && !GlobalFindAtomW(published), 19);
        CHECK(!GlobalDeleteAtom(named) && !GlobalFindAtomW(own) && !DeleteAtom(private), 20);
        append("ok");
    } else {
        CHECK(WaitForSingleObject(go, 5000) == 0, 21);
        CHECK(!FindAtomW(local) && !FindAtomW(published) && !GlobalFindAtomW(local), 22);
        W named = GlobalFindAtomW(own);
        W a = GlobalFindAtomW(L"Shared-日本");
        CHECK(named >= 0xc000 && a >= 0xc000 && !GlobalFindAtomA(foreign), 23);
        CHECK(GlobalGetAtomNameA(named, bytes, 64) == (red ? 3 : 4) &&
                  bytes[0] == (red ? 'R' : 'B'),
              24);
        CHECK(GlobalAddAtomW(L"SHARED-日本") == a, 25);
        CHECK(GlobalGetAtomNameW(a, text, 64) == 9 && same(text, published), 26);
        CHECK(!GlobalDeleteAtom(a) && GlobalFindAtomW(published) == a, 27);
        CHECK(SetEvent(done), 28);
    }
    CHECK(CloseHandle(go) && CloseHandle(done), 29);
    if (owner)
        finish(0);
    ExitProcess(0);
}
