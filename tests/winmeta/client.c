// Enumerate public WinRT interface identifiers in ABI order, for comparison.
#include "../winproperty/api.h"
API void CoTaskMemFree(void *);
typedef D (*Ids)(Q, D *, Iid **);
typedef D (*New)(Q, D, Q *);
static const W bufferName[] = L"Windows.Storage.Streams.Buffer";
static const Iid bufferFactory = {
    0x71af914d, 0xc10f, 0x484b, {0xbc, 0x50, 0x14, 0xbc, 0x62, 0x3b, 0x3a, 0x27}};
static void describe(Q p, const W *expect, D size) {
    D n = 0;
    Iid *ids = 0;
    D hr = CALL(p, 3, Ids)(p, &n, &ids);
    field(hr);
    field(n);
    if (!hr) {
        CHECK(n <= 16 && (!n || ids), 10);
        for (D i = 0; i < n; i++) {
            Q own = 0;
            CHECK(!CALL(p, 0, Query)(p, ids + i, &own) && own, 11);
            release(own);
            for (D j = 0; j < i; j++)
                CHECK(!same(ids + i, ids + j, sizeof(Iid)), 12);
            const Byte *b = (const Byte *)(ids + i);
            append(",");
            for (D j = 0; j < 16; j++) {
                static const char hex[] = "0123456789abcdef";
                CHECK(pos + 2 <= sizeof(out), 90);
                out[pos++] = hex[b[j] >> 4];
                out[pos++] = hex[b[j] & 15];
            }
        }
        CoTaskMemFree(ids);
    }
    Q h = 0;
    hr = CALL(p, 4, Read)(p, &h);
    field(hr);
    field(!hr && matches(h, expect, size));
    if (!hr)
        CHECK(!WindowsDeleteString(h), 13);
}
void start(void) {
    Q make = factory(), p = 0, bmake = 0, b = 0, h = 0;
    Header header;
    CHECK(!WindowsCreateStringReference(bufferName, LENGTH(bufferName), &header, &h), 14);
    CHECK(!RoGetActivationFactory(h, &bufferFactory, &bmake) && bmake, 15);
    CHECK(!WindowsDeleteString(h), 16);
    CHECK(!CALL(bmake, 6, New)(bmake, 5, &b) && b, 17);
    describe(bmake, bufferName, LENGTH(bufferName));
    describe(b, bufferName, LENGTH(bufferName));
    release(b);
    release(bmake);
    describe(make, name, LENGTH(name));
    CHECK(!CALL(make, 11, New)(make, 91, &p) && p, 18);
    p = value(p, 5, 1);
    describe(p, name, LENGTH(name));
    release(p);
    numeric_report();
    release(make);
    RoUninitialize();
    finish(0);
}
