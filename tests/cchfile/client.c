// The high half of the 64-bit buffer count is significant on both ABIs.
#include "api.h"
static W name[40] = L"C:\\表\\Note";
static W full[7] = {'a', 'b', 'c', 'd', 0, 'X', 'Y'};
static W longname[340];
void start(void) {
    W *end = 0;
    const W *part = 0;
    Q left = 0;
    note(PathCchAddBackslashEx(name, 40, &end, &left));
    note(end == name + 10);
    note(left);
    note(PathCchAddBackslash(name, 40));
    note(PathCchRemoveBackslashEx(name, 40, &end, &left));
    note(end == name + 9);
    note(left);
    note(PathCchRemoveBackslash(name, 40));
    note(PathCchFindExtension(name, 40, &part));
    note(part == name + 9);
    note(PathCchAddExtension(name, 40, L"txt"));
    note(equal(name, L"C:\\表\\Note.txt"));
    note(PathCchFindExtension(name, 40, &part));
    note(part == name + 9);
    note(PathCchAddExtension(name, 40, L".dat"));
    note(PathCchRenameExtension(name, 40, L"log"));
    note(equal(name, L"C:\\表\\Note.log"));
    note(PathCchRemoveExtension(name, 40));
    note(PathCchRemoveExtension(name, 40));
    note(PathCchAddExtension(name, 40, L"."));
    note(equal(name, L"C:\\表\\Note"));
    note(PathCchAddExtension(name, 40, L"a.b"));
    note(PathCchAddExtension(name, (1ull << 32) + 40, L".x"));
    note(PathCchAddExtension(name, 0, L".x"));
    note(equal(name, L"C:\\表\\Note"));
    note(PathCchAddBackslash(full, 5));
    note(equal(full, L"abcd") && full[5] == 'X' && full[6] == 'Y');
    note(PathCchAddBackslash(full, 6));
    note(equal(full, L"abcd\\") && full[6] == 'Y');
    for (U i = 0; i < 320; ++i)
        longname[i] = i % 16 == 15 ? '\\' : 0x8868;
    longname[320] = 'A';
    note(PathCchAddExtension(longname, 340, L".文"));
    note(PathCchFindExtension(longname, 340, &part));
    note(part == longname + 321 && equal(part, L".文"));
    note(PathCchRemoveExtension(longname, 340));
    note(!longname[321]);
    finish();
}
