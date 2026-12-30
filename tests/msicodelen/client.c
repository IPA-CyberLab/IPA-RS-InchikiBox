// Query only our own absent ID and controlled variations of its syntax.
#include "../ucrtdll/api.h"
#include "../msiabsent/open.h"
static void sample(const char *s) {
    W text[64];
    D i = 0;
    do {
        CHECK(i < COUNT(text), 1);
        text[i] = (Byte)s[i];
    } while (s[i++]);
    for (D wide = 0; wide < 2; wide++) {
        D h = 0x7f7f7f7f;
        D rc = wide ? MsiOpenProductW(text, &h) : MsiOpenProductA(s, &h);
        note(rc);
        note(h == 0x7f7f7f7f);
        note(!h);
        if (!rc)
            CHECK(!MsiCloseHandle(h), 2);
    }
}
void start(void) {
    CHECK(CoInitializeEx(0, 0) <= 1, 3);
    char code[42] = "{B14D613C-6988-47D0-A049-5032302966CF}";
    const D offsets[] = {0, 1, 2, 9, 14, 19, 24, 35, 36, 37};
    sample(code);
    for (D i = 0; i < COUNT(offsets); i++) {
        D at = offsets[i];
        char old = code[at];
        code[at] = i % 2 ? 'G' : ' ';
        sample(code);
        code[at] = old;
    }
    code[37] = 0;
    sample(code);
    code[37] = '}';
    code[38] = ' ';
    sample(code);
    sample("                                      ");
    sample("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    CoUninitialize();
    finish();
}
