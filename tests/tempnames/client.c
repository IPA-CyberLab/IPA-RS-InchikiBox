// Nonzero numbers select the name without creating a file. Retain the
// exact spelling, returned number and sentinel after the terminator.
#include "../tempdir/api.h"
static W text[260];
static char bytes[260];
static void probe(const W *dir, const W *prefix, U number) {
    for (U i = 0; i < 260; ++i)
        text[i] = 'Q';
    OBS(GetTempFileNameW(dir, prefix, number, text));
    for (U i = 0; i < 17; ++i)
        note(text[i]);
}
void start(void) {
    probe(L".", L"Long", 0x1234000a);
    if (text[0] == '.' && text[1] == '\\')
        OBS(GetFileAttributesW(text));
    else {
        note(0);
        note(0);
    }
    probe(L".\\", L"Ab", 0xabcd);
    probe(L"q", L"", 0x101);
    probe(L".", L"日本語文", 0x12);
    for (U i = 0; i < 260; ++i)
        bytes[i] = 'Q';
    OBS(GetTempFileNameA(".", "Abcd", 0x2a, bytes));
    for (U i = 0; i < 15; ++i)
        note((unsigned char)bytes[i]);
    done();
}
