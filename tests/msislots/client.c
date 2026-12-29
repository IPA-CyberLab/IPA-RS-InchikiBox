// Check correspondence of published installer functions at both native
// ABIs. Compare addresses within this process only. No function returned
// by number is called and no addresses are written to the log.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
static const char *const names[] = {
#ifdef CLIENT_IDENTITIES
#include "../msiclientslots/entries.inc"
#elif defined(PLAN_IDENTITIES)
#include "../msiplanslots/entries.inc"
#else
#include "entries.inc"
#endif
};
#define LENGTH (sizeof(names) / sizeof(*names))
static Q addresses[LENGTH];
static D ids[LENGTH];
void start(void) {
    D r = MsiCreateRecord(0);
    CHECK(r && !MsiCloseHandle(r), 10);
    Q dll = GetModuleHandleW(L"msi.dll");
    CHECK(dll, 11);
    for (D i = 0; i < LENGTH; i++) {
        addresses[i] = GetProcAddress(dll, names[i]);
    }
    for (D id = 1; id <= 512; id++) {
        Q current = GetProcAddress(dll, (const char *)(Q)id);
        if (current)
            for (D i = 0; i < LENGTH; i++)
                if (current == addresses[i])
                    ids[i] = ids[i] ? 65535 : id;
    }
    append("slots=");
    for (D i = 0; i < LENGTH; i++) {
        if (i)
            append(",");
        number(ids[i]);
    }
    finish(0);
}
