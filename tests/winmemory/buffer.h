#include "api.h"
static const W stream[] = L"Windows.Storage.Streams.Buffer";
static const Iid bufferFactory = {
    0x71af914d, 0xc10f, 0x484b, {0xbc, 0x50, 0x14, 0xbc, 0x62, 0x3b, 0x3a, 0x27}};
static const Iid bytes = {
    0x905a0fef, 0xbc53, 0x11df, {0x8c, 0x49, 0, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const Iid statics = {
    0xe901e65b, 0xd716, 0x475a, {0xa9, 0x0a, 0xaf, 0x72, 0x29, 0xb1, 0xe7, 0x41}};
static D read(Q p, D slot) {
    D n = ~0u;
    CHECK(!CALL(p, slot, Read)(p, &n), 6);
    return n;
}
static void status(Q ref) {
    D n = 99;
    field(CALL(ref, 6, Read)(ref, &n));
    field(n);
    Q v = query(ref, &access);
    n = 99;
    Byte *ptr = 0;
    field(CALL(v, 3, Memory)(v, &ptr, &n));
    field(n);
    field(!!ptr);
    release(v);
}
