// Linux Japanese profile, before installing and again with only the
// registered snapshot. No custom actions or access to the service.
typedef unsigned char B;
typedef unsigned short W;
typedef unsigned long D;
typedef unsigned long long Q;
_Static_assert(sizeof(D) == 4 && sizeof(void *) == 8, "Win64 MSI ABI");
#define API __declspec(dllimport)
#define NONE ((int)0x80000000u)
#define CHECK(condition, n)                                                                        \
    do {                                                                                           \
        if (!(condition))                                                                          \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API Q GetStdHandle(D);
API int WriteFile(Q, const void *, D, D *, void *);
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);
API D MsiCloseHandle(D);
API D MsiOpenPackageW(const W *, D *);
API D MsiGetActiveDatabase(D);
API D MsiGetFeatureInfoW(D, const W *, D *, W *, D *, W *, D *);
API D MsiGetFeatureInfoA(D, const char *, D *, char *, D *, char *, D *);
API D MsiEnumProductsW(D, W *);
API D MsiOpenProductW(const W *, D *);
static void query(D h) {
    W title[10], help[20];
    B name[10], text[20];
    D n = 0, m = 0, attributes = 0;
    CHECK(!MsiGetFeatureInfoW(h, L"Main", &attributes, 0, &n, 0, &m) && n == 4 && m == 10 &&
              attributes == 17,
          10);
    n = 10;
    m = 20;
    for (D i = 0; i < 10; i++)
        title[i] = 0x4321;
    for (D i = 0; i < 20; i++)
        help[i] = 0x4321;
    CHECK(!MsiGetFeatureInfoW(h, L"Main", 0, title, &n, help, &m) && n == 4 && m == 10, 11);
    for (D i = 0; i <= n; i++)
        CHECK(title[i] == (i < 2 ? L"メモ"[i] : 0), 12);
    for (D i = 0; i <= m; i++)
        CHECK(help[i] == (i < 5 ? L"日本語メモ"[i] : 0), 13);
    CHECK(title[5] == 0x4321 && help[11] == 0x4321, 14);
    n = 3;
    m = 6;
    title[3] = help[6] = 0x4321;
    CHECK(MsiGetFeatureInfoW(h, L"Main", 0, title, &n, help, &m) == 234 && n == 4 && m == 10 &&
              !title[2] && !help[5] && title[3] == 0x4321 && help[6] == 0x4321,
          35);
    n = 0;
    m = 0;
    CHECK(!MsiGetFeatureInfoA(h, "Main", 0, 0, &n, 0, &m) && n == 4 && m == 10, 15);
    for (D i = 0; i < 10; i++)
        name[i] = text[i] = 0x23;
    n = 4;
    m = 6;
    CHECK(MsiGetFeatureInfoA(h, "Main", 0, (char *)name, &n, (char *)text, &m) == 234 && n == 4 &&
              m == 10,
          16);
    CHECK(name[0] == 0x83 && name[1] == 0x81 && !name[2] && name[3] == 0x23 && name[4] == 0x23, 17);
    CHECK(text[0] == 0x93 && text[1] == 0xfa && text[2] == 0x96 && text[3] == 0x7b && !text[4] &&
              text[5] == 0x23 && text[6] == 0x23,
          18);
    n = 1;
    m = 20;
    CHECK(MsiGetFeatureInfoW(h, L"Extras", &attributes, title, &n, help, &m) == 234 &&
              attributes == 17 && n == 5 && m == 14 && !title[0],
          19);
    for (D i = 0; i <= m; i++)
        CHECK(help[i] == L"Extra document"[i], 20);
    n = 10;
    m = 2;
    CHECK(MsiGetFeatureInfoW(h, L"Extras", 0, title, &n, help, &m) == 234 && n == 5 && m == 14 &&
              help[0] == 'E' && !help[1],
          21);
    for (D i = 0; i <= n; i++)
        CHECK(title[i] == L"Notes"[i], 22);
    n = 7;
    m = 4;
    attributes = 0x4321;
    CHECK(MsiGetFeatureInfoW(h, L"Unknown", &attributes, title, &n, help, &m) == 1606 && n == 7 &&
              m == 4 && attributes == 0x4321 && title[0] == 'N',
          23);
    CHECK(MsiGetFeatureInfoW(h, L"Main", &attributes, title, &n, help, 0) == 87 && n == 7 &&
              attributes == 0x4321 && title[0] == 'N',
          24);
    D db = MsiGetActiveDatabase(h);
    CHECK(db && MsiGetFeatureInfoW(db, L"Main", &attributes, 0, 0, 0, 0) == 6 &&
              !MsiCloseHandle(db),
          25);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 1);
    W id[39];
    D h = 0, n = 0, status = MsiEnumProductsW(0, id);
    if (status == 259) {
        CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &h), 2);
    } else {
        CHECK(!status && !MsiOpenProductW(id, &h), 3);
    }
    query(h);
    CHECK(!MsiCloseHandle(h), 4);
    CHECK(MsiGetFeatureInfoW(h, L"Main", 0, 0, 0, 0, 0) == 6, 5);
    CoUninitialize();
    CHECK(WriteFile(GetStdHandle(-11), status ? "media" : "cache", 5, &n, 0) && n == 5, 6);
    ExitProcess(0);
}
