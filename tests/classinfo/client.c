#include "../classes/api.h"
static void inspect(const W *name, U size) {
    ClassEx c = {0};
    c.size = size;
    OBS(!!GetClassInfoExW(owner(), name, &c));
    note(c.size);
    note(c.style);
    note(c.proc == basic);
    note(c.classBytes);
    note(c.windowBytes);
    note(c.instance == owner());
    note(!c.icon && !c.cursor && !c.small && !c.background && !c.menu);
    note(c.name == name);
    note(!c.name);
    if ((Word)c.name >= 65536)
        note(equal(c.name, L"Inchiki情報"));
    else
        note(0);
}
void start(void) {
    static ClassEx c;
    static const W key[] = L"Inchiki情報";
    c.size = sizeof c;
    c.instance = owner();
    c.name = key;
    c.style = 3;
    c.classBytes = 13;
    c.windowBytes = 19;
    c.proc = basic;
    W id = RegisterClassExW(&c);
    CHECK(id, 1);
    inspect(key, 0);
    inspect(L"inchiki情報", sizeof c);
    inspect(ATOM(id), sizeof c);
    inspect(key, 72);
    inspect(key, 81);
    inspect(L"Inchiki無", sizeof c);
    static Class out;
    OBS(!!GetClassInfoW(owner(), key, &out));
    note(out.style);
    note(out.proc == basic);
    note(out.classBytes);
    note(out.windowBytes);
    note(out.instance == owner());
    note(out.name == key);
    note((Word)out.name >= 65536 && equal(out.name, key));
    CHECK(UnregisterClassW(ATOM(id), owner()), 2);
    done();
}
