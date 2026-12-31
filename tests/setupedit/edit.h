#include "../setupdev/api.h"
#define TEST_INSTANCE_A "ROOT\\INCHIKI\\0000"
#define TEST_INSTANCE_W L"Root\\Inchiki\\0000"
#define TEST_PATH_A "\\\\?\\ROOT#INCHIKI#0000#{6C2E6CF4-A9D4-4A2C-80C1-FD74284F64F7}"
#define TEST_PATH_W L"\\\\?\\root#inchiki#0000#{6c2e6cf4-a9d4-4a2c-80c1-fd74284f64f7}"
typedef struct {
    U size;
    B id[16];
    H machine;
    W name[263];
} ListW;
typedef struct {
    U size;
    B id[16];
    H machine;
    char name[263];
} ListA;
_Static_assert(sizeof(ListW) == 560 && sizeof(ListA) == 296 &&
                   __builtin_offsetof(ListW, machine) == 24 &&
                   __builtin_offsetof(ListA, name) == 32,
               "Win64 SP_DEVINFO_LIST_DETAIL_DATA");
API H SetupDiCreateDeviceInfoListExW(const B *, H, const W *, H);
API H SetupDiCreateDeviceInfoListExA(const B *, H, const char *, H);
API int SetupDiGetDeviceInfoListDetailA(H, ListA *);
API int SetupDiGetDeviceInfoListDetailW(H, ListW *);
API int SetupDiOpenDeviceInfoW(H, const W *, H, U, Entry *);
API int SetupDiOpenDeviceInfoA(H, const char *, H, U, Entry *);
API int SetupDiOpenDeviceInterfaceW(H, const W *, U, Entry *);
API int SetupDiOpenDeviceInterfaceA(H, const char *, U, Entry *);
API int SetupDiGetSelectedDevice(H, Entry *);
API int SetupDiSetSelectedDevice(H, Entry *);
API int SetupDiDeleteDeviceInfo(H, Entry *);
API int SetupDiDeleteDeviceInterfaceData(H, Entry *);
