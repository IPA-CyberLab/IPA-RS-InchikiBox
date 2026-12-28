// Does a missing association return the Unknown ProgID, and does
// ASSOCF_INIT_IGNOREUNKNOWN suppress that behavior? No registry writes.
#include "../assocwide/api.h"
#include "../assocquery/query.h"
enum { IgnoreUnknown = 0x400 };
static void inspect(int wide, U flags, int missing, int skip) {
    static W w[128];
    static char a[128];
    for (U i = 0; i < COUNT(a); ++i) {
        a[i] = 81;
        w[i] = 0x5151;
    }
    U count = skip ? 0 : COUNT(a);
    U status = wide ? AssocQueryStringW(flags, ProgId, missing ? L".ibxQA789none" : L".exe", 0,
                                        skip ? 0 : w, &count)
                    : AssocQueryStringA(flags, ProgId, missing ? ".ibxQA789none" : ".exe", 0,
                                        skip ? 0 : a, &count);
    note(status);
    note(count);
    note(wide ? w[0] == 0x5151 : a[0] == 81);
    note(wide ? !w[0] : !a[0]);
    note(wide ? equal(w, L"Unknown") : equal_a(a, "Unknown"));
    note(wide ? equal(w, L"exefile") : equal_a(a, "exefile"));
    note(wide ? !w[7] : !a[7]);
}
void start(void) {
    for (int wide = 0; wide <= 1; ++wide) {
        inspect(wide, 0, 1, 0);
        inspect(wide, NoTruncate, 1, 0);
        inspect(wide, NoTruncate, 1, 1);
        inspect(wide, IgnoreUnknown, 1, 0);
        inspect(wide, IgnoreUnknown | NoTruncate, 1, 1);
        inspect(wide, IgnoreUnknown | NoTruncate, 0, 0);
    }
    done();
}
