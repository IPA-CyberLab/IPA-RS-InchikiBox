#include "../cchfile/api.h"
// Lexical queries only. None of these strings go to an open operation.
static W drive[96] = L"\\\\?\\D:\\表\\one.txt";
static W unc[96] = L"\\\\?\\UNC\\box\\share\\folder";
static W tail[32] = L"C:\\one\\";
static const W volume[] = L"\\\\?\\Volume{08ec6674-4077-48e1-96f9-585eca3e0811}\\";
void start(void) {
    const W *part = 0;
    note(!!PathCchIsRoot(L"C:\\"));
    note(!!PathCchIsRoot(L"C:"));
    note(!!PathCchIsRoot(L"path"));
    note(!!PathCchIsRoot(L"\\\\?\\C:\\"));
    note(!!PathCchIsRoot(volume));
    note(PathCchSkipRoot(volume, &part));
    note(part == volume + sizeof volume / 2 - 1);
    note(!!PathIsUNCEx(drive, 0));
    note(PathCchSkipRoot(drive, &part));
    note(part == drive + 7);
    note(PathCchStripPrefix(drive, 96));
    note(equal(drive, L"D:\\表\\one.txt"));
    note(PathCchStripPrefix(drive, 96));
    note(PathCchRemoveFileSpec(drive, 96));
    note(equal(drive, L"D:\\表"));
    note(PathCchStripToRoot(drive, 96));
    note(equal(drive, L"D:\\"));
    note(PathCchStripToRoot(drive, 96));
    note(PathCchRemoveFileSpec(drive, 96));
    note(PathCchRemoveBackslash(drive, 96));
    note(equal(drive, L"D:\\"));
    note(!!PathIsUNCEx(unc, &part));
    note(part == unc + 8);
    note(PathCchSkipRoot(unc, &part));
    note(part == unc + 18);
    note(PathCchStripPrefix(unc, 96));
    note(equal(unc, L"\\\\box\\share\\folder"));
    note(!!PathIsUNCEx(unc, &part));
    note(part == unc + 2);
    note(PathCchStripToRoot(unc, 96));
    note(equal(unc, L"\\\\box\\share"));
    note(!!PathCchIsRoot(unc));
    note(!PathCchIsRoot(L"\\\\box\\share\\"));
    note(PathCchRemoveFileSpec(tail, 32));
    note(equal(tail, L"C:\\one"));
    note(PathCchRemoveFileSpec(tail, 32));
    note(equal(tail, L"C:\\"));
    finish();
}
