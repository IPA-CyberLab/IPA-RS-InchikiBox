// The trail byte of 表 in CP932 is a backslash, not a separator.
#include "../shltext/api.h"
#define MARK "\x95\x5c"
static char path[260] = "c:\\" MARK;
static char cmd[260] = "  \"c:\\doc " MARK "\\x.exe\" abc ";
static char dir[260] = "c:\\" MARK "\\sub";
static char guard[262];
void start(void) {
    note(PathGetDriveNumberA(path));
    note(!!PathIsFileSpecA(MARK));
    note(!!PathIsRelativeA(MARK));
    note(!!PathIsUNCA(path));
    note(!!PathIsUNCA("\\\\unit\\box"));
    note(PathFindFileNameA(path) == path + 3);
    note(PathFindNextComponentA(path) == path + 3);
    note(PathSkipRootA(path) == path + 3);
    note(PathAddBackslashA(path) == path + 6);
    note(equal_a(path, "c:\\" MARK "\\"));
    note(PathRemoveBackslashA(path) == path + 5);
    note(equal_a(path, "c:\\" MARK));
    note(!!PathAppendA(path, MARK ".txt"));
    note(equal_a(path, "c:\\" MARK "\\" MARK ".txt"));
    note(PathFindFileNameA(path) == path + 6);
    note(PathFindExtensionA(path) == path + 8);
    note(!!PathRemoveFileSpecA(path));
    note(equal_a(path, "c:\\" MARK));
    note(!!PathStripToRootA(dir));
    note(equal_a(dir, "c:\\"));
    note(!!PathIsRootA(dir));
    PathRemoveBlanksA(cmd);
    note(equal_a(PathGetArgsA(cmd), "abc"));
    PathRemoveArgsA(cmd);
    note(!!PathUnquoteSpacesA(cmd));
    note(equal_a(cmd, "c:\\doc " MARK "\\x.exe"));
    note(!!PathQuoteSpacesA(cmd));
    note(equal_a(cmd, "\"c:\\doc " MARK "\\x.exe\""));
    // Failure at the byte limit must not partly overwrite a DBCS pair.
    for (U i = 0; i < 259; ++i)
        guard[i] = 'a';
    guard[260] = 'X';
    note(!PathAddBackslashA(guard));
    note(!PathAddExtensionA(guard, "." MARK));
    note(guard[258] == 'a' && guard[259] == 0 && guard[260] == 'X');
    finish();
}
