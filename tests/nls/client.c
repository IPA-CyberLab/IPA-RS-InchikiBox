typedef unsigned short W;
typedef unsigned long D;
#define API __declspec(dllimport)
API D GetACP(void);
API W GetUserDefaultUILanguage(void);
API W GetSystemDefaultLangID(void);
API D GetUserDefaultLCID(void);
API int GetUserDefaultLocaleName(W *, int);
API int MultiByteToWideChar(D, D, const char *, int, W *, int);
API int WideCharToMultiByte(D, D, const W *, int, char *, int, const char *, int *);
API D GetLastError(void);
API __declspec(noreturn) void ExitProcess(D);
#define CHECK(x, step)                                                                             \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(step);                                                                     \
    } while (0)
void start(void) {
    W w[85];
    char bytes[32];
    int fallback;
    int n = GetUserDefaultLocaleName(w, 85);
    CHECK(n > 0, 1);
    if (GetACP() == 932 && GetUserDefaultUILanguage() == 0x411) {
        CHECK(GetSystemDefaultLangID() == 0x411 && GetUserDefaultLCID() == 0x411, 2);
        CHECK(n == 6 && w[0] == 'j' && w[1] == 'a' && w[2] == '-' && w[3] == 'J' && w[4] == 'P', 3);
    }
    const char *sjis = "\x93\xfa\x96\x7b\x8c\xea";
    CHECK(MultiByteToWideChar(932, 8, sjis, -1, 0, 0) == 4, 4);
    CHECK(!MultiByteToWideChar(932, 8, sjis, -1, w, 3) && GetLastError() == 122, 5);
    CHECK(MultiByteToWideChar(932, 8, sjis, -1, w, 4) == 4, 6);
    CHECK(w[0] == 0x65e5 && w[1] == 0x672c && w[2] == 0x8a9e && !w[3], 7);
    CHECK(WideCharToMultiByte(65001, 0x80, w, -1, bytes, sizeof bytes, 0, 0) == 10, 8);
    CHECK((unsigned char)bytes[0] == 0xe6 && (unsigned char)bytes[8] == 0x9e && !bytes[9], 9);
    CHECK(MultiByteToWideChar(65001, 8, bytes, 9, w, 85) == 3, 10);
    CHECK(WideCharToMultiByte(932, 0x400, w, 3, bytes, sizeof bytes, 0, &fallback) == 6 &&
              !fallback,
          11);
    for (int i = 0; i < 6; i++)
        CHECK(bytes[i] == sjis[i], 12);
    CHECK(MultiByteToWideChar(65001, 8, "\xf0\x9f\x8d\xa3", 4, w, 85) == 2, 13);
    CHECK(w[0] == 0xd83c && w[1] == 0xdf63, 14);
    CHECK(!MultiByteToWideChar(65001, 8, "\xc0\x80", 2, w, 85) && GetLastError() == 1113, 15);
    CHECK(WideCharToMultiByte(932, 0x400, L"あｱ", 2, bytes, sizeof bytes, 0, &fallback) == 3, 16);
    CHECK((unsigned char)bytes[0] == 0x82 && (unsigned char)bytes[1] == 0xa0 &&
              (unsigned char)bytes[2] == 0xb1,
          17);
    ExitProcess(0);
}
