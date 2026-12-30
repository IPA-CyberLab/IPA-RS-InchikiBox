// C startup, not Shell32 command parsing. Only our argument suffix is
// inspected. The executable name and host working directory stay private.
#include "../ucrtdll/api.h"
API const char *GetCommandLineA(void);
API const W *GetCommandLineW(void);
API int *__p___argc(void);
API char ***__p___argv(void);
API W ***__p___wargv(void);
API char **__p__acmdln(void);
API W **__p__wcmdln(void);
API int _configure_narrow_argv(int);
API int _configure_wide_argv(int);
static int same(const W *a, const W *b) {
    if (!a || !b)
        return 0;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static int ascii(const char *a, const W *b) {
    if (!a || !b)
        return 0;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
void start(void) {
    static const W *const words[] = {L"two words", L"",      L"ab\"cd", L"q\"uote",
                                     L"a\\\"b",    L"x\\\\", L"y",      L"end",
                                     L"日 本",     L"表",    L"𠮷野"};
    const W *s = GetCommandLineW();
    const char *n = GetCommandLineA();
    note(_configure_narrow_argv(1));
    note(_configure_wide_argv(1));
    int argc = *__p___argc();
    note(argc);
    char **a = *__p___argv();
    W **w = *__p___wargv();
    note(a != 0);
    note(w != 0);
    note(*__p__acmdln() == n);
    note(*__p__wcmdln() == s);
    if (!a || !w || argc != (int)COUNT(words) + 1)
        finish();
    note(!a[argc] && !w[argc]);
    note(a[0] && w[0] && *a[0] && *w[0]);
    for (unsigned i = 0; i < COUNT(words); i++) {
        note(same(w[i + 1], words[i]));
        if (i < 8)
            note(ascii(a[i + 1], words[i]));
    }
    W before = w[1][0];
    w[1][0] = 'X';
    note(a[1][0] == 't' && s[0] != 'X');
    w[1][0] = before;
    note(__p___argv() != 0 && *__p___argv() == a);
    finish();
}
