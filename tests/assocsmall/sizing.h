// Read the built-in executable type only. Record the set of writes and
// terminators, not arbitrary bytes from the Windows registry.
#include "../assocwide/api.h"
#include "../assocquery/query.h"
static void examine(int wide, U capacity) {
    char a[14];
    W w[14];
    for (U i = 0; i < COUNT(a); ++i) {
        a[i] = 81;
        w[i] = 0x5151;
    }
    U count = capacity;
    U status = wide ? AssocQueryStringW(FLAGS, ProgId, L".exe", 0, w, &count)
                    : AssocQueryStringA(FLAGS, ProgId, ".exe", 0, a, &count);
    U changes = 0, zeroes = 0, same = 0;
    for (U i = 0; i < COUNT(a); ++i) {
        U c = wide ? w[i] : (unsigned char)a[i];
        if (c != (wide ? 0x5151u : 81u))
            changes |= 1u << i;
        if (!c)
            zeroes |= 1u << i;
        if (i < 7 && c == L"exefile"[i])
            same |= 1u << i;
    }
    note(status);
    note(count);
    note(changes);
    note(zeroes);
    note(same);
}
void start(void) {
    static const U sizes[] = {0, 1, 2, 3, 4, 6, 7, 8, 10};
    for (int wide = 0; wide <= 1; ++wide)
        for (U i = 0; i < COUNT(sizes); ++i)
            examine(wide, sizes[i]);
    done();
}
