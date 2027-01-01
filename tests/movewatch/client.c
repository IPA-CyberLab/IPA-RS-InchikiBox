// Watch only our own initially empty folder. Compare the first completion
// after an identical name and a case-only rename. Exclude padding bytes.
#include "../filehandoff/api.h"
#include "../msipkg/report.h"
typedef struct {
    Q status, bytes, offset, event;
} Overlap;
API Q CreateEventW(Q, D, D, const W *);
API int ReadDirectoryChangesW(Q, void *, D, int, D, D *, Overlap *, Q);
API int GetOverlappedResult(Q, Overlap *, D *, int);
API D WaitForSingleObject(Q, D);
API int CancelIoEx(Q, Overlap *);
static const W root[] = L"MoveWatch", from[] = L"MoveWatch\\q", to[] = L"MoveWatch\\Q";
static D packet[64];
static Overlap request;
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void entry(D offset, D total) {
    if (offset >= total) {
        field(0);
        field(0);
        return;
    }
    CHECK(!(offset & 3) && total - offset >= 14, 11);
    D *info = &packet[offset / 4];
    CHECK(info[2] == 2, 12);
    field(info[1]);
    field(info[3] & 65535);
}
static void trial(D folder, D replace) {
    CHECK(CreateDirectoryW(root, 0), 1);
    if (folder)
        CHECK(CreateDirectoryW(from, 0), 2);
    else {
        Q h = CreateFileW(from, 0x40000000, 7, 0, 1, 128, 0);
        CHECK(h != BAD && CloseHandle(h), 3);
    }
    Q dir = CreateFileW(root, 1, 7, 0, 3, 0x42000000, 0);
    CHECK(dir != BAD, 4);
    request.status = request.bytes = request.offset = 0;
    request.event = CreateEventW(0, 1, 0, 0);
    CHECK(request.event &&
              ReadDirectoryChangesW(dir, packet, sizeof packet, 0, folder ? 2 : 1, 0, &request, 0),
          5);
    field(MoveFileExW(from, from, replace) ? 0 : GetLastError());
    field(MoveFileExW(from, to, replace) ? 0 : GetLastError());
    D size = 0, wait = WaitForSingleObject(request.event, 1500);
    if (wait == 258) {
        CHECK(CancelIoEx(dir, &request) && WaitForSingleObject(request.event, 1000) == 0, 6);
        CHECK(!GetOverlappedResult(dir, &request, &size, 0) && GetLastError() == 995, 7);
        size = 0;
    } else {
        CHECK(!wait && GetOverlappedResult(dir, &request, &size, 0) && size <= sizeof packet, 8);
    }
    entry(0, size);
    entry(size && packet[0] ? packet[0] : size, size);
    CHECK(CloseHandle(request.event) && CloseHandle(dir), 9);
    CHECK((folder ? RemoveDirectoryW(to) : DeleteFileW(to)) && RemoveDirectoryW(root), 10);
}
void start(void) {
    for (D i = 0; i < 4; i++)
        trial(i >> 1, i & 1);
    finish(0);
}
