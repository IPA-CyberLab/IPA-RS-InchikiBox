// Only ask about identifiers from our own synthetic package. The
// reference test emits status and sentinel checks, never a GUID or SID.
#include "../ucrtdll/api.h"
#include "imports.h"
#define PRODUCT "{B14D613C-6988-47D0-A049-5032302966CF}"
#define COMPONENT "{166E8884-B96D-4A01-80F2-0EB841CCD024}"
static const W product[] = L"" PRODUCT, component[] = L"" COMPONENT;
static W out[40], sid[128];
static char str[40], user[128];
static void observe(D mask) {
    for (D kind = 0; kind < 4; kind++) {
        D n = 128, context = 99;
        out[0] = sid[0] = str[0] = user[0] = '#';
        D rc;
        if (kind == 0)
            rc = MsiEnumProductsExW(product, 0, mask, 0, out, &context, sid, &n);
        else if (kind == 1)
            rc = MsiEnumProductsExA(PRODUCT, 0, mask, 0, str, &context, user, &n);
        else if (kind == 2)
            rc = MsiEnumClientsExW(component, 0, mask, 0, out, &context, sid, &n);
        else
            rc = MsiEnumClientsExA(COMPONENT, 0, mask, 0, str, &context, user, &n);
        note(rc);
        note((out[0] == '#' && str[0] == '#') | ((sid[0] == '#' && user[0] == '#') << 1) |
             ((n == 128) << 2) | ((context == 99) << 3));
    }
}
static void options(D index) {
    D n = 0, context = 77;
    note(MsiEnumProductsExW(product, 0, 4, index, 0, 0, 0, 0));
    note(MsiEnumClientsExA(COMPONENT, 0, 4, index, 0, 0, 0, 0));
    note(MsiEnumProductsExA(PRODUCT, 0, 4, index, str, &context, 0, &n));
    note(MsiEnumClientsExW(component, 0, 4, index, out, &context, 0, &n));
    note(MsiEnumProductsExW(product, 0, 4, index, out, &context, sid, 0));
    note(MsiEnumClientsExA(COMPONENT, 0, 4, index, str, &context, user, 0));
    note(MsiEnumProductsExA(PRODUCT, "S-1-5-18", 4, index, str, &context, 0, 0));
    note(MsiEnumClientsExW(component, L"S-1-5-18", 4, index, out, &context, 0, 0));
    note(n);
    note(context == 77);
}
void start(void) {
    for (D mask = 0; mask <= 8; mask++)
        observe(mask);
    options(0);
    options(1);
    finish();
}
