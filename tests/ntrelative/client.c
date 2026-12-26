#include "../ntscan/directory.h"
static H open_at(H dir, const W *path, U action, U options) {
    W n = 0;
    while (path[n])
        n++;
    String name = {2 * n, 2 * n, path};
    Attr attr = {48, dir, &name, 64, 0, 0};
    H result = 0;
    prepare();
    U status =
        action ? NtCreateFile(&result, 0x80100000, &attr, &io, 0, 0, 7, action, 32 | options, 0, 0)
               : NtOpenFile(&result, 0x80100000, &attr, &io, 7, 32 | options);
    note(status);
    note(io.status);
    note((U)io.information);
    note(!!result);
    if (!status) {
        note(NtQueryInformationFile(result, &io, &data, 24, 5));
        note(data.b[21]);
        note((U)data.q[1]);
    }
    return status ? 0 : result;
}
static void probe(H dir, const W *path, U action, U options) {
    H f = open_at(dir, path, action, options);
    if (f)
        CHECK(NtClose(f) == 0, 89);
}
void start(void) {
    setup();
    probe(directory, L"AlPhA.txt", 0, 64);
    probe(directory, L"亜.TXT", 1, 0);
    probe(directory, L"子", 0, 1);
    probe(directory, L"子", 1, 0);
    probe(directory, L"子", 0, 64);
    probe(directory, L"b.bin", 0, 1);
    probe(directory, L"無", 0, 1);
    probe(file, L"子", 0, 0);
    H nested = open_at(directory, L"追加", 2, 1);
    if (nested) {
        probe(nested, L"記録", 3, 64);
        probe(directory, L"追加\\記録", 0, 64);
        probe(directory, L"追加", 2, 1);
        probe(directory, L"追加", 3, 1);
        CHECK(NtClose(nested) == 0, 89);
        CHECK(DeleteFileW(L"列挙\\追加\\記録") && RemoveDirectoryW(L"列挙\\追加"), 89);
    }
    end_scan();
}
