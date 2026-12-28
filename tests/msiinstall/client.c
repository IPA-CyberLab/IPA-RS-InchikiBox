// Only run inside InchikiBox. Standard Windows comparison runs use the
// separate read-only client in ../msipkg and never request installation.
#include "../msipkg/api.h"
#include <fixture.h>
API D MsiInstallProductW(const W *, const W *);
API D MsiInstallProductA(const char *, const char *);
API D MsiDoActionW(D, const W *);
API D GetFileAttributesW(const W *);
API D GetLastError(void);
API Q GetStdHandle(D);
API int ReadFile(Q, void *, D, D *, void *);
static const W path[] = L"Files.msi";
static const W first[] = L"GuestApp\\One.txt";
static const W second[] = L"GuestApp\\Two.txt";
static B input[sizeof(PAYLOAD_A) - 1];
static B out[64];
static void read_payload(void) {
    D total = 0;
    Q h = GetStdHandle((D)-10);
    while (total < sizeof(input)) {
        D n = 0;
        CHECK(ReadFile(h, input + total, sizeof(input) - total, &n, 0) && n, 30);
        total += n;
    }
}
static void verify(const W *file, const void *expect, D size) {
    Q h = CreateFileW(file, 0x80000000, 1, 0, 3, 0x80, 0);
    CHECK(h != ~0ull, 31);
    D n = 0;
    CHECK(ReadFile(h, out, sizeof(out), &n, 0) && n == size, 32);
    CHECK(CloseHandle(h), 33);
    if (expect) {
        for (D j = 0; j < n; j++)
            CHECK(out[j] == ((const B *)expect)[j], 34);
    } else {
        D written = 0;
        CHECK(WriteFile(GetStdHandle((D)-11), out, n, &written, 0) && written == n, 35);
    }
}
static int missing(void) {
    return GetFileAttributesW(L"GuestApp") == ~0u && GetLastError() == 2;
}
static int mode(const W *arg) {
    const W *cmd = GetCommandLineW();
    D len = 0, t = 0;
    while (cmd[len])
        len++;
    while (arg[t])
        t++;
    return len >= t && same(cmd + len - t, arg);
}
static void restricted(void) {
    D h = 0;
    CHECK(!MsiOpenPackageExW(path, 1, &h), 41);
    CHECK(MsiDoActionW(h, L"INSTALL") == 5, 42);
    CHECK(!MsiCloseHandle(h), 43);
    CHECK(missing(), 44);
}
static void install(void) {
    create(path, package, sizeof(package));
    restricted();
    if (mode(L" noservice")) {
        CHECK(MsiInstallProductW(path, 0) == 1601 && missing(), 45);
        return;
    }
    CHECK(MsiInstallProductW(path, L"EXTERNAL=1") == 1639, 46);
    CHECK(MsiInstallProductW(path, L"TARGETDIR=C:\\Windows") == 1603 && missing(), 47);
    read_payload();
    create(L"One.txt", input, sizeof(input));
    // Missing and then truncated second file. Even the directory must
    // remain absent and a retry must use the new source length.
    CHECK(MsiInstallProductW(path, 0) == 1603 && missing(), 48);
    create(L"Two.txt", "bad", 3);
    CHECK(MsiInstallProductA("Files.msi", "TARGETDIR=C:\\Inchiki") == 1603 && missing(), 49);
    CHECK(DeleteFileW(L"Two.txt"), 50);
    create(L"Two.txt", PAYLOAD_B, sizeof(PAYLOAD_B) - 1);
    CHECK(!MsiInstallProductW(path, L"TARGETDIR=\"C:\\Inchiki\""), 51);
    verify(first, input, sizeof(input));
    verify(second, PAYLOAD_B, sizeof(PAYLOAD_B) - 1);
    // Create-only: a repeat cannot remove or replace either file.
    CHECK(MsiInstallProductW(path, 0) == 1603, 52);
    CHECK(DeleteFileW(path) && DeleteFileW(L"One.txt") && DeleteFileW(L"Two.txt"), 53);
    verify(first, input, sizeof(input));
    verify(second, PAYLOAD_B, sizeof(PAYLOAD_B) - 1);
}
void start(void) {
    if (mode(L" reopen")) {
        verify(first, 0, sizeof(input));
        verify(second, PAYLOAD_B, sizeof(PAYLOAD_B) - 1);
    } else if (mode(L" empty")) {
        CHECK(missing(), 54);
    } else {
        CHECK(!CoInitializeEx(0, 2), 55);
        install();
        CoUninitialize();
    }
    ExitProcess(0);
}
