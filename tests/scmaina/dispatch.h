// Private guest fixtures. A and W callbacks use the Windows calling convention.
#include "../services/winsvc.h"
typedef struct {
    const char *name;
    void (*entry)(D, char **);
} DispatchA;
_Static_assert(sizeof(DispatchA) == 16, "Win64 SERVICE_TABLE_ENTRYA");
API int StartServiceCtrlDispatcherA(DispatchA *);
API H RegisterServiceCtrlHandlerA(const char *, void (*)(D));
API H RegisterServiceCtrlHandlerW(const W *, void (*)(D));
API H RegisterServiceCtrlHandlerExA(const char *, D (*)(D, D, H, H), H);
