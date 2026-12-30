// Only synthetic identifiers. No enumeration of unrelated registrations.
#include "../ucrtdll/api.h"
#include "../msienumex/imports.h"
#define PRODUCT "{B14D613C-6988-47D0-A049-5032302966CF}"
#define COMPONENT "{166E8884-B96D-4A01-80F2-0EB841CCD024}"
static void try_enum(D kind, D index, D mask, D flags, D capacity) {
    W wcode[40], wsid[128];
    char code[40], sid[128];
    D ctx = 99, n = capacity;
    wcode[0] = wsid[0] = code[0] = sid[0] = '#';
    wsid[1] = sid[1] = '?';
    D *context = flags & 2 ? &ctx : 0, *count = flags & 8 ? &n : 0;
    W *out = flags & 1 ? wcode : 0, *user = flags & 4 ? wsid : 0;
    char *text = flags & 1 ? code : 0, *name = flags & 4 ? sid : 0;
    D rc;
    if (kind == 0)
        rc = MsiEnumProductsExW(L"" PRODUCT, 0, mask, index, out, context, user, count);
    else if (kind == 1)
        rc = MsiEnumProductsExA(PRODUCT, 0, mask, index, text, context, name, count);
    else if (kind == 2)
        rc = MsiEnumClientsExW(L"" COMPONENT, 0, mask, index, out, context, user, count);
    else
        rc = MsiEnumClientsExA(COMPONENT, 0, mask, index, text, context, name, count);
    note(rc);
    note((wcode[0] == '#' && code[0] == '#') | ((ctx == 99) << 1) | ((n == capacity) << 2) |
         ((wsid[0] == '#' && sid[0] == '#') << 3) | ((!wsid[0] || !sid[0]) << 4) |
         ((wsid[1] == '?' && sid[1] == '?') << 5));
}
