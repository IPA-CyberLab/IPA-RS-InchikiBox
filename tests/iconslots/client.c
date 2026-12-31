// Compare the second output slot for a one-group image. Report only
// relationships to known handles, never the values of unknown slots.
#include "../pathslots/output.h"
API D ExtractIconExW(const W *, int, Q *, Q *, D);
API D ExtractIconExA(const char *, int, Q *, Q *, D);
API W *GetCommandLineW(void);
API W **CommandLineToArgvW(const W *, int *);
API Q LocalFree(Q);
API int DestroyIcon(Q);

static D label(Q value, Q original, Q large, Q small) {
    if (!value)
        return 0;
    if (value == original)
        return 1;
    if (value == large)
        return 2;
    if (value == small)
        return 3;
    return 4;
}
static void pair(const W *path, const char *name, D sides, int wide) {
    Q large[] = {0, 11}, small[] = {0, 13};
    Q *l = sides & 1 ? large : 0, *s = sides & 2 ? small : 0;
    D result = wide ? ExtractIconExW(path, 0, l, s, 2) : ExtractIconExA(name, 0, l, s, 2);
    CHECK(!!large[0] == !!l && !!small[0] == !!s && large[0] != small[0], 3);
    if (pos)
        append("/");
    number(result);
    append(",");
    number(label(large[1], 11, large[0], small[0]));
    append(",");
    number(label(small[1], 13, large[0], small[0]));
    if (l)
        CHECK(DestroyIcon(large[0]), 4);
    if (s)
        CHECK(DestroyIcon(small[0]), 5);
}
void start(void) {
    int count = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2, 1);
    char name[260];
    for (D i = 0;; ++i) {
        CHECK(i < sizeof name && argv[1][i] < 128, 2);
        name[i] = argv[1][i];
        if (!name[i])
            break;
    }
    pair(argv[1], name, 3, 1);
    pair(argv[1], name, 3, 0);
    pair(argv[1], name, 1, 1);
    pair(argv[1], name, 2, 1);
    CHECK(!LocalFree((Q)argv), 6);
    finish(0);
}
