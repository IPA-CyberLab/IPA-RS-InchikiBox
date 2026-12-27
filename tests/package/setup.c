// Standalone installer for the two unchanged folio executables. The Windows
// comparison only operates inside a private disposable directory.
#include "files.h"
#include "payload.h"
static int remove_selected(void) {
    const W *cmd = GetCommandLineW();
    int quote = 0;
    while (*cmd && (quote || (*cmd != ' ' && *cmd != '\t'))) {
        if (*cmd == '"')
            quote = !quote;
        cmd++;
    }
    while (*cmd == ' ' || *cmd == '\t')
        cmd++;
    if (!*cmd)
        return 0;
    const W *opt = L"--remove";
    while (*opt && *opt == *cmd) {
        opt++;
        cmd++;
    }
    if (*opt || *cmd)
        ExitProcess(9);
    return 1;
}
void start(void) {
    _Static_assert(sizeof x86_64 < sizeof buffer && sizeof aarch64 < sizeof buffer, "image size");
    const W *x = L"x86_64.exe", *a = L"aarch64.exe";
    if (remove_selected()) {
        if (!verify(x, x86_64, sizeof x86_64) || !verify(a, aarch64, sizeof aarch64))
            ExitProcess(5);
        if (!DeleteFileW(a) || !DeleteFileW(x))
            ExitProcess(6);
        ExitProcess(0);
    }
    U first = install(x, x86_64, sizeof x86_64);
    if (first)
        ExitProcess(first);
    U second = install(a, aarch64, sizeof aarch64);
    if (second && !DeleteFileW(x))
        ExitProcess(7);
    ExitProcess(second);
}
