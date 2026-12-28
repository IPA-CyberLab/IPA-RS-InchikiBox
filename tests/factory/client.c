// The class and both of its vtables live in this PE. No registry entry
// or external server is created on either reference OS.
#include "../msipkg/output.h"
typedef struct {
    Q lo, hi;
} Id;
static const Id cls = {0x465e11bd592a4755ull, 0x21017d0baa99d2b3ull};
static const Id iid = {0, 0x46000000000000c0ull};
static const Id cfid = {1, 0x46000000000000c0ull};
typedef struct Obj Obj;
typedef struct {
    D (*query)(Obj *, const Id *, Obj **);
    D (*add)(Obj *);
    D (*release)(Obj *);
    D (*create)(Obj *, Obj *, const Id *, Obj **);
    D (*lock)(Obj *, int);
} V;
struct Obj {
    const V *v;
};
API D CoRegisterClassObject(const Id *, Obj *, D, D, D *);
API D CoRevokeClassObject(D);
API D CoGetClassObject(const Id *, D, void *, const Id *, Obj **);
API D CoCreateInstance(const Id *, Obj *, D, const Id *, Obj **);
static Obj root, factory, item;
static D factories = 1, refs, created, rejected;
static int is(const Id *p, const Id *id) {
    return p && p->lo == id->lo && p->hi == id->hi;
}
static D add(Obj *self) {
    CHECK(self == &root || self == &factory || self == &item, 31);
    return self == &item ? ++refs : ++factories;
}
static D release(Obj *self) {
    CHECK(self == &root || self == &factory || self == &item, 32);
    if (self == &item) {
        CHECK(refs, 33);
        return --refs;
    }
    CHECK(factories, 34);
    return --factories;
}
static D query(Obj *self, const Id *id, Obj **result) {
    CHECK(self && id && result, 35);
    *result = 0;
    if (is(id, &iid))
        *result = self == &item ? &item : &root;
    else if (self != &item && is(id, &cfid))
        *result = &factory;
    else
        return 0x80004002;
    add(*result);
    return 0;
}
static D make_object(Obj *self, Obj *outer, const Id *id, Obj **result) {
    CHECK(self == &factory && result && id && factories >= 2, 36);
    *result = 0;
    if (outer)
        return 0x80040110;
    if (is(id, &iid))
        created++;
    else
        rejected++;
    return query(&item, id, result);
}
static D lock(Obj *self, int hold) {
    CHECK(self == &factory, 37);
    if (hold)
        add(&root);
    else
        release(&root);
    return 0;
}
static const V base = {query, add, release, 0, 0};
static const V methods = {query, add, release, make_object, lock};
static Obj root = {&base}, factory = {&methods}, item = {&base};
static void extra(void) {
    D cookie = 0;
    Obj *out = 0;
    CHECK(CoRegisterClassObject(&cls, &root, 4, 1, &cookie) == 0x80004001 && !cookie, 21);
    CHECK(CoRegisterClassObject(&cls, &root, 1, 0, &cookie) == 0x80004001 && !cookie, 22);
    CHECK(!CoRegisterClassObject(&cls, &root, 1, 1, &cookie) && cookie, 23);
    D other = 0;
    CHECK(CoRegisterClassObject(&cls, &root, 1, 1, &other) == 0x800401fc && !other, 24);
    CHECK(CoGetClassObject(&cls, 4, 0, &cfid, &out) == 0x80040154 && !out, 25);
    CHECK(CoCreateInstance(&cls, &root, 1, &iid, &out) == 0x80040110 && !out, 26);
    CHECK(CoRevokeClassObject(cookie + 1) && factories == 2, 27);
    CHECK(CoInitializeEx(0, 2) == 1, 28);
    CoUninitialize();
    CHECK(factories == 2, 29);
    CoUninitialize();
    CHECK(factories == 1, 30);
}
void start(void) {
    D cookie = 0;
    Obj *out = 0;
    CHECK(!CoInitializeEx(0, 2), 1);
    D s = CoRegisterClassObject(&cls, &root, 1, 1, &cookie);
    append("register=");
    number(s);
    if (s) {
        CoUninitialize();
        finish(0);
    }
    CHECK(cookie && factories > 1, 2);
    CHECK(!CoGetClassObject(&cls, 1, 0, &cfid, &out) && out == &factory, 3);
    CHECK(!out->v->lock(out, 1) && !out->v->lock(out, 0), 4);
    out->v->release(out);
    out = 0;
    CHECK(!CoCreateInstance(&cls, 0, 1, &iid, &out) && out == &item && refs == 1, 5);
    CHECK(!out->v->release(out) && !refs, 6);
    CHECK(CoCreateInstance(&cls, 0, 1, &cls, &out) == 0x80004002 && !out, 7);
    CHECK(!CoRevokeClassObject(cookie) && factories == 1, 8);
    CHECK(CoGetClassObject(&cls, 1, 0, &cfid, &out) == 0x80040154 && !out, 9);
    append(" made=");
    number(created);
    append(" denied=");
    number(rejected);
    append(" refs=");
    number(factories);
    if (private_profile())
        extra();
    else
        CoUninitialize();
    finish(0);
}
