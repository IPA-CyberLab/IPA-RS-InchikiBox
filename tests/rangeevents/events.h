// All paths and handles live in the private working directory of this PE.
#include "../bytelock/file.h"
API H CreateEventW(H, int, int, const W *);
API int ResetEvent(H);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
API int GetOverlappedResult(H, Io *, D *, int);
API int CancelIoEx(H, Io *);
static __attribute__((unused)) H async_file(void) {
    H f = CreateFileW(path, 0xc0000000, 3, 0, 3, 0x40000080, 0);
    CHECK(f != (H)-1, 5);
    return f;
}
