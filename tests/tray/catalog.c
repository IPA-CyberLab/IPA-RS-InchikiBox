#include "../editor/windows.h"
#define BUILD_CATALOG
#include "catalog.h"
typedef struct {
    U attributes, times[6], high, size, reserved[2];
    W name[260], alternate[14];
} Entry;
_Static_assert(sizeof(Entry) == 592, "WIN32_FIND_DATAW");
API U GetLastError(void);
API int CreateDirectoryW(const W *, H);
API H FindFirstFileW(const W *, Entry *);
API int FindNextFileW(H, Entry *);
API int FindClose(H);
API int MoveFileW(const W *, const W *);
static H module;
int DllMain(H base, U reason, H reserved) {
    if (reason == 1) {
        if (!base || module || !reserved)
            return 0;
        module = base;
    } else if (!reason)
        module = 0;
    return 1;
}
H CatalogModule(void) {
    return module;
}
static const W *const folders[] = {L"受信", L"保管"};
static const W *const titles[] = {L"01　会場予約",   L"02　納品確認", L"03　撮影依頼",
                                  L"04　交通費精算", L"05　備品発注", L"06　図面の確認",
                                  L"07　展示計画",   L"08　校正依頼"};
static const W *const records[] = {
    L"\ufeff企画部\r\n多目的室　午前", L"\ufeff営業部\r\n試作品　十二点",
    L"\ufeff広報室\r\n庭園の写真",     L"\ufeff経理部\r\n大阪出張　往復",
    L"\ufeff総務課\r\n封筒と便箋",     L"\ufeff設計室\r\n展示台の寸法",
    L"\ufeff企画部\r\n春の企画展",     L"\ufeff編集部\r\n図録の初稿"};
static U copy(W *p, const W *s) {
    U i = 0;
    while (s[i]) {
        p[i] = s[i];
        i++;
    }
    p[i] = 0;
    return i;
}
static void path(W *p, U folder, U id) {
    U k = copy(p, folders[folder]);
    p[k++] = '\\';
    if (id == Total)
        p[k++] = '*';
    else
        k += copy(p + k, titles[id]);
    copy(p + k, L".txt");
}
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
int PrepareFiles(void) {
    for (U f = 0; f < 2; f++)
        if (!CreateDirectoryW(folders[f], 0))
            return 0;
    for (U i = 0; i < Total; i++) {
        W name[Column];
        path(name, 0, i);
        H h = CreateFileW(name, 0x40000000, 0, 0, 1, 128, 0);
        if (h == (H)-1)
            return 0;
        U n = 0, written;
        while (records[i][n])
            n++;
        int ok = WriteFile(h, records[i], 2 * n, &written, 0) && written == 2 * n;
        if (!CloseHandle(h) || !ok)
            return 0;
    }
    return 1;
}
static int preview(const W *name, Ticket *t) {
    H h = CreateFileW(name, 0x80000000, 1, 0, 3, 128, 0);
    if (h == (H)-1)
        return 0;
    W data[Column * 2 + 4];
    U n;
    int ok = ReadFile(h, data, sizeof data, &n, 0);
    if (!CloseHandle(h) || !ok || n < 8 || n >= sizeof data || (n & 1) || data[0] != 0xfeff)
        return 0;
    U i = 1, k = 0;
    n /= 2;
    for (; i < n && data[i] != '\r'; i++) {
        if (k + 1 >= Column || data[i] < 32)
            return 0;
        t->owner[k++] = data[i];
    }
    t->owner[k] = 0;
    if (!k || i + 2 >= n || data[i + 1] != '\n')
        return 0;
    k = 0;
    for (i += 2; i < n; i++) {
        if (k + 1 >= Column || data[i] < 32)
            return 0;
        t->detail[k++] = data[i];
    }
    t->detail[k] = 0;
    return 1;
}
int ListFiles(U folder, Ticket *tickets) {
    if (folder > 1 || !tickets)
        return -1;
    W name[Column];
    path(name, folder, Total);
    Entry info;
    H search = FindFirstFileW(name, &info);
    if (search == (H)-1)
        return GetLastError() == 2 ? 0 : -1;
    int mask = 0;
    do {
        if (info.attributes & 16)
            continue;
        for (U i = 0; i < Total; i++) {
            path(name, folder, i);
            if (!same(info.name, name + 3))
                continue;
            if (!preview(name, tickets + i)) {
                FindClose(search);
                return -1;
            }
            copy(tickets[i].name, titles[i]);
            mask |= 1 << i;
            break;
        }
    } while (FindNextFileW(search, &info));
    int ok = GetLastError() == 18;
    return FindClose(search) && ok ? mask : -1;
}
int MoveTicket(U folder, U id) {
    if (folder > 1 || id >= Total)
        return 0;
    W from[Column], to[Column];
    path(from, folder, id);
    path(to, 1 - folder, id);
    return !!MoveFileW(from, to);
}
