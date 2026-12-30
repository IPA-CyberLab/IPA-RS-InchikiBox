// One test-only process-local variable. Never print machine variables,
// addresses, inherited values or even counts of inherited entries.
#include "../ucrtdll/api.h"
API const W *GetCommandLineW(void);
API int SetEnvironmentVariableW(const W *, const W *);
API D GetEnvironmentVariableW(const W *, W *, D);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API int _initialize_narrow_environment(void);
API int _initialize_wide_environment(void);
API char **_get_initial_narrow_environment(void);
API W **_get_initial_wide_environment(void);
API char ***__p__environ(void);
API W ***__p__wenviron(void);
API char *getenv(const char *);
API W *_wgetenv(const W *);
API int getenv_s(Q *, char *, Q, const char *);
API int _wgetenv_s(Q *, W *, Q, const W *);
API int _dupenv_s(char **, Q *, const char *);
API int _wdupenv_s(W **, Q *, const W *);
API int _putenv(const char *);
API int _wputenv(const W *);
API int _putenv_s(const char *, const char *);
API int _wputenv_s(const W *, const W *);
API void free(H);
static const char key[] = "Inchiki_Crt_Test_9Ad4";
static const W wkey[] = L"Inchiki_Crt_Test_9Ad4";
static int same(const W *a, const W *b) {
    if (!a || !b)
        return 0;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static int equal(const char *a, const char *b) {
    if (!a || !b)
        return 0;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static int contains(W **p, const W *record) {
    if (!p)
        return 0;
    while (*p) {
        if (same(*p, record))
            return 1;
        ++p;
    }
    return 0;
}
static void together(int role) {
    H events[2];
    events[0] = CreateEventW(0, 1, 0, L"crt-one");
    events[1] = CreateEventW(0, 1, 0, L"crt-two");
    CHECK(events[0] && events[1], 30);
    const W *mine = role ? L"山の本" : L"海の手紙";
    CHECK(!_wputenv_s(wkey, mine), 31);
    CHECK(SetEvent(events[role]), 32);
    CHECK(WaitForSingleObject(events[1 - role], 5000) == 0, 33);
    W buf[64];
    CHECK(same(_wgetenv(wkey), mine), 34);
    CHECK(GetEnvironmentVariableW(wkey, buf, 64) && same(buf, mine), 35);
    CHECK(CloseHandle(events[0]) && CloseHandle(events[1]), 36);
    CHECK(!_wputenv_s(wkey, L""), 37);
    CHECK(!_wgetenv(wkey) && !GetEnvironmentVariableW(wkey, buf, 64), 38);
    ExitProcess(0);
}
void start(void) {
    note(_initialize_narrow_environment());
    note(_initialize_wide_environment());
    const W *s = GetCommandLineW();
    while (*s)
        s++;
    if (s[-1] == '1' || s[-1] == '2')
        together(s[-1] == '2');
    W buffer[64];
    CHECK(!GetEnvironmentVariableW(wkey, buffer, 64) && !getenv(key) && !_wgetenv(wkey), 1);
    char **initial = _get_initial_narrow_environment();
    W **winitial = _get_initial_wide_environment();
    note(initial != 0);
    note(winitial != 0);
    note(_putenv("Inchiki_Crt_Test_9Ad4=alpha"));
    note(equal(getenv("inchiki_crt_test_9ad4"), "alpha"));
    note(same(_wgetenv(wkey), L"alpha"));
    note(GetEnvironmentVariableW(wkey, buffer, 64) == 5 && same(buffer, L"alpha"));
    note(*__p__environ() != 0);
    note(contains(*__p__wenviron(), L"Inchiki_Crt_Test_9Ad4=alpha"));
    note(!contains(winitial, L"Inchiki_Crt_Test_9Ad4=alpha"));
    note(initial == _get_initial_narrow_environment());
    note(winitial == _get_initial_wide_environment());
    Q count = 991;
    char narrow[64];
    note(getenv_s(&count, 0, 0, key));
    note(count);
    narrow[0] = 'z';
    note(getenv_s(&count, narrow, 5, key));
    note(count);
    note(narrow[0]);
    note(getenv_s(&count, narrow, 6, key));
    note(equal(narrow, "alpha"));
    char *copy = 0;
    note(_dupenv_s(&copy, &count, key));
    note(count);
    note(equal(copy, "alpha"));
    note(_wputenv(L"Inchiki_Crt_Test_9Ad4=文=字"));
    note(equal(copy, "alpha"));
    free(copy);
    note(_wgetenv_s(&count, buffer, 64, wkey));
    note(count);
    note(same(buffer, L"文=字"));
    W *wide = 0;
    note(_wdupenv_s(&wide, 0, wkey));
    note(same(wide, L"文=字"));
    note(_putenv_s(key, "gamma"));
    note(same(wide, L"文=字"));
    free(wide);
    note(SetEnvironmentVariableW(wkey, L"separate"));
    note(equal(getenv(key), "gamma"));
    note(same(_wgetenv(wkey), L"gamma"));
    note(_wputenv_s(wkey, L""));
    note(!getenv(key) && !_wgetenv(wkey));
    note(!GetEnvironmentVariableW(wkey, buffer, 64));
    count = 9;
    wide = buffer;
    note(_wdupenv_s(&wide, &count, wkey));
    note(!wide);
    note(count);
    buffer[0] = 'V';
    note(_wgetenv_s(&count, buffer, 64, wkey));
    note(count);
    note(buffer[0]);
    finish();
}
