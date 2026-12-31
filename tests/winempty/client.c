// Observe output lifetime on zero-length and invalid string operations.
// No pointer value or owned data is included in the report.
#include "../winstring/api.h"
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
static void result(D hr, Q h) {
    field(hr);
    field(!!h);
    if (!hr)
        CHECK(!WindowsDeleteString(h), 1);
}
static void inputs(void) {
    Header header;
    Q h = 0;
    D hr = WindowsCreateString(0, 1, &h);
    result(hr, h);
    h = 0;
    hr = WindowsCreateStringReference(L"東京", 1, &header, &h);
    result(hr, h);
    h = 0;
    hr = WindowsCreateStringReference(0, 0, &header, &h);
    result(hr, h);
    h = 0;
    hr = WindowsCreateStringReference(L"", 0, &header, &h);
    result(hr, h);
}
static void empty(void) {
    Q b = 0, h = 0;
    W *p = 0;
    D hr = WindowsPreallocateStringBuffer(0, &p, &b);
    field(hr);
    field(!!p);
    field(!!b);
    field(!hr && p ? p[0] : 99);
    D n = 99;
    const W *raw = 0;
    if (!hr && b) {
        hr = WindowsPromoteStringBuffer(b, &h);
        if (!hr)
            raw = WindowsGetStringRawBuffer(h, &n);
        else
            CHECK(!WindowsDeleteStringBuffer(b), 2);
    } else
        hr = 9999;
    field(hr);
    field(!!h);
    field(n);
    field(!!raw);
    field(raw ? *raw : 99);
    if (!hr)
        CHECK(matches(h, L"", 0) && !WindowsDeleteString(h), 3);
}
static void terminated(void) {
    W *p = 0;
    Q b = 0, h = 0;
    CHECK(!WindowsPreallocateStringBuffer(1, &p, &b) && p && b, 4);
    p[0] = 'a';
    // The documented error case uses the allocated terminator slot.
    p[1] = 'b';
    D hr = WindowsPromoteStringBuffer(b, &h);
    field(hr);
    field(!!h);
    field(hr ? WindowsDeleteStringBuffer(b) : WindowsDeleteString(h));
    field(WindowsDeleteStringBuffer(0));
}
void start(void) {
    inputs();
    empty();
    terminated();
    finish(0);
}
