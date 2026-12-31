#include "../setupdev/api.h"
#include "key.h"
API int SetupDiGetDeviceInterfacePropertyW(H, Entry *, const InterfaceKey *, U *, B *, U, U *, U);
API int SetupDiGetDeviceInterfacePropertyKeys(H, Entry *, InterfaceKey *, U, U *, U);
API U CM_Get_Device_Interface_PropertyW(const W *, const InterfaceKey *, U *, B *, U *, U);
API U CM_Get_Device_Interface_Property_KeysW(const W *, InterfaceKey *, U *, U);
