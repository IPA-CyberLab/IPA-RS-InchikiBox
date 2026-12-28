#include "docs.h"
#if WIDE
static W result[260];
#else
static char result[260];
#endif
void start(void) {
    U initial = handles();
    create_doc();
    install();
    ExecuteInfo s = {.size = sizeof s, .mask = 0x540, .show = 1};
#if WIDE
    CHECK((Word)FindExecutableW(DOCUMENT, FOLDER, result) > 32, 1);
    CHECK(equal(result, REGISTERED), 2);
    s.verb = L"open";
    s.file = DOCUMENT;
    s.directory = FOLDER;
    CHECK(handles() == initial, 3);
    CHECK(ShellExecuteExW(&s), 4);
#else
    // The path includes DBCS pairs, spaces and shell metacharacters.
    const char *document = "\x93\xfa \x96\x7b 100%&.ibd", *dir = "\x8d\xec\x8b\xc6";
    CHECK((Word)FindExecutableA(document, dir, result) > 32, 1);
    CHECK(equal_a(result, "C:\\Inchiki\\Note Pad.exe"), 2);
    s.file = document;
    s.directory = dir;
    CHECK(handles() == initial, 3);
    CHECK(ShellExecuteExA(&s), 4);
#endif
    CHECK((Word)s.instance > 32 && handles() == initial + 1, 5);
    wait_editor(s.process);
    report_document(initial);
}
