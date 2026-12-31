// Private virtual device only. Never run this client on a Windows host.
#include "public.h"
API U CM_Get_Device_Interface_List_SizeW(U *, const B *, const W *, U);
API U CM_Get_Device_Interface_List_SizeA(U *, const B *, const char *, U);
API U CM_Get_Device_Interface_ListW(const B *, const W *, W *, U, U);
API U CM_Get_Device_Interface_ListA(const B *, const char *, char *, U, U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int CloseHandle(H);
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
API int ReadFile(H, H, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int DeviceIoControl(H, U, const void *, U, H, U, U *, H);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W instance[] = L"Root\\Inchiki\\0000";
static const W absent[] = L"ROOT\\INCHIKI\\0001";
static const W text[] = L"仮想機器、接続中";
static W list[128], buffer[64];
static char narrow[128];
static const B other[16] = {0x9b, 0x8a, 0x00, 0x01, 0xfe, 0x01, 0x62, 0x49,
                            0x92, 0x35, 0x50, 0x48, 0x10, 0x72, 0x28, 0x44};
static H open(U mask) {
    return CreateFileW(list, mask, 0, 0, 3, 0, 0);
}
void start(void) {
    U n = 123, a;
    CHECK(!CM_Get_Device_Interface_List_SizeW(&n, class_id, 0, 0) && n > 2 && n < 128, 1);
    CHECK(!CM_Get_Device_Interface_List_SizeA(&a, class_id, "", 1) && a == n, 2);
    CHECK(!CM_Get_Device_Interface_List_SizeW(&a, class_id, absent, 0) && a == 1, 3);
    CHECK(!CM_Get_Device_Interface_List_SizeW(&a, other, 0, 1) && a == 1, 4);
    list[0] = list[1] = 0x7777;
    CHECK(!CM_Get_Device_Interface_ListW(other, 0, list, 1, 0) && !list[0] && list[1] == 0x7777, 5);
    list[n] = list[n - 1] = list[n - 2] = 0x5555;
    CHECK(CM_Get_Device_Interface_ListW(class_id, instance, list, n - 1, 0) == 26 &&
              list[n - 1] == 0x5555,
          6);
    CHECK(!CM_Get_Device_Interface_ListW(class_id, instance, list, n, 0) && list[0] &&
              !list[n - 2] && !list[n - 1] && list[n] == 0x5555,
          7);
    CHECK(!CM_Get_Device_Interface_ListA(class_id, 0, narrow, n, 1), 8);
    for (U i = 0; i < n; ++i)
        CHECK(list[i] == (B)narrow[i] && (i >= n - 2 || list[i]), 9);
    // A single different class must not select the session's device.
    list[n - 4] ^= 1;
    CHECK(open(0x80000000) == (H)-1 && GetLastError() == 2, 10);
    list[n - 4] ^= 1;
    H h = open(0xc0000000);
    CHECK(h != (H)-1, 11);
    CHECK(open(0x80000000) == (H)-1 && GetLastError() == 5, 12);
    CHECK(WriteFile(h, text, sizeof text, &n, 0) && n == sizeof text, 13);
    CHECK(CloseHandle(h), 14);
    h = open(0x80000000);
    CHECK(h != (H)-1, 15);
    CHECK(!WriteFile(h, text, sizeof text, &n, 0) && GetLastError() == 5 && !n, 16);
    U stats[2];
    CHECK(DeviceIoControl(h, Inspect, 0, 0, stats, 8, &n, 0) && n == 8 && stats[0] == 2 &&
              stats[1] == sizeof text,
          17);
    CHECK(ReadFile(h, buffer, sizeof buffer, &n, 0) && n == sizeof text, 18);
    for (U j = 0; j < sizeof text / sizeof text[0]; ++j)
        CHECK(buffer[j] == text[j], 19);
    // Leave h open to exercise automatic cleanup before the PnP remove IRP.
    ExitProcess(0);
}
