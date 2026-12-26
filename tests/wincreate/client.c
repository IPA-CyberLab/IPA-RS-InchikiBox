#include "../classes/api.h"
typedef struct {
    H param, instance, menu, parent;
    int height, width, y, x;
    U style;
    const W *title, *name;
    U ex;
} Creation;
_Static_assert(sizeof(Creation) == 80, "CREATESTRUCTW");
static U mode, order, flags, live, nc, create, cleanup;
static H known;
static const W name[] = L"Inchiki生成";
static Word proc(H h, U m, Word w, Word l) {
    U ev = m == 129    ? 1
           : m == 0x83 ? 2
           : m == 1    ? 3
           : m == 5    ? 4
           : m == 3    ? 5
           : m == 2    ? 6
           : m == 130  ? 7
                       : 0;
    if (ev) {
        order = order * 10 + ev;
        live = (live << 1) + !!IsWindow(h);
    }
    if (m == 129 || m == 1) {
        Creation *c = (Creation *)l;
        flags = flags * 0x100 + (c->param == &order) + 2 * (c->instance == owner()) +
                4 * (!c->menu && !c->parent) +
                8 * (c->width == 61 && c->height == 33 && c->x == 11 && c->y == 14) +
                16 * (c->style == 0x80000000) + 32 * (c->ex == 0) + 64 * (c->name == name) +
                128 * equal(c->title, L"試験中");
        if (m == 129) {
            known = h;
            nc = GetWindowLongW(h, 0);
            SetWindowLongW(h, 0, 0x4321);
            if (mode == 1)
                return 0;
        } else {
            create = GetWindowLongW(h, 0);
            SetWindowLongW(h, 0, 0x1234);
            if (mode == 2)
                return ~(Word)0;
        }
    }
    if (m == 130)
        cleanup = GetWindowLongW(h, 0);
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    setup(name, proc, 0, 4);
    for (mode = 0; mode < 4; mode++) {
        order = live = flags = 0;
        nc = create = cleanup = MARK;
        H h =
            CreateWindowExW(0, name, L"試験中", 0x80000000, 11, 14, 61, 33, 0, 0, owner(), &order);
        note(!!h);
        note(IsWindow(known) != 0);
        note(order);
        note(live);
        note(flags);
        note(nc);
        note(create);
        note(cleanup);
        if (h)
            CHECK(DestroyWindow(h), 2);
        note(order);
        note(live);
        note(cleanup);
        note(!!IsWindow(known));
    }
    OBS(!!UnregisterClassW(name, owner()));
    done();
}
