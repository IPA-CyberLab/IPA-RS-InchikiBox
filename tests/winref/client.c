// Spell out representative parameterized interface IDs in GUID syntax.
// The guest does not link to the worker's type table or IID generator.
#include "../winproperty/api.h"
API void CoTaskMemFree(void *);
typedef D (*NewInt)(Q, int, Q *);
typedef D (*NewText)(Q, Q, Q *);
typedef D (*NewRect)(Q, Rect, Q *);
typedef D (*NewArray)(Q, D, const void *, Q *);
typedef D (*Array)(Q, D *, void **);
int _fltused;
static const Iid unknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Iid intRef = {
    0x548cefbd, 0xbc8a, 0x5fa0, {0x8d, 0xf2, 0x95, 0x74, 0x40, 0xfc, 0x8b, 0xf4}};
static const Iid uintRef = {
    0x513ef3af, 0xe784, 0x5325, {0xa9, 0x1e, 0x97, 0xc2, 0xb8, 0x11, 0x1c, 0xf3}};
static const Iid textRef = {
    0xfd416dfb, 0x2a07, 0x52eb, {0xaa, 0xe3, 0xdf, 0xce, 0x14, 0x11, 0x6c, 0x05}};
static const Iid rectRef = {
    0x80423f11, 0x054f, 0x5eac, {0xaf, 0xd3, 0x63, 0xb6, 0xce, 0x15, 0xe7, 0x7b}};
static const Iid intArray = {
    0xa6d080a5, 0xb087, 0x5bc2, {0x9a, 0x9f, 0x5c, 0xd6, 0x87, 0xb4, 0xd1, 0xf7}};
static const Iid textArray = {
    0x0385688e, 0xe3c7, 0x5c5e, {0xa3, 0x89, 0x55, 0x24, 0xed, 0xe3, 0x49, 0xf1}};
static const Iid rectArray = {
    0x8a444256, 0xd661, 0x5e9a, {0xa7, 0x2b, 0xd8, 0xf1, 0xd7, 0x96, 0x2d, 0x0c}};
static Q query(Q obj, const Iid *id) {
    Q p = 0;
    CHECK(!CALL(obj, 0, Query)(obj, id, &p) && p, 10);
    return p;
}
static Q typed(Q p, const Iid *yes, const Iid *no) {
    Q other = 0;
    D hr = CALL(p, 0, Query)(p, no, &other);
    field(hr);
    if (!hr)
        release(other);
    Q first = query(p, &unknown), r = query(p, yes), second = query(r, &unknown);
    CHECK(first == second, 11);
    release(first);
    release(second);
    release(p);
    release(query(r, &property));
    return r;
}
static void class_name(Q r, const W *s, D n) {
    Q text = 0;
    D hr = CALL(r, 4, Read)(r, &text);
    field(hr);
    field(hr ? 0 : matches(text, s, n) ? 1 : matches(text, name, LENGTH(name)) ? 2 : 3);
    if (!hr)
        CHECK(!WindowsDeleteString(text), 12);
}
static void numbers(Q make) {
    Q result = 0;
    CHECK(!CALL(make, 10, NewInt)(make, -13241, &result), 13);
    Q r = typed(value(result, 4, 1), &intRef, &uintRef);
    static const W n[] = L"Windows.Foundation.IReference`1<Int32>";
    class_name(r, n, LENGTH(n));
    int output = 0;
    CHECK(!CALL(r, 6, Read)(r, &output) && output == -13241, 14);
    release(r);
    int data[] = {-1, 0, 4, 981};
    CHECK(!CALL(make, 29, NewArray)(make, 4, data, &result), 15);
    r = typed(value(result, 1028, 0), &intArray, &intRef);
    static const W a[] = L"Windows.Foundation.IReferenceArray`1<Int32>";
    class_name(r, a, LENGTH(a));
    void *out = 0;
    D count = 0;
    CHECK(!CALL(r, 6, Array)(r, &count, &out) && count == 4 && out, 16);
    release(r);
    CHECK(same(out, data, sizeof data), 17);
    CoTaskMemFree(out);
}
static void rectangles(Q make) {
    static const Rect data[] = {{-2.5f, 1.75f, 3.5f, 8.5f}, {2, 3, 4, 5}};
    Q result = 0;
    CHECK(!CALL(make, 25, NewRect)(make, data[0], &result), 18);
    Q r = typed(value(result, 19, 0), &rectRef, &rectArray);
    Rect output;
    CHECK(!CALL(r, 6, Read)(r, &output) && same(&output, data, sizeof(Rect)), 19);
    release(r);
    CHECK(!CALL(make, 44, NewArray)(make, 2, data, &result), 20);
    r = typed(value(result, 1043, 0), &rectArray, &rectRef);
    void *out = 0;
    D count = 0;
    CHECK(!CALL(r, 6, Array)(r, &count, &out) && count == 2 && out, 21);
    release(r);
    CHECK(same(out, data, sizeof data), 22);
    CoTaskMemFree(out);
}
static void strings(Q make) {
    Q text = 0, result = 0;
    Header header;
    CHECK(!WindowsCreateStringReference(L"大阪", 2, &header, &text), 23);
    CHECK(!CALL(make, 18, NewText)(make, text, &result), 24);
    Q r = typed(value(result, 12, 0), &textRef, &uintRef);
    Q h = 0;
    CHECK(!CALL(r, 6, Read)(r, &h), 25);
    release(r);
    CHECK(matches(h, L"大阪", 2), 26);
    Q data[] = {h, 0, h};
    CHECK(!CALL(make, 37, NewArray)(make, 3, data, &result), 27);
    CHECK(!WindowsDeleteString(text) && !WindowsDeleteString(h), 28);
    r = typed(value(result, 1036, 0), &textArray, &textRef);
    D count = 0;
    void *out = 0;
    CHECK(!CALL(r, 6, Array)(r, &count, &out) && count == 3 && out, 29);
    release(r);
    Q *words = out;
    CHECK(matches(words[0], L"大阪", 2) && !words[1] && matches(words[2], L"大阪", 2), 30);
    CHECK(!WindowsDeleteString(words[0]) && !WindowsDeleteString(words[2]), 31);
    CoTaskMemFree(out);
}
void start(void) {
    Q make = factory();
    numbers(make);
    rectangles(make);
    strings(make);
    numeric_report();
    release(make);
    RoUninitialize();
    finish(0);
}
