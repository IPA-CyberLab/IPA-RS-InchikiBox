// Hold the input, two returned arrays and their elements for different lifetimes.
#include "../winproperty/api.h"
API void CoTaskMemFree(void *);
API const W *GetCommandLineW(void);
typedef D (*New)(Q, D, const void *, Q *);
typedef D (*Get)(Q, D *, void **);
typedef D (*Int32)(Q, int, Q *);
static D create(Q make, D slot, D n, const void *data, Q *out) {
    return CALL(make, slot, New)(make, n, data, out);
}
static Q array(Q make, D slot, D k, D n, const void *data) {
    Q obj = 0;
    CHECK(!create(make, slot, n, data, &obj), slot);
    return value(obj, 1024 + k, 0);
}
static void *copy(Q p, D slot, D count) {
    D n = 42;
    void *data = 0;
    CHECK(!CALL(p, slot, Get)(p, &n, &data) && n == count && data, slot + 20);
    return data;
}
static void plain(Q make) {
    // Types in ABI order, excluding string and inspectable references.
    static const Byte kinds[][3] = {
        {26, 1, 1},  {27, 2, 2},  {28, 3, 2},  {29, 4, 4},  {30, 5, 4},  {31, 6, 8},
        {32, 7, 8},  {33, 8, 4},  {34, 9, 8},  {35, 10, 2}, {36, 11, 1}, {39, 16, 16},
        {40, 14, 8}, {41, 15, 8}, {42, 17, 8}, {43, 18, 8}, {44, 19, 16}};
    for (D i = 0; i < sizeof(kinds) / sizeof(*kinds); i++) {
        D slot = kinds[i][0], k = kinds[i][1], bytes = kinds[i][2] * 3;
        Byte data[48], saved[48];
        for (D j = 0; j < bytes; j++)
            data[j] = saved[j] = k == 11 ? j % 2 : (j * 19 + 7) % 125;
        Q p = array(make, slot, k, 3, data);
        data[0] ^= 1;
        Byte *first = copy(p, slot, 3);
        CHECK(same(first, saved, bytes), 70);
        first[0] ^= 1;
        Byte *second = copy(p, slot, 3);
        release(p);
        CHECK(second != first && same(second, saved, bytes), 71);
        CoTaskMemFree(first);
        CHECK(same(second, saved, bytes), 72);
        CoTaskMemFree(second);
    }
}
static Q string_array(Q make) {
    Header header;
    Q data[4];
    W s[] = {0x6771, 0, 0x4eac, 0};
    CHECK(!WindowsCreateStringReference(s, 3, &header, data), 73);
    CHECK(!WindowsCreateString(L"梅雨", 2, data + 1), 74);
    data[2] = 0;
    data[3] = data[1];
    Q p = array(make, 37, 12, 4, data);
    CHECK(!WindowsDeleteString(data[0]) && !WindowsDeleteString(data[1]), 75);
    return p;
}
static void strings(Q make) {
    Q p = string_array(make);
    Q *a = copy(p, 37, 4), *b = copy(p, 37, 4);
    release(p);
    for (D i = 0; i < 4; i++)
        CHECK(!WindowsDeleteString(a[i]), 76);
    CoTaskMemFree(a);
    CHECK(matches(b[0], L"\x6771\0\x4eac", 3) && matches(b[1], L"梅雨", 2) && !b[2] &&
              matches(b[3], L"梅雨", 2),
          77);
    for (D i = 0; i < 4; i++)
        CHECK(!WindowsDeleteString(b[i]), 78);
    CoTaskMemFree(b);
}
static Q integer(Q make) {
    Q obj = 0;
    CHECK(!CALL(make, 10, Int32)(make, -5832, &obj) && obj, 79);
    return obj;
}
static void objects(Q make) {
    Q obj = integer(make), str = string_array(make);
    Q data[] = {obj, str, obj};
    Q p = array(make, 38, 13, 3, data);
    release(str);
    release(obj);
    Q *a = copy(p, 38, 3);
    release(p);
    for (D i = 0; i < 3; i++) {
        if (i == 1) {
            Q box = value(a[i], 1036, 0);
            Q *s = copy(box, 37, 4);
            release(box);
            CHECK(matches(s[1], L"梅雨", 2), 80);
            for (D j = 0; j < 4; j++)
                CHECK(!WindowsDeleteString(s[j]), 81);
            CoTaskMemFree(s);
        } else {
            Q box = value(a[i], 4, 1);
            int val = 0;
            CHECK(!CALL(box, 11, Read)(box, &val) && val == -5832, 82);
            release(box);
        }
    }
    CoTaskMemFree(a);
}
static void capture(Q p, D slot) {
    void *data = 0;
    D n = 0;
    D hr = CALL(p, slot, Get)(p, &n, &data);
    field(hr);
    field(n);
    field(!!data);
    if (!hr)
        CoTaskMemFree(data);
}
static void bounds(Q make) {
    Q obj = 0;
    D hr = create(make, 26, 0, 0, &obj);
    field(hr);
    field(!!obj);
    if (!hr && obj) {
        Q p = value(obj, 1025, 0);
        capture(p, 26);
        release(p);
    } else {
        field(~0u);
        field(0);
        field(0);
    }
    static const D words[] = {98, 99};
    Q p = array(make, 30, 5, 2, words);
    capture(p, 26);
    capture(p, 29);
    capture(p, 39);
    D word = 0;
    field(CALL(p, 12, Read)(p, &word));
    release(p);
    obj = 0;
    Q null = 0;
    hr = create(make, 38, 1, &null, &obj);
    field(hr);
    field(!!obj);
    if (!hr && obj)
        release(obj);
}
static int local(void) {
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        n++;
    const W suffix[] = L" private";
    return n >= LENGTH(suffix) && same(cmd + n - LENGTH(suffix), suffix, sizeof(suffix));
}
static void quota(Q make) {
    // Many fast-pass references force a failure part-way through copying.
    static Q refs[600];
    Header header;
    Q h = 0, obj = 0;
    CHECK(!WindowsCreateStringReference(L"東京", 2, &header, &h), 83);
    for (D i = 0; i < 600; i++)
        refs[i] = h;
    for (D n = 0; n < 3; n++) {
        obj = 1;
        CHECK(create(make, 37, 600, refs, &obj) == 0x8007000eu && !obj, 84);
        Q p = array(make, 37, 12, 320, refs);
        Q *data = copy(p, 37, 320);
        release(p);
        for (D i = 0; i < 320; i++)
            CHECK(matches(data[i], L"東京", 2) && !WindowsDeleteString(data[i]), 85);
        CoTaskMemFree(data);
    }
    CHECK(!WindowsDeleteString(h), 86);
    obj = 1;
    CHECK(create(make, 39, 0xffffffffu, refs, &obj) == 0x8007000eu && !obj, 87);
    for (D n = 0; n < 3; n++) {
        Q root = integer(make);
        D depth = 0;
        while (depth < 256) {
            Q pair[] = {root, root};
            obj = 1;
            D hr = create(make, 38, 2, pair, &obj);
            if (hr) {
                CHECK(hr == 0x8007000eu && !obj, 88);
                break;
            }
            CHECK(obj, 89);
            release(root);
            root = obj;
            depth++;
        }
        CHECK(depth >= 100 && depth < 256, 92);
        release(root);
    }
    objects(make);
}
void start(void) {
    Q make = factory();
    plain(make);
    strings(make);
    objects(make);
    bounds(make);
    numeric_report();
    if (local())
        quota(make);
    release(make);
    RoUninitialize();
    finish(0);
}
