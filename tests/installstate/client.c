// A read-only Win64 check. Never load the file, start the service, open
// an installation session or include names, paths or process IDs in output.
#include "../cng/api.h"
API W **CommandLineToArgvW(const W *, int *);
API void *LocalFree(void *);
API D GetLastError(void);
API D MsiEnumProductsW(D, W *);
API D MsiGetProductInfoW(const W *, const W *, W *, D *);
API int MsiQueryProductStateW(const W *);
API Q OpenSCManagerW(const W *, const W *, D);
API Q OpenServiceW(Q, const W *, D);
API int QueryServiceStatusEx(Q, D, void *, D, D *);
API int CloseServiceHandle(Q);
API D IbGetFileSha256(Q, B *, D);
API int GetFileSizeEx(Q, Q *);
API int ReadFile(Q, void *, D, D *, void *);

static W product[256];
static B data[4096];
static void products(const W *name) {
    D matches = 0, installed = 0;
    for (D i = 0;; ++i) {
        W code[39];
        D result = MsiEnumProductsW(i, code);
        if (result == 259)
            break;
        CHECK(i < 1024 && !result && !code[38], 11);
        D n = 256;
        CHECK(!MsiGetProductInfoW(code, L"ProductName", product, &n) && n < 256 && !product[n], 12);
        if (!same(name, product))
            continue;
        ++matches;
        // INSTALLSTATE_DEFAULT means the product is installed for this user.
        if (MsiQueryProductStateW(code) == 5)
            ++installed;
    }
    append("matches=");
    number(matches);
    append(" installed=");
    number(installed);
}
static void service(const W *name) {
    Q manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 20);
    Q object = OpenServiceW(manager, name, 4);
    if (object) {
        D state[9], needed;
        CHECK(QueryServiceStatusEx(object, 0, state, sizeof state, &needed), 21);
        CHECK(state[1] >= 1 && state[1] <= 7, 22);
        append(" service-state=");
        number(state[1]);
        CHECK(CloseServiceHandle(object), 23);
    } else {
        D reason = GetLastError();
        CHECK(reason == 1060, 24);
        append(" service-error=");
        number(reason);
    }
    CHECK(CloseServiceHandle(manager), 25);
}
static void file_state(const W *path) {
    Q file = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    if (file == ~0ull) {
        D reason = GetLastError();
        CHECK(reason == 2 || reason == 3, 30);
        append(" file-error=");
        number(reason);
        return;
    }
    Q length;
    CHECK(GetFileSizeEx(file, &length) && length <= 32u * 1024 * 1024, 31);
    B result[33];
    result[0] = result[32] = 0x5a;
    CHECK(IbGetFileSha256(file, 0, 32) == 87 &&
          IbGetFileSha256(file, result, 31) == 122 && result[0] == 0x5a, 32);
    CHECK(IbGetFileSha256(~0ull, result, 32) == 6 && result[0] == 0x5a, 33);
    D err = IbGetFileSha256(file, result, sizeof result);
    CHECK(!err, err == 23 ? 39 : 34);
    CHECK(result[32] == 0x5a && IbGetFileSha256(file, result, 32) == 5, 35);
    // For short files cross-check the private broker operation with the
    // Win32 read/CNG path. This also checks that the cursor did not move.
    if (length <= 8192) {
        Q hash;
        CHECK(!BCryptCreateHash(SHA256_HANDLE, &hash, 0, 0, 0, 0, 0), 40);
        D used = 0;
        for (;;) {
            D received;
            CHECK(ReadFile(file, data, sizeof data, &received, 0), 41);
            CHECK(received <= sizeof data && received <= length - used, 42);
            if (!received)
                break;
            CHECK(!BCryptHashData(hash, data, received, 0), 43);
            used += received;
        }
        B digest[32];
        CHECK(used == length && !BCryptFinishHash(hash, digest, sizeof digest, 0) &&
              !BCryptDestroyHash(hash), 44);
        for (D i = 0; i < 32; ++i)
            CHECK(digest[i] == result[i], 45);
    }
    CHECK(CloseHandle(file), 36);
    append(" bytes=");
    number((D)length);
    append(" sha256=");
    digest_text(result);
}
void start(void) {
    int argc;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    CHECK(argv && argc == 4 && *argv[1] && *argv[2] && *argv[3], 10);
    products(argv[1]);
    service(argv[2]);
    file_state(argv[3]);
    CHECK(!LocalFree(argv), 38);
    finish(0);
}
