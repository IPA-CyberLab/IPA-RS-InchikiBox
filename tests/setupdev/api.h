#include "../pnp/public.h"
typedef struct {
    U size;
    B id[16];
    U value;
    Q reserved;
} Entry;
_Static_assert(sizeof(Entry) == 32 && __builtin_offsetof(Entry, reserved) == 24,
               "Win64 setup entry");
API H SetupDiGetClassDevsW(const B *, const W *, H, U);
API H SetupDiGetClassDevsA(const B *, const char *, H, U);
API H SetupDiCreateDeviceInfoList(const B *, H);
API int SetupDiGetDeviceInfoListClass(H, B *);
API int SetupDiEnumDeviceInfo(H, U, Entry *);
API int SetupDiEnumDeviceInterfaces(H, Entry *, const B *, U, Entry *);
API int SetupDiGetDeviceInterfaceDetailW(H, Entry *, void *, U, U *, Entry *);
API int SetupDiGetDeviceInterfaceDetailA(H, Entry *, void *, U, U *, Entry *);
API int SetupDiGetDeviceInstanceIdW(H, Entry *, W *, U, U *);
API int SetupDiGetDeviceInstanceIdA(H, Entry *, char *, U, U *);
API int SetupDiDestroyDeviceInfoList(H);
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
static int same_guid(const B *a, const B *b) {
    for (U i = 0; i < 16; ++i)
        if (a[i] != b[i])
            return 0;
    return 1;
}
