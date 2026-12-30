// Use only the two identifiers from the self-authored MSI. This probe
// does not enumerate any unrelated installed software or emit paths.
#include "../ucrtdll/api.h"
#include "imports.h"
#define PRODUCT "{B14D613C-6988-47D0-A049-5032302966CF}"
#define COMPONENT "{166E8884-B96D-4A01-80F2-0EB841CCD024}"
static const W product[] = L"" PRODUCT, component[] = L"" COMPONENT;
static char out[256], parent[39];
static W value[256], up[39];
static void query(D context) {
    int state = 99;
    note(MsiQueryComponentStateW(product, 0, context, component, &state));
    note(state);
    state = 99;
    note(MsiQueryComponentStateA(PRODUCT, 0, context, COMPONENT, &state));
    note(state);
    state = 99;
    note(MsiQueryFeatureStateExW(product, 0, context, L"Main", &state));
    note(state);
    state = 99;
    note(MsiQueryFeatureStateExA(PRODUCT, 0, context, "Main", &state));
    note(state);
    D n = COUNT(out);
    out[0] = '#';
    note(MsiGetProductInfoExA(PRODUCT, 0, context, "VersionString", out, &n));
    note(n);
    note(out[0] == '#');
    n = COUNT(value);
    value[0] = '#';
    note(MsiGetProductInfoExW(product, 0, context, L"VersionString", value, &n));
    note(n);
    note(value[0] == '#');
    n = COUNT(value);
    note(MsiGetComponentPathExW(product, component, 0, context, value, &n));
    note(n);
    n = COUNT(out);
    note(MsiGetComponentPathExA(PRODUCT, COMPONENT, 0, context, out, &n));
    note(n);
}
void start(void) {
    out[0] = parent[0] = value[0] = up[0] = '#';
    note(MsiEnumFeaturesW(product, 0, value, up));
    note(value[0] == '#');
    note(up[0] == '#');
    note(MsiEnumFeaturesA(PRODUCT, 0, out, parent));
    note(out[0] == '#');
    note(parent[0] == '#');
    note(MsiEnumClientsW(component, 0, value));
    note(MsiEnumClientsA(COMPONENT, 0, out));
    note(MsiGetProductCodeW(component, value));
    note(MsiGetProductCodeA(COMPONENT, out));
    D n = COUNT(value);
    note(MsiLocateComponentW(component, value, &n));
    note(n);
    n = COUNT(out);
    note(MsiLocateComponentA(COMPONENT, out, &n));
    note(n);
    query(4);
    query(1);
    query(2);
    query(0);
    note(MsiEnumFeaturesW(L"bad", 0, value, up));
    note(MsiEnumClientsW(L"bad", 0, value));
    note(MsiGetProductCodeW(L"bad", value));
    note(MsiLocateComponentW(L"bad", value, &n));
    finish();
}
