typedef unsigned long D;
typedef unsigned short W;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
#include "../ifname/api.h"
#define CHECK(x, code)                                                                             \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(code);                                                                      \
    } while (0)
static char a[258];
static W w[258];
void start(void) {
    Q id, other;
    CHECK(!ConvertInterfaceIndexToLuid(1, &id), 1);
    for (unsigned i = 0; i < 257; ++i)
        a[i] = w[i] = 'a';
    CHECK(ConvertInterfaceNameToLuidA(a, &other) == 111, 2);
    CHECK(ConvertInterfaceNameToLuidW(w, &other) == 123, 3);
    CHECK(!if_nametoindex(a), 4);
    a[256] = 0;
    CHECK(ConvertInterfaceNameToLuidA(a, &other) == 123, 5);
    CHECK(!if_indextoname(99, a) && !if_indextoname(1, 0), 6);
    CHECK(!if_nametoindex("InchikiBox Loopback") && !if_nametoindex("loopback_1."), 7);
    CHECK(if_nametoindex("LOOPBACK_1") == 1, 8);
    CHECK(!ConvertInterfaceNameToLuidW(L"LoOpBaCk_1", &other) && other == id, 9);
    CHECK(ConvertInterfaceNameToLuidW(L"loopback_2", &other) == 123, 10);
    CHECK(ConvertInterfaceNameToLuidA("", &other) == 123, 11);
    CHECK(ConvertInterfaceNameToLuidW(0, &other) == 87 &&
              ConvertInterfaceNameToLuidA("loopback_1", 0) == 87,
          12);
    CHECK(ConvertInterfaceLuidToNameA(&id, a, 10) == 8 &&
              ConvertInterfaceLuidToNameW(&id, w, 10) == 8,
          13);
    for (unsigned i = 0; i < 256; ++i)
        CHECK(a[i] == 'a' && w[i] == 'a', 14);
    CHECK(!ConvertInterfaceLuidToNameA(&id, a, 11) && !ConvertInterfaceLuidToNameW(&id, w, 11), 15);
    CHECK(!a[10] && !w[10] && a[11] == 'a' && w[11] == 'a' && if_nametoindex(a) == 1, 16);
    id++;
    CHECK(ConvertInterfaceLuidToNameA(&id, a, 257) == 87, 17);
    CHECK(ConvertInterfaceLuidToNameW(0, w, 257) == 87, 18);
    CHECK(ConvertInterfaceLuidToNameW(&other, 0, 257) == 87, 19);
    ExitProcess(0);
}
