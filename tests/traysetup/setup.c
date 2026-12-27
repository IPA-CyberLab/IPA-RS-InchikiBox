// Installs both unchanged pairs under private guest directories. The
// launch option runs only the selected installed EXE and its companion.
#include "../package/files.h"
#include "payload.h"
typedef struct {
    U size;
    B reserved[100];
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
_Static_assert(sizeof(Startup) == 104 && sizeof(Child) == 24, "LLP64");
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
API U GetFullPathNameW(const W *, U, W *, W **);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API int GetExitCodeProcess(H, U *);
API U WaitForSingleObject(H, U);
static const W *const directories[] = {L"仕分け64", L"仕分けARM"};
typedef struct {
    const W *path;
    const B *bytes;
    U n;
} File;
#define PRODUCT(path, data)                                                                        \
    { path, data, sizeof data }
static const File package[] = {
    PRODUCT(L"仕分け64\\x86_64.exe", x86_64), PRODUCT(L"仕分け64\\IBCatalog.dll", x86_64_dll),
    PRODUCT(L"仕分けARM\\aarch64.exe", aarch64), PRODUCT(L"仕分けARM\\IBCatalog.dll", aarch64_dll)};
enum { Files = sizeof package / sizeof *package };
_Static_assert(sizeof x86_64 < sizeof buffer && sizeof aarch64 < sizeof buffer &&
                   sizeof x86_64_dll < sizeof buffer && sizeof aarch64_dll < sizeof buffer,
               "read buffer");
static U uninstall(U count, U folders, U code) {
    while (count)
        if (!DeleteFileW(package[--count].path))
            code = 6;
    while (folders)
        if (!RemoveDirectoryW(directories[--folders]))
            code = 7;
    return code;
}
static U deploy(void) {
    for (U i = 0; i < 2; ++i)
        if (!CreateDirectoryW(directories[i], 0))
            return uninstall(0, i, GetLastError());
    for (U i = 0; i < Files; ++i) {
        const File *f = &package[i];
        U code = install(f->path, f->bytes, f->n);
        if (code)
            return uninstall(i, 2, code);
    }
    return 0;
}
static U initialize(U arm) {
    W path[320];
    U n = GetFullPathNameW(package[arm ? 2 : 0].path, 320, path, 0);
    if (!n || n >= 320)
        return 11;
    W command[352];
    command[0] = '"';
    for (U i = 0; i < n; i++)
        command[i + 1] = path[i];
    static const W tail[] = L"\" --prepare";
    for (U i = 0; i < sizeof tail / sizeof *tail; i++)
        command[1 + n + i] = tail[i];
    Startup s = {.size = sizeof s};
    Child child;
    if (!CreateProcessW(path, command, 0, 0, 0, 0, 0, 0, &s, &child))
        return 12;
    U code;
    if (WaitForSingleObject(child.process, 5000) || !GetExitCodeProcess(child.process, &code))
        return 13;
    if (!CloseHandle(child.thread) || !CloseHandle(child.process))
        return 14;
    return code ? 15 : 0;
}
static U option(void) {
    const W *cmd = GetCommandLineW();
    int quote = 0;
    while (*cmd && (quote || (*cmd != ' ' && *cmd != '\t'))) {
        if (*cmd == '"')
            quote = !quote;
        cmd++;
    }
    while (*cmd == ' ' || *cmd == '\t')
        cmd++;
    const W *const modes[] = {L"", L"--remove", L"--verify", L"--launch-x64", L"--launch-arm64"};
    for (U i = 0; i < sizeof modes / sizeof *modes; i++) {
        U n = 0;
        while (cmd[n] && cmd[n] == modes[i][n])
            n++;
        if (!cmd[n] && !modes[i][n])
            return i;
    }
    ExitProcess(9);
}
void start(void) {
    U mode = option();
    if (mode == 1 || mode == 2) {
        for (U i = 0; i < Files; i++)
            if (!verify(package[i].path, package[i].bytes, package[i].n))
                ExitProcess(5);
        ExitProcess(mode == 1 ? uninstall(Files, 2, 0) : 0);
    }
    U result = deploy();
    if (result || !mode)
        ExitProcess(result);
    result = initialize(mode == 4);
    // Remove only our files after a failure to create the child.
    // A started child may be using these images or have already written data.
    ExitProcess(result == 11 || result == 12 ? uninstall(Files, 2, result) : result);
}
