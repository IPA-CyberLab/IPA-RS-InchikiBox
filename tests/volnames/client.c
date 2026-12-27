// Work only in an empty per-probe directory. The API does not promise
// a particular alias spelling. Measure its presence for two long names
// and an uppercase 8.3 name, using both information levels.
#include "../fdadd/api.h"
typedef struct {
    U attributes, metadata[10];
    W long_name[260], short_name[14];
} FindData;
_Static_assert(sizeof(FindData) == 592, "WIN32_FIND_DATAW");
API H FindFirstFileW(const W *, FindData *);
API H FindFirstFileExW(const W *, U, FindData *, U, void *, U);
API int FindClose(H);
static void probe(const W *leaf) {
    add(leaf);
    for (U level = 0; level < 3; level++) {
        FindData row;
        row.short_name[0] = 0xffff;
        H h = level ? FindFirstFileExW(leaf, level - 1, &row, 0, 0, 0) : FindFirstFileW(leaf, &row);
        CHECK(h != (H)~0ull, 21);
        U k = 0;
        while (k < 259 && leaf[k] && leaf[k] == row.long_name[k])
            k++;
        note(!leaf[k] && !row.long_name[k]);
        note(row.short_name[0] != 0);
        note(row.short_name[0] != 0xffff);
        CHECK(FindClose(h), 22);
    }
    erase(leaf);
}
void start(void) {
    probe(u"InchikiProbeData.txt");
    probe(u"WORK.TXT");
    probe(u"Second sample.tmpdata");
    finish();
}
