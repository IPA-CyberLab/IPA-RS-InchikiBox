// Local, private HKCU only. Querying the handler must not consume the
// single launch slot. A subsequent open must still edit the original file.
#include "../assocwide/docs.h"
#include "query.h"
static W wide[260];
static char ansi[260];
static U count;
static U baseline;
static void test_wide(U field, const W *want, U length) {
    const W *verb = field <= Executable ? L"open" : 0;
    count = 0;
    CHECK(AssocQueryStringW(NoTruncate, field, L".IBD", verb, 0, &count) == 1 && count == length,
          2);
    wide[0] = wide[length - 1] = wide[length] = 0x5151;
    count--;
    CHECK(AssocQueryStringW(NoTruncate, field, L".ibd", verb, wide, &count) == 0x80004003u, 3);
    CHECK(count == length && wide[0] == 0 && wide[length - 1] == 0x5151, 4);
    CHECK(!AssocQueryStringW(NoTruncate, field, L".ibd", verb, wide, &count), 5);
    CHECK(count == length && equal(want, wide) && wide[length] == 0x5151, 6);
    CHECK(handles() == baseline, 7);
}
static void test_ansi(U field, const char *want, U length, U units) {
    const char *verb = field <= Executable ? "OPEN" : 0;
    count = 0;
    CHECK(AssocQueryStringA(NoTruncate, field, ".ibd", verb, 0, &count) == 1 && count == 2 * units, 8);
    ansi[0] = ansi[length - 1] = ansi[length] = 81;
    count = length - 1;
    CHECK(!AssocQueryStringA(NoTruncate, field, ".ibd", verb, ansi, &count), 9);
    // This CP932 sample fits three double-byte characters and a zero.
    // A one-byte-short output must not end on the lead byte of 語.
    U written = field == DocName ? length - 2 : length - 1;
    CHECK(count == written && !ansi[written - 1] && ansi[length - 1] == 81, 10);
    for (U i = 0; i + 1 < written; ++i)
        CHECK(ansi[i] == want[i], 10);
    count = COUNT(ansi);
    CHECK(!AssocQueryStringA(0, field, ".ibd", verb, ansi, &count), 11);
    CHECK(count == length && equal_a(want, ansi) && ansi[length] == 81, 12);
    CHECK(handles() == baseline, 13);
}
static void denied(U flags, U field, const W *extension, const W *verb, U hr, U step) {
    count = COUNT(wide);
    wide[0] = 0x5151;
    U result = AssocQueryStringW(flags, field, extension, verb, wide, &count);
    CHECK(result == hr && count == COUNT(wide) && wide[0] == 0x5151 && handles() == baseline, step);
}
#define TEXT_QUERY(k, w, a)                                                                        \
    do {                                                                                           \
        test_wide(k, w, COUNT(w));                                                                 \
        test_ansi(k, a, COUNT(a), COUNT(w));                                                       \
    } while (0)
void start(void) {
    baseline = handles();
    count = COUNT(wide);
    CHECK(!AssocQueryStringW(0, ProgId, L".ibd", 0, wide, &count) && count == 8 &&
              equal(wide, L"Unknown"), 14);
    denied(0, ProgId, L".ibd\\shell", 0, 0x80070483u, 14);
    create_doc();
    install();
    static const W label[] = L"日本語";
    registration(L"Software\\Classes\\" ASSOC_TYPE, label, 1, sizeof label);
    TEXT_QUERY(ProgId, ASSOC_TYPE, "Inchiki.Note.1");
    TEXT_QUERY(Command, OPEN_COMMAND, "\"C:\\Inchiki\\Note Pad.exe\" \"%1\"");
    TEXT_QUERY(Executable, REGISTERED, "C:\\Inchiki\\Note Pad.exe");
    TEXT_QUERY(DocName, label, "\x93\xfa\x96\x7b\x8c\xea");
    static const W changed[] = L"新しい文書";
    registration(L"Software\\Classes\\" ASSOC_TYPE, changed, 1, sizeof changed);
    test_wide(DocName, changed, COUNT(changed));
    denied(0x80000000, Command, L".ibd", 0, 0x80004001u, 15);
    denied(0, 99, L".ibd", 0, 0x80004001u, 16);
    denied(0, ProgId, L".ibd", L"open", 0x80070057u, 17);
    denied(0, Executable, L".ibd", L"runas", 0x80070005u, 18);
    denied(0, Executable, L".ibd", L"edit", 0x80070483u, 19);
    denied(0, Command, L".ibd\\shell", 0, 0x80070483u, 20);
    CHECK(AssocQueryStringW(0, Command, L".ibd", 0, wide, 0) == 0x80070057u, 21);
    static const W other[] = L"\"C:\\Inchiki\\Other.exe\" \"%1\"";
    registration(OPEN_KEY, other, 1, sizeof other);
    denied(0, Executable, L".ibd", 0, 0x80070005u, 22);
    static const W extra[] = OPEN_COMMAND L" /other";
    registration(OPEN_KEY, extra, 1, sizeof extra);
    denied(0, Command, L".ibd", 0, 0x80070032u, 23);
    install();
    test_wide(Command, OPEN_COMMAND, COUNT(OPEN_COMMAND));
    // Set up a separate, read-only EXE lookup for the next process.
    static const W id[] = L"exefile";
    registration(L"Software\\Classes\\.exe", id, 1, sizeof id);
    static ExecuteInfo op = {
        .size = sizeof op, .mask = 0x540, .file = FULL_PATH, .directory = FOLDER, .show = 5};
    CHECK(ShellExecuteExW(&op), 24);
    wait_editor(op.process);
    report_document(baseline);
}
