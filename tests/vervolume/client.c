#include "../ucrtdll/api.h"
#include "image.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D GetLastError(void);
API void SetLastError(D);
API D GetFileVersionInfoSizeW(const W *, D *);
API D GetFileVersionInfoSizeA(const char *, D *);
API int GetFileVersionInfoW(const W *, D, D, H);
API int GetFileVersionInfoA(const char *, D, D, H);
API int VerQueryValueW(const void *, const W *, H *, D *);
API int VerQueryValueA(const void *, const char *, H *, D *);
static const W path[] = L"VersionTest.dll";
static const char name[] = "VersionTest.dll";
static Byte image[1024];
static D bytes[512];
static void query(int wide) {
    D handle = 77,
      n = wide ? GetFileVersionInfoSizeW(path, &handle) : GetFileVersionInfoSizeA(name, &handle);
    note(n);
    note(handle);
    CHECK(n && n <= sizeof bytes, 11);
    int ok = wide ? GetFileVersionInfoW(path, 0, n, bytes) : GetFileVersionInfoA(name, 0, n, bytes);
    CHECK(ok, 12);
    D len;
    H ptr;
    CHECK(wide ? VerQueryValueW(bytes, L"\\", &ptr, &len) : VerQueryValueA(bytes, "\\", &ptr, &len),
          13);
    CHECK(len == 52, 14);
    D *v = ptr;
    note(v[0]);
    note(v[2]);
    note(v[3]);
    note(v[4]);
    CHECK(wide ? VerQueryValueW(bytes, L"\\VarFileInfo\\Translation", &ptr, &len)
               : VerQueryValueA(bytes, "\\VarFileInfo\\Translation", &ptr, &len),
          15);
    note(len);
    note(*(D *)ptr);
}
static void check_file(D machine, D lang, D major) {
    volume_image(image, machine, lang, major, 0);
    H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(h != (H)-1, 16);
    D written;
    CHECK(WriteFile(h, image, sizeof image, &written, 0) && written == sizeof image, 17);
    SetLastError(99);
    note(GetFileVersionInfoSizeW(path, 0));
    note(GetLastError());
    CHECK(CloseHandle(h), 18);
    query(1);
    query(0);
    CHECK(DeleteFileW(path), 19);
    SetLastError(99);
    note(GetFileVersionInfoSizeA(name, 0));
    note(GetLastError());
}
void start(void) {
    check_file(0x8664, 0x411, 1);
    check_file(0xaa64, 0x409, 2);
    check_file(0x14c, 0x411, 65535);
    check_file(0x8664, 0, 0);
    finish();
}
