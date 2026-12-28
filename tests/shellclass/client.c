#include "../msipkg/output.h"
typedef struct {
    Q lo, hi;
} Id;
static const Id cls = {0x21400, 0x46000000000000c0ull};
static const Id cfid = {1, 0x46000000000000c0ull};
static const Id iid = {0, 0x46000000000000c0ull};
static const Id folder = {0x214e6, 0x46000000000000c0ull};
typedef struct Obj Obj;
typedef struct {
    D (*query)(Obj *, const Id *, Obj **);
    D (*add)(Obj *);
    D (*release)(Obj *);
    D (*create)(Obj *, Obj *, const Id *, Obj **);
    D (*lock)(Obj *, int);
} Ops;
struct Obj {
    const Ops *v;
};
API D CoGetClassObject(const Id *, D, void *, const Id *, Obj **);
API D CoCreateInstance(const Id *, Obj *, D, const Id *, Obj **);
void start(void) {
    Obj *factory = 0, *object = 0, *alias = 0, *d = 0;
    CHECK(!CoInitializeEx(0, 2), 1);
    D status = CoGetClassObject(&cls, 1, 0, &cfid, &factory);
    append("get=");
    number(status);
    if (!status) {
        CHECK(factory && factory->v, 2);
        CHECK(!factory->v->query(factory, &iid, &alias) && alias, 3);
        alias->v->release(alias);
        D lock = factory->v->lock(factory, 1);
        append(" lock=");
        number(lock);
        D made = factory->v->create(factory, 0, &folder, &object);
        append(" make=");
        number(made);
        if (!made) {
            CHECK(object && !object->v->query(object, &iid, &alias) && alias, 4);
            CHECK(!alias->v->query(alias, &folder, &d) && d, 5);
            d->v->release(d);
            alias->v->release(alias);
            object->v->release(object);
        }
        if (!lock)
            CHECK(!factory->v->lock(factory, 0), 6);
        if (private_profile()) {
            object = factory;
            CHECK(factory->v->create(factory, 0, &cfid, &object) == 0x80004002 && !object, 7);
            CHECK(factory->v->create(factory, factory, &iid, &object) == 0x80040110 && !object, 8);
            CHECK(factory->v->lock(factory, 0) == 0x8000ffff, 9);
            CHECK(CoCreateInstance(&cls, 0, 1, &cfid, &object) == 0x80004002 && !object, 10);
            CHECK(CoCreateInstance(&cls, factory, 1, &iid, &object) == 0x80040110 && !object, 11);
            CHECK(CoGetClassObject(&cls, 1, 0, &folder, &object) == 0x80004002 && !object, 12);
        }
        factory->v->release(factory);
    }
    CoUninitialize();
    finish(0);
}
