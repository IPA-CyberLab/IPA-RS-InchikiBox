// Compare output lengths with three and four requested slots per size.
// Record center coordinates by class, never numerical guest handles.
#include "../pathslots/output.h"
typedef struct {
    int icon;
    D x, y;
    Q mask, color;
} Info;
_Static_assert(sizeof(Info) == 32 && __builtin_offsetof(Info, mask) == 16, "ICONINFO");
API D ExtractIconExW(const W *, int, Q *, Q *, D);
API W *GetCommandLineW(void);
API W **CommandLineToArgvW(const W *, int *);
API Q LocalFree(Q);
API int GetIconInfo(Q, Info *);
API int DestroyIcon(Q);
API int DeleteObject(Q);
static void request(const W *name, int index, D sides, D count) {
    Q handles[8] = {0};
    if (pos)
        append("/");
    number(
        ExtractIconExW(name, index, sides & 1 ? handles : 0, sides & 2 ? handles + 4 : 0, count));
    for (D i = 0; i < 8; ++i) {
        Q h = handles[i];
        append(",");
        if (!h) {
            number(0);
            continue;
        }
        D j = 0;
        while (j < i && h != handles[j])
            ++j;
        if (j != i) {
            number(4);
            continue;
        }
        Info info;
        if (!GetIconInfo(h, &info)) {
            number(5);
            continue;
        }
        CHECK(info.icon && info.color && info.mask && DeleteObject(info.color) &&
                  DeleteObject(info.mask) && DestroyIcon(h),
              2);
        number(info.x == info.y && info.x == 16 ? 1 : info.x == info.y && info.x == 8 ? 2 : 3);
    }
}
void start(void) {
    int argc;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    CHECK(argv && argc == 2, 1);
    for (D count = 3; count <= 4; ++count)
        for (D sides = 1; sides <= 3; ++sides)
            request(argv[1], 0, sides, count);
    request(argv[1], -17, 3, 2);
    request(argv[1], 1, 3, 2);
    CHECK(!LocalFree((Q)argv), 3);
    finish(0);
}
