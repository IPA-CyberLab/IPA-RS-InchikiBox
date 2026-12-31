#include "../setupdev/api.h"
// These structures describe the guest ABI, independent of host headers.
typedef struct {
    U a;
    W b, c;
    B tail[8];
    U id;
} InterfaceKey;
_Static_assert(sizeof(InterfaceKey) == 20 && __builtin_offsetof(InterfaceKey, id) == 16,
               "DEVPROPKEY");
#define INTERFACE_KEY(id)                                                                          \
    { 0x026e516e, 0xb814, 0x414b, {0x83, 0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22}, id }
static const InterfaceKey enabled = INTERFACE_KEY(3);
API int SetupDiGetDeviceInterfacePropertyW(H, Entry *, const InterfaceKey *, U *, B *, U, U *, U);
API int SetupDiGetDeviceInterfacePropertyKeys(H, Entry *, InterfaceKey *, U, U *, U);
API U CM_Get_Device_Interface_PropertyW(const W *, const InterfaceKey *, U *, B *, U *, U);
API U CM_Get_Device_Interface_Property_KeysW(const W *, InterfaceKey *, U *, U);
