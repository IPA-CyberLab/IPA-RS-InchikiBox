// Change one of index, adapter, API or advertised length at a time.
// Always allocate both full structures. Report no adapter identifiers.
#include "../modeshape/display.h"
static D changed(const D *p) {
    D mask = 0;
    for (unsigned i = 0; i < 8; ++i)
        if (p[i] != 0xcccccccc)
            mask |= 1u << i;
    return mask;
}
static void field(D n) {
    append(",");
    number(n);
}
static void probe(D index, D named, D ex, D shortForm) {
    a.size = sizeof a - 32 * shortForm;
    w.size = sizeof w - 32 * shortForm;
    a.extra = w.extra = 0;
    for (unsigned i = 0; i < 8; ++i)
        a.suffix[i] = w.suffix[i] = 0xcccccccc;
    const char *left = named ? adapterA.name : 0;
    const W *right = named ? adapterW.name : 0;
    int la = ex ? EnumDisplaySettingsExA(left, index, &a, 0)
                : EnumDisplaySettingsA(left, index, &a);
    int lw = ex ? EnumDisplaySettingsExW(right, index, &w, 0)
                : EnumDisplaySettingsW(right, index, &w);
    if (pos)
        append("/");
    number(!!la);
    field(la ? a.size : 0);
    field(changed(a.suffix));
    field(!!lw);
    field(lw ? w.size : 0);
    field(changed(w.suffix));
}
void start(void) {
    adapterA.size = sizeof adapterA;
    adapterW.size = sizeof adapterW;
    CHECK(EnumDisplayDevicesA(0, 0, &adapterA, 0) && EnumDisplayDevicesW(0, 0, &adapterW, 0) &&
              same(adapterA.name, adapterW.name),
          1);
    for (D variant = 0; variant < 3; ++variant)
        for (D named = 0; named < 2; ++named)
            for (D ex = 0; ex < 2; ++ex)
                for (D small = 0; small < 2; ++small)
                    probe(variant == 0 ? -1 : variant == 1 ? -2 : 0, named, ex, small);
    finish(0);
}
