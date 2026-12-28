// The comparison host supplies its own existing .exe association. Do
// not write to the host registry, launch anything, or output path bytes.
#include "../assocwide/api.h"
#include "../assocquery/query.h"
static W wide[80];
static char ansi[80];
static void query(int w, U flags, U capacity, int skip, int missing) {
    for (U i = 0; i < COUNT(wide); ++i) {
        wide[i] = 0x5151;
        ansi[i] = 81;
    }
    U out = capacity;
    U hr = w ? AssocQueryStringW(flags, ProgId, missing ? L".ibxQA789none" : L".exe", 0,
                                 skip ? 0 : wide, &out)
             : AssocQueryStringA(flags, ProgId, missing ? ".ibxQA789none" : ".exe", 0,
                                 skip ? 0 : ansi, &out);
    note(hr);
    note(out);
    note(w ? wide[0] == 0x5151 : ansi[0] == 81);
    note(w ? !wide[0] : !ansi[0]);
    note(w ? wide[capacity] == 0x5151 : ansi[capacity] == 81);
    note(w ? equal(L"exefile", wide) : equal_a("exefile", ansi));
}
void start(void) {
    for (U w = 0; w <= 1; ++w) {
        query(w, NoTruncate, 0, 1, 0);
        query(w, NoTruncate, 0, 0, 0);
        query(w, NoTruncate, 3, 0, 0);
        query(w, NoTruncate, 8, 0, 0);
        query(w, 0, 60, 0, 0);
        query(w, 0, 3, 0, 0);
        query(w, 0, 60, 0, 1);
    }
    done();
}
