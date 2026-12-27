// Deploy a private test suite containing the exact previously approved
// PEs for both guest ISAs. No program is launched by the installer.
#include "../package/files.h"
#include "payload.h"
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
static const W *const folders[] = {L"仕事の流れ", L"窓順", L"四人組", L"部品64", L"部品ARM"};
typedef struct {
    const W *path;
    const B *bytes;
    U n;
} Item;
#define ITEM(folder, leaf, data)                                                                   \
    { folder L"\\" leaf, data, sizeof data }
static const Item files[] = {ITEM(L"仕事の流れ", L"x86_64.exe", board_x86_64),
                             ITEM(L"仕事の流れ", L"aarch64.exe", board_aarch64),
                             ITEM(L"窓順", L"x86_64.exe", windows_x86_64),
                             ITEM(L"窓順", L"aarch64.exe", windows_aarch64),
                             ITEM(L"四人組", L"x86_64.exe", sync_x86_64),
                             ITEM(L"四人組", L"aarch64.exe", sync_aarch64),
                             ITEM(L"部品64", L"client.exe", main_x86_64),
                             ITEM(L"部品64", L"ibhelper.dll", helper_x86_64),
                             ITEM(L"部品ARM", L"client.exe", main_aarch64),
                             ITEM(L"部品ARM", L"ibhelper.dll", helper_aarch64)};
enum {
    FileCount = sizeof files / sizeof files[0],
    FolderCount = sizeof folders / sizeof folders[0]
};

static U remove_owned(U created, U deployed, U status) {
    while (deployed)
        if (!DeleteFileW(files[--deployed].path))
            status = 6;
    while (created)
        if (!RemoveDirectoryW(folders[--created]))
            status = 7;
    return status;
}
static U deploy(void) {
    for (U i = 0; i < FolderCount; i++)
        if (!CreateDirectoryW(folders[i], 0))
            return remove_owned(i, 0, GetLastError());
    for (U i = 0; i < FileCount; i++) {
        const Item *f = files + i;
        U result = install(f->path, f->bytes, f->n);
        if (result)
            return remove_owned(FolderCount, i, result);
    }
    return 0;
}
static int match(const W *s, const W *value) {
    while (*s && *s == *value) {
        s++;
        value++;
    }
    return *s == *value;
}
void start(void) {
    const W *arg = GetCommandLineW();
    int quote = 0;
    while (*arg && (quote || (*arg != ' ' && *arg != '\t'))) {
        if (*arg == '"')
            quote = !quote;
        arg++;
    }
    while (*arg == ' ' || *arg == '\t')
        arg++;
    if (!*arg)
        ExitProcess(deploy());
    int remove = match(arg, L"--remove");
    if (!remove && !match(arg, L"--verify"))
        ExitProcess(9);
    // Check all files before deleting even the first one. Never recurse
    // into a directory or delete a document that the app saved in HKCU.
    for (U i = 0; i < FileCount; i++) {
        const Item *f = files + i;
        if (f->n >= sizeof buffer || !verify(f->path, f->bytes, f->n))
            ExitProcess(5);
    }
    ExitProcess(remove ? remove_owned(FolderCount, FileCount, 0) : 0);
}
