// Map only the index used for loopback. Do not emit the name or index.
#include "../pathslots/output.h"
#include "api.h"
API D GetBestInterface(D, D *);
static char a[258], via[258];
static W w[258];
static void field(D v) {
    append(",");
    number(v);
}
void start(void) {
    D index;
    Q id, other;
    CHECK(!GetBestInterface(0x0100007f, &index) && index, 1);
    CHECK(!ConvertInterfaceIndexToLuid(index, &id) && id, 2);
    D left = ConvertInterfaceLuidToNameA(&id, a, 257);
    D right = ConvertInterfaceLuidToNameW(&id, w, 257);
    number(left);
    field(right);
    field(if_indextoname(index, via) == via);
    D n = 0;
    while (n < 257 && a[n] && via[n] == a[n] && (unsigned char)a[n] == w[n])
        ++n;
    field(n && n < 257 && !via[n] && !a[n] && !w[n]);
    field(if_nametoindex(a) == index);
    other = 0;
    field(!ConvertInterfaceNameToLuidA(a, &other) && other == id);
    other = 0;
    field(!ConvertInterfaceNameToLuidW(w, &other) && other == id);
    field(ConvertInterfaceLuidToNameA(&id, a, n));
    field(ConvertInterfaceLuidToNameW(&id, w, n));
    field(ConvertInterfaceLuidToNameA(&id, a, n + 1));
    field(ConvertInterfaceLuidToNameW(&id, w, n + 1));
    field(!a[n] && !w[n] && !a[257] && !w[257]);
    finish(0);
}
