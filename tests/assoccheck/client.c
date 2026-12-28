// Runtime-only denial cases. Invalid templates must neither consume the
// single child slot nor leave registry or execution handles behind.
#include "../assocwide/docs.h"
static W target[260];
static U baseline;
static ExecuteInfo s = {.size = sizeof s, .mask = 0x540, .show = 1};
static void no_match(const W *file, U legacy, U reason, U step) {
    target[0] = 0x5151;
    SetLastError(MARK);
    H h = FindExecutableW(file, 0, target);
    U last = GetLastError();
    CHECK((Word)h == legacy && last == reason && target[0] == 0x5151, step);
    CHECK(handles() == baseline, 91);
}
static void refused(U legacy, U reason, U step) {
    s.instance = s.process = (H)0x5151;
    SetLastError(MARK);
    int ok = ShellExecuteExW(&s);
    U last = GetLastError();
    CHECK(!ok && !s.process && (Word)s.instance == legacy && last == reason, step);
    CHECK(handles() == baseline, 92);
}
void start(void) {
    baseline = handles();
    no_match(FULL_PATH, 3, 3, 1);
    no_match(DOCUMENT, 2, 2, 22);
    create_doc();
    no_match(FULL_PATH, 31, 1155, 2);
    s.file = DOCUMENT;
    s.directory = FOLDER;
    refused(31, 1155, 3);
    registration(ASSOC_KEY, L"bad\\key", 1, sizeof L"bad\\key");
    no_match(FULL_PATH, 31, 1155, 4);
    registration(ASSOC_KEY, ASSOC_TYPE, 1, sizeof ASSOC_TYPE);
    no_match(FULL_PATH, 31, 1155, 5);
    registration(OPEN_KEY, OPEN_COMMAND, 3, sizeof OPEN_COMMAND);
    refused(5, 13, 6);
    // A following NUL is implicitly included by RegSetValueExW. Use
    // a non-NUL guard to actually store an unterminated string.
    registration(OPEN_KEY, OPEN_COMMAND L"X", 1, sizeof OPEN_COMMAND - 2);
    refused(5, 13, 7);
    static const W hidden[] = OPEN_COMMAND L"\0/other";
    registration(OPEN_KEY, hidden, 1, sizeof hidden);
    refused(5, 13, 8);
    static const W relative[] = L"\"Note Pad.exe\" \"%1\"";
    registration(OPEN_KEY, relative, 1, sizeof relative);
    refused(5, 5, 9);
    static const W foreign[] = L"\"C:\\Inchiki\\Other.exe\" \"%1\"";
    registration(OPEN_KEY, foreign, 1, sizeof foreign);
    no_match(FULL_PATH, 5, 5, 10);
    refused(5, 5, 11);
    static const W extra[] = OPEN_COMMAND L" --more";
    registration(OPEN_KEY, extra, 1, sizeof extra);
    refused(5, 50, 12);
    static const W unquoted[] = L"\"" REGISTERED L"\" %1";
    registration(OPEN_KEY, unquoted, 1, sizeof unquoted);
    refused(5, 50, 13);
    install();
    s.file = L"absent.ibd";
    refused(2, 2, 14);
    s.file = L"..\\..\\outside.ibd";
    refused(5, 5, 15);
    s.file = L"odd\"name.ibd";
    refused(5, 123, 16);
    s.file = DOCUMENT;
    s.parameters = L"extra";
    refused(5, 87, 17);
    s.parameters = 0;
    s.directory = FULL_PATH;
    refused(3, 267, 18);
    s.directory = FOLDER;
    for (U i = 0; i < 32; ++i) {
        CHECK((Word)FindExecutableW(FULL_PATH, 0, target) > 32 && equal(target, REGISTERED), 19);
        CHECK(handles() == baseline, 20);
    }
    CHECK(ShellExecuteExW(&s), 21);
    wait_editor(s.process);
    report_document(baseline);
}
