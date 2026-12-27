// No directory is created or opened. Every environment change is local
// to this process. Normalize the comparison host's working directory.
#include "api.h"
static W text[524], cwd[524];
static char narrow[524];
static void inspect(const W *expected) {
    SetLastError(MARK);
    note(GetTempPathW(COUNT(text), text));
    note(GetLastError());
    note(temp_equal(text, expected));
    SetLastError(MARK);
    note(GetTempPath2W(COUNT(text), text));
    note(GetLastError());
    note(temp_equal(text, expected));
}
static void sizes(unsigned n) {
    for (U i = 0; i < COUNT(text); ++i) {
        text[i] = 0x5151;
        narrow[i] = 'Q';
    }
    OBS(GetTempPathW(n, text));
    note(text[0]);
    note(text[2]);
    note(text[n]);
    OBS(GetTempPathA(n, narrow));
    note(narrow[0]);
    note(narrow[2]);
    note(narrow[n]);
}
void start(void) {
    CHECK(SetEnvironmentVariableW(L"TMP", L"C:\\Inchiki\\Top"), 1);
    CHECK(SetEnvironmentVariableW(L"TEMP", L"C:\\Inchiki\\Next\\"), 2);
    CHECK(SetEnvironmentVariableW(L"USERPROFILE", L"C:\\Inchiki\\Last"), 3);
    inspect(L"C:\\Inchiki\\Top\\");
    OBS(GetTempPathW(0, 0));
    OBS(GetTempPath2W(0, 0));
    OBS(GetTempPathA(0, 0));
    OBS(GetTempPath2A(0, 0));
    sizes(3);
    sizes(15);
    sizes(16);
    sizes(20);
    OBS(GetTempPath2A(COUNT(narrow), narrow));
    note(narrow[14]);
    note(narrow[15]);
    CHECK(SetEnvironmentVariableW(L"tmp", 0), 4);
    inspect(L"C:\\Inchiki\\Next\\");
    CHECK(SetEnvironmentVariableW(L"TEMP", 0), 5);
    inspect(L"C:\\Inchiki\\Last\\");
    CHECK(SetEnvironmentVariableW(L"TMP", L"C:/Inchiki/\\alpha/../日本"), 6);
    inspect(L"C:\\Inchiki\\日本\\");
    CHECK(SetEnvironmentVariableW(L"TMP", L".\\missing\\..\\sub"), 7);
    U base = GetCurrentDirectoryW(COUNT(cwd), cwd);
    CHECK(base && base < 250, 8);
    text[0] = 0;
    SetLastError(MARK);
    U length = GetTempPathW(COUNT(text), text);
    note(length - base);
    note(GetLastError());
    note(length > base && temp_equal(text + base, L"\\sub\\"));
    text[base] = 0;
    note(temp_equal(cwd, text));
    CHECK(SetEnvironmentVariableW(L"TMP", L""), 9);
    inspect(L"C:\\Inchiki\\Last\\");
    done();
}
