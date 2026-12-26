#include "../pageinfo/probe.h"
static void fetch(U page, U wide, U flags) {
    reset();
    note(wide ? GetCPInfoExW(page, flags, &data) : GetCPInfoExA(page, flags, &data));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[5]);
}
void start(void) {
    fetch(65001, 1, 0);
    fetch(65001, 1, 0);
    fetch(932, 1, 0);
    fetch(932, 0, 0);
    fetch(65001, 0, 0);
    fetch(932, 0, 0);
    fetch(65001, 0, 1);
    fetch(932, 0, 1);
    fetch(0xfffe, 0, 0);
    fetch(0xfffe, 1, 1);
    fetch(932, 1, 0);
    const char s[] = "\x82\xa0Z";
    reset();
    note((U)(CharNextExA(932, s, 1) - s));
    note(GetLastError());
    reset();
    note((U)(CharPrevExA(932, s, s + 2, 1) - s));
    note(GetLastError());
    reset();
    note((U)(CharNextExA(0xfffe, s, 0) - s));
    note(GetLastError());
    reset();
    note((U)(CharPrevExA(0xfffe, s, s + 2, 0) - s));
    note(GetLastError());
    done();
}
