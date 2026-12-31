// Resolve an expiring boxed number while the implementation reuses slots.
// Report only return values and the public runtime class name.
#include "../winproperty/api.h"
static const Iid source = {0x38, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Iid weak = {0x37, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Iid inspect = {
    0xaf86e2e0, 0xb12d, 0x4c6a, {0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90}};
typedef D (*New)(Q, D, Q *);
static Q create(Q make, D n) {
    Q p = 0;
    CHECK(!CALL(make, 11, New)(make, n, &p) && p, 10);
    return p;
}
static Q query(Q p, const Iid *id) {
    Q x = 0;
    CHECK(!CALL(p, 0, Query)(p, id, &x) && x, 11);
    return x;
}
static void name_of(Q p) {
    Q h = 0;
    CHECK(!CALL(p, 4, Read)(p, &h), 12);
    D n = 0;
    const W *s = WindowsGetStringRawBuffer(h, &n);
    CHECK(s && n && n <= 100 && matches(h, s, n), 13);
    field(n);
    append(",");
    for (D j = 0; j < n; j++) {
        CHECK(s[j] > 32 && s[j] < 127 && s[j] != ',' && pos < sizeof(out), 14);
        out[pos++] = (char)s[j];
    }
    CHECK(!WindowsDeleteString(h), 15);
}
static void denied(Q w, D slot, const Iid *iid) {
    Q result = 0;
    D hr = CALL(w, slot, Query)(w, iid, &result);
    field(hr);
    field(!!result);
    if (!hr && result)
        release(result);
}
static Q get(Q s) {
    Q w = 0;
    CHECK(!CALL(s, 3, Read)(s, &w) && w, 16);
    return w;
}
void start(void) {
    Q make = factory(), obj = value(create(make, 3245), 5, 1);
    name_of(obj);
    Q source_view = query(obj, &source);
    Q w = get(source_view), again = get(source_view);
    field(w == again);
    release(query(w, &weak));
    denied(w, 0, &inspect);
    denied(w, 3, &statics);
    release(again);
    release(source_view);
    Q live = 0;
    CHECK(!CALL(w, 3, Query)(w, &property, &live) && live, 17);
    release(obj);
    const D original = 3245;
    D n = 0;
    CHECK(!CALL(live, 12, Read)(live, &n) && same(&n, &original, 4), 18);
    release(live);
    denied(w, 3, &property);
    denied(w, 3, &statics);
    for (D j = 0; j < 600; j++) {
        Q fresh = create(make, 8000 + j);
        Q old = 0;
        CHECK(!CALL(w, 3, Query)(w, &property, &old) && !old, 19);
        release(fresh);
    }
    release(w);
    // Reverse the release order. A new weak reference must still resolve.
    Q next = create(make, 7123);
    source_view = query(next, &source);
    release(get(source_view));
    again = get(source_view);
    release(source_view);
    live = 0;
    CHECK(!CALL(again, 3, Query)(again, &property, &live) && live, 20);
    CHECK(!CALL(live, 12, Read)(live, &n) && n == 7123, 21);
    release(live);
    release(again);
    release(next);
    numeric_report();
    release(make);
    RoUninitialize();
    finish(0);
}
