// Original declarations for the Win64 COM methods used by these probes.
#include "../memstream/api.h"
typedef unsigned short W;
typedef struct Link Link;
typedef struct Persist Persist;
typedef struct Factory Factory;
typedef struct {
    U (*query)(Link *, const Iid *, void *);
    U (*add)(Link *);
    U (*release)(Link *);
    U (*path)(Link *, W *, int, void *, U);
    void *id, *set_id;
    U (*desc)(Link *, W *, int);
    U (*set_desc)(Link *, const W *);
    U (*dir)(Link *, W *, int);
    U (*set_dir)(Link *, const W *);
    U (*args)(Link *, W *, int);
    U (*set_args)(Link *, const W *);
    U (*key)(Link *, W *);
    U (*set_key)(Link *, W);
    U (*show)(Link *, int *);
    U (*set_show)(Link *, int);
    U (*icon)(Link *, W *, int, int *);
    U (*set_icon)(Link *, const W *, int);
    void *relative, *resolve;
    U (*set_path)(Link *, const W *);
} LinkTable;
struct Link {
    const LinkTable *v;
};
typedef struct {
    U (*query)(Persist *, const Iid *, void *);
    U (*add)(Persist *);
    U (*release)(Persist *);
    U (*class_id)(Persist *, Iid *);
    U (*dirty)(Persist *);
    U (*load)(Persist *, Stream *);
    U (*save)(Persist *, Stream *, int);
    U (*size)(Persist *, Q *);
} PersistTable;
struct Persist {
    const PersistTable *v;
};
typedef struct {
    void *query, *add;
    U (*release)(Factory *);
    U (*create)(Factory *, void *, const Iid *, void *);
    U (*lock)(Factory *, int);
} FactoryTable;
struct Factory {
    const FactoryTable *v;
};
#define SHELL_ID(n)                                                                                \
    { n, 0x46000000000000c0ull }
static const Iid link_class = SHELL_ID(0x21401), link_iid = SHELL_ID(0x214f9),
                 persist_iid = SHELL_ID(0x109), identity_iid = SHELL_ID(0),
                 factory_iid = SHELL_ID(1);
API U CoInitializeEx(H, U);
API void CoUninitialize(void);
API U CoCreateInstance(const Iid *, H, U, const Iid *, void *);
API U CoGetClassObject(const Iid *, U, H, const Iid *, void *);
static inline int equal(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
