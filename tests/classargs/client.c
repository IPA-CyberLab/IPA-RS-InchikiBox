#include "../classes/api.h"
typedef struct {
    H param, instance, menu, parent;
    int height, width, y, x;
    U style;
    const W *title, *name;
    U ex;
} Creation;
static W id;
static const W *original;
static const W title[] = L"未表示";
static const W tag[] = L"Inchiki引数";
static Word proc(H h, U m, Word w, Word l) {
    if (m == 129 || m == 1) {
        Creation *c = (Creation *)l;
        note(m);
        note(c->name == original);
        note(c->name == ATOM(id));
        note((Word)c->name >= 65536);
        note(c->title == title);
        note(equal(c->title, title));
        note(c->param == &id);
        note(c->style);
        note(c->ex);
        note(c->instance == owner());
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    id = setup(tag, proc, 0, 0);
    const W *names[] = {tag, L"INCHIKI引数", ATOM(id)};
    for (U i = 0; i < 3; i++) {
        original = names[i];
        Class out = {0};
        int r = GetClassInfoW(owner(), original, &out);
        note(r == id);
        note(r == 1);
        note(out.name == original);
        ClassEx ex = {0};
        ex.size = sizeof ex;
        r = GetClassInfoExW(owner(), original, &ex);
        note(r == id);
        note(r == 1);
        note(ex.name == original);
        H h = CreateWindowExW(0, original, title, 0x80000000, 11, 14, 61, 33, 0, 0, owner(), &id);
        CHECK(h, 2);
        CHECK(DestroyWindow(h), 3);
    }
    CHECK(UnregisterClassW(tag, owner()), 4);
    Class out = {0};
    OBS(!!GetClassInfoW(owner(), ATOM(id), &out));
    OBS(!!UnregisterClassW(ATOM(id), owner()));
    done();
}
