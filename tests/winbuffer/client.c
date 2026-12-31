// Query only the built-in byte buffer. No network, files or external servers.
#include "../winstring/api.h"
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
typedef struct {
    D a;
    W b, c;
    unsigned char d[8];
} Iid;
_Static_assert(sizeof(Iid) == 16, "GUID");
static const Iid unknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Iid activation = {0x35, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Iid inspect = {
    0xaf86e2e0, 0xb12d, 0x4c6a, {0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90}};
static const Iid factory = {
    0x71af914d, 0xc10f, 0x484b, {0xbc, 0x50, 0x14, 0xbc, 0x62, 0x3b, 0x3a, 0x27}};
static const Iid buffer = {
    0x905a0fe0, 0xbc53, 0x11df, {0x8c, 0x49, 0, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const Iid bytes = {
    0x905a0fef, 0xbc53, 0x11df, {0x8c, 0x49, 0, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const Iid agile = {
    0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
static const W name[] = L"Windows.Storage.Streams.Buffer";
#define LENGTH(p) (sizeof(p) / 2 - 1)
API D RoGetActivationFactory(Q, const Iid *, Q *);
API D RoActivateInstance(Q, Q *);
API void CoTaskMemFree(void *);
API Q CreateThread(void *, Q, D (*)(Q), Q, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API int CloseHandle(Q);
API const W *GetCommandLineW(void);
typedef D (*Query)(Q, const Iid *, Q *);
typedef D (*Ref)(Q);
typedef D (*Iids)(Q, D *, Iid **);
typedef D (*Object)(Q, Q *);
typedef D (*Output)(Q, D *);
typedef D (*Input)(Q, D);
typedef D (*Create)(Q, D, Q *);
typedef D (*Data)(Q, unsigned char **);
#define CALL(obj, slot, type) ((type)(*(Q **)(obj))[slot])
static void release(Q obj) {
    CHECK(obj, 2);
    CALL(obj, 2, Ref)(obj);
}
static Q query(Q obj, const Iid *id) {
    Q face = 0;
    CHECK(!CALL(obj, 0, Query)(obj, id, &face) && face, 3);
    return face;
}
static int equal(const Iid *a, const Iid *b) {
    if (a->a != b->a || a->b != b->b || a->c != b->c)
        return 0;
    for (D i = 0; i < 8; ++i)
        if (a->d[i] != b->d[i])
            return 0;
    return 1;
}
static D get(Q obj, D slot) {
    D v = 333;
    CHECK(!CALL(obj, slot, Output)(obj, &v), 4);
    return v;
}
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
static void describe(Q obj) {
    Q p = query(obj, &inspect);
    D n = 0, mask = 0;
    Iid *ids = 0;
    D hr = CALL(p, 3, Iids)(p, &n, &ids);
    field(hr);
    field(n);
    if (!hr) {
        CHECK(n <= 64 && (!n || ids), 5);
        for (D i = 0; i < n; i++) {
            Iid *id = ids + i;
            mask |= equal(id, &activation) ? 1
                    : equal(id, &factory)  ? 2
                    : equal(id, &buffer)   ? 4
                    : equal(id, &bytes)    ? 8
                    : equal(id, &agile)    ? 16
                                           : 32;
            release(query(p, id));
        }
        CoTaskMemFree(ids);
    }
    field(mask);
    Q text = 0;
    hr = CALL(p, 4, Object)(p, &text);
    field(hr);
    field(!hr && matches(text, name, LENGTH(name)));
    if (!hr)
        CHECK(!WindowsDeleteString(text), 6);
    D trust = 44;
    field(CALL(p, 5, Output)(p, &trust));
    field(trust);
    Q other = 0;
    hr = CALL(p, 0, Query)(p, &agile, &other);
    field(hr);
    if (!hr)
        release(other);
    release(p);
}
static void object_result(D status, Q obj) {
    field(status);
    field(!!obj);
    if (!status)
        release(obj);
}
static void constructors(Q class_name, Q make) {
    Q result = 0;
    D hr = RoGetActivationFactory(class_name, &buffer, &result);
    object_result(hr, result);
    result = 0;
    hr = RoActivateInstance(class_name, &result);
    object_result(hr, result);
    Q other = query(make, &activation);
    result = 0;
    hr = CALL(other, 6, Object)(other, &result);
    object_result(hr, result);
    release(other);
    result = 0;
    hr = CALL(make, 6, Create)(make, 0, &result);
    field(hr);
    field(hr ? 555 : get(result, 6));
    field(hr ? 555 : get(result, 7));
    if (!hr)
        release(result);
}
static D reader(Q obj) {
    if (RoInitialize(1))
        return 30;
    Q access = query(obj, &bytes);
    unsigned char *data = 0;
    if (CALL(access, 3, Data)(access, &data) || !data || get(obj, 6) != 19 || get(obj, 7) != 6)
        return 31;
    for (D i = 0; i < 6; i++)
        if (data[i] != 90 + i)
            return 32;
    data[4] ^= 7;
    release(access);
    RoUninitialize();
    return 0;
}
static void exchange(Q make) {
    Q b = 0;
    CHECK(!CALL(make, 6, Create)(make, 19, &b) && b && get(b, 6) == 19 && !get(b, 7), 7);
    describe(b);
    CHECK(!CALL(b, 8, Input)(b, 6) && get(b, 7) == 6, 8);
    field(CALL(b, 8, Input)(b, 20));
    field(get(b, 7));
    CHECK(!CALL(b, 8, Input)(b, 6), 9);
    Q access = query(b, &bytes);
    Q first = query(access, &unknown), second = query(b, &unknown);
    CHECK(first == second, 10);
    release(first);
    release(second);
    unsigned char *data = 0;
    CHECK(!CALL(access, 3, Data)(access, &data) && data, 11);
    for (D i = 0; i < 6; i++)
        data[i] = 90 + i;
    release(b);
    Q retained = query(access, &buffer);
    release(access);
    Q worker = CreateThread(0, 0, reader, retained, 0, 0);
    D code = 0;
    CHECK(worker && !WaitForSingleObject(worker, 5000) && GetExitCodeThread(worker, &code) &&
              CloseHandle(worker),
          12);
    if (code)
        ExitProcess(code);
    CHECK(data[4] == (94 ^ 7), 13);
    release(retained);
}
static int local(void) {
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        end++;
    const W option[] = L" private";
    if (end < LENGTH(option))
        return 0;
    for (unsigned i = 0; i < LENGTH(option); i++)
        if (cmd[end - LENGTH(option) + i] != option[i])
            return 0;
    return 1;
}
static void quota(Q make) {
    Q h = 0;
    CHECK(CALL(make, 6, Create)(make, 1u << 21, &h) == 0x8007000e && !h, 20);
    // The three factory interfaces are live. Each plain buffer takes
    // one slot until byte access is first requested.
    static Q held[253];
    for (D i = 0; i < 253; i++)
        CHECK(!CALL(make, 6, Create)(make, i + 1, held + i), 21);
    CHECK(CALL(make, 6, Create)(make, 1, &h) == 0x8007000e && !h, 22);
    h = 1;
    CHECK(CALL(held[0], 0, Query)(held[0], &bytes, &h) == 0x8007000e && !h, 28);
    release(held[252]);
    h = query(held[0], &bytes);
    release(h);
    CHECK(get(held[0], 6) == 1, 29);
    for (D i = 0; i < 252; i++)
        release(held[i]);
    for (D i = 0; i < 300; i++) {
        CHECK(!CALL(make, 6, Create)(make, 8192, &h), 23);
        release(h);
    }
    static const W missing[] = L"Inchiki.Tests.NoSuchRuntimeClass";
    Header header;
    Q ref = 0, out = 1;
    CHECK(!WindowsCreateStringReference(missing, LENGTH(missing), &header, &ref), 24);
    CHECK(RoGetActivationFactory(ref, &activation, &out) == 0x80040154 && !out, 25);
    CHECK(!WindowsDeleteString(ref), 26);
}
void start(void) {
    Header header;
    Q ref = 0, make = 0;
    CHECK(!WindowsCreateStringReference(name, LENGTH(name), &header, &ref), 1);
    int extended = local();
    if (extended)
        CHECK(RoGetActivationFactory(ref, &factory, &make) == 0x800401f0 && !make, 27);
    CHECK(!RoInitialize(1), 14);
    CHECK(!RoGetActivationFactory(ref, &factory, &make) && make, 15);
    describe(make);
    constructors(ref, make);
    CHECK(!WindowsDeleteString(ref), 16);
    exchange(make);
    if (extended)
        quota(make);
    release(make);
    RoUninitialize();
    finish(0);
}
