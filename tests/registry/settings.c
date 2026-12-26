// Only use a disposable test profile. Refuse to overwrite existing values.
typedef unsigned long U;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
API H CreateEventW(void *, int, int, const W *);
API int SetEvent(H);
API int CloseHandle(H);
API U WaitForSingleObject(H, U);
API __declspec(noreturn) void ExitProcess(U);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, void *, H *, U *);
API U RegOpenKeyExW(H, const W *, U, U, H *);
API U RegCloseKey(H);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegQueryValueExW(H, const W *, U *, U *, void *, U *);
API U RegDeleteValueW(H, const W *);
API U RegDeleteKeyW(H, const W *);
API U RegFlushKey(H);
#define ROOT ((H)0xffffffff80000001ull)
#define CHECK(t, n)                                                                                \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define PARENT L"Software\\InchikiBox-F64A19D5"
#define PATH PARENT L"\\設定"
#define READ 0x20019
#define WRITE 0x20006
void start(void) {
    H key = 0, sub = 0;
#ifdef PAIR
    H ready = CreateEventW(0, 0, 0, L"InchikiF64A19D5Ready");
    H done = CreateEventW(0, 0, 0, L"InchikiF64A19D5Done");
    CHECK(ready && done, 1);
#endif
#ifdef WRITER
    U created = 0, revision = 0x12345678;
    CHECK(RegOpenKeyExW(ROOT, PARENT, 0, READ, &key) == 2, 2);
    CHECK(!RegCreateKeyExW(ROOT, PATH, 0, 0, 0, READ | WRITE, 0, &key, &created) && created == 1,
          3);
    CHECK(!RegSetValueExW(key, L"日本語", 0, 1, L"東京", 6), 4);
    CHECK(!RegSetValueExW(key, 0, 0, 4, &revision, 4), 5);
    CHECK(!RegCreateKeyExW(ROOT, PARENT, 0, 0, 0, READ, 0, &sub, &created) && created == 2, 6);
    CHECK(!RegCloseKey(sub), 7);
#ifdef PAIR
    CHECK(SetEvent(ready) && WaitForSingleObject(done, 4000) == 0, 8);
    U left = 0;
    CHECK(RegQueryValueExW(key, L"日本語", 0, 0, 0, &left) == 2, 9);
#else
    CHECK(!RegFlushKey(key), 10);
#endif
    CHECK(!RegCloseKey(key), 11);
#else
#ifdef PAIR
    CHECK(WaitForSingleObject(ready, 4000) == 0, 20);
#endif
    CHECK(!RegOpenKeyExW(ROOT, L"software\\inchikibox-f64a19d5", 0, READ | WRITE, &key), 21);
    CHECK(!RegOpenKeyExW(key, L"設定", 0, READ, &sub), 22);
    U type = 0, n = 0, word = 0;
    CHECK(!RegQueryValueExW(sub, L"日本語", 0, &type, 0, &n) && n == 6 && type == 1, 23);
    W text[3];
    n = 4;
    CHECK(RegQueryValueExW(sub, L"日本語", 0, &type, text, &n) == 234 && n == 6, 24);
    CHECK(!RegQueryValueExW(sub, L"日本語", 0, &type, text, &n) && n == 6, 25);
    CHECK(text[0] == L'東' && text[1] == L'京' && !text[2], 26);
    n = 4;
    CHECK(!RegQueryValueExW(sub, L"", 0, &type, &word, &n) && n == 4 && type == 4 &&
              word == 0x12345678,
          27);
    CHECK(RegSetValueExW(sub, L"日本語", 0, 4, &word, 4) == 5, 28);
    CHECK(RegDeleteValueW(sub, L"日本語") == 5, 29);
    CHECK(!RegCloseKey(sub), 30);
    CHECK(!RegOpenKeyExW(key, L"設定", 0, WRITE, &sub), 31);
    CHECK(!RegDeleteValueW(sub, L"日本語") && RegDeleteValueW(sub, L"日本語") == 2, 32);
    CHECK(!RegCloseKey(sub), 33);
#ifdef PAIR
    CHECK(SetEvent(done), 34);
#else
    CHECK(!RegDeleteKeyW(key, L"設定"), 35);
#endif
    CHECK(!RegCloseKey(key), 36);
#ifndef PAIR
    CHECK(!RegDeleteKeyW(ROOT, PARENT), 37);
#endif
#endif
#ifdef PAIR
    CHECK(CloseHandle(ready) && CloseHandle(done), 38);
#endif
    ExitProcess(0);
}
