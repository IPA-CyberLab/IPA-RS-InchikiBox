// A second, distinct action DLL. The read-only array makes a real
// multi-megabyte section. A pointer in .data requires a base relocation.
typedef unsigned long D;
typedef unsigned short W;
typedef unsigned char B;
#define API __declspec(dllimport)
#define ACTION __declspec(dllexport) D __stdcall
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiGetPropertyW(D, const W *, W *, D *);
enum { End = 3 * 1024 * 1024 + 128 * 1024 - 1 };
static const volatile B payload[End + 1] = {[0] = 17, [1024 * 1024 + 7] = 35, [End] = 91};
static const volatile B *volatile cursor = payload + End;
// The writable section exceeds the worker's entire address-space quota.
// The second attachment must see zeroes after Validate dirtied the first.
enum { ZeroBytes = 32 * 1024 * 1024, Middle = 17 * 1024 * 1024 + 9 };
static volatile B scratch[ZeroBytes];
static volatile B *volatile middle = scratch + Middle;
static volatile D attached = 92;
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (!module)
        return 0;
    if (reason == 1) {
        if (attached != 92 || cursor != payload + End || *cursor != 91 || payload[0] != 17 ||
            payload[1024 * 1024 + 7] != 35 || middle != scratch + Middle || *middle ||
            scratch[ZeroBytes - 1] || scratch[2 * 1024 * 1024])
            return 0;
        attached = 1;
    } else if (!reason) {
        cursor = 0;
        attached = 0;
    }
    return 1;
}
ACTION Validate(D session) {
    W text[32];
    D count = 32;
    if (attached != 1 || MsiGetPropertyW(session, L"COPIED", text, &count) || count != 7 ||
        text[0] != 'Z')
        return 1603;
    *middle = 37;
    scratch[ZeroBytes - 1] = 7;
    scratch[2 * 1024 * 1024] = 11;
    if (scratch[Middle] != 37 || scratch[ZeroBytes - 1] != 7 || scratch[2 * 1024 * 1024] != 11)
        return 1603;
    middle = scratch;
    text[0] = *cursor - 1;
    cursor = payload;
    attached = 2;
    return MsiSetPropertyW(session, L"CHECKED", text) ? 1603 : 0;
}
ACTION Finish(D session) {
    W text[32];
    D count = 32;
    if (attached != 1 || *cursor != 91 || MsiGetPropertyW(session, L"CHECKED", text, &count) ||
        count != 7 || text[0] != 'Z')
        return 1603;
    text[0] = 'Y';
    text[1] = 0;
    return MsiSetPropertyW(session, L"VERIFIED", text) ? 1603 : 0;
}
