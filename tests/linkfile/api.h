#include "../linkedit/api.h"
typedef struct FileLink FileLink;
typedef struct {
    U (*query)(FileLink *, const Iid *, void *);
    U (*add)(FileLink *);
    U (*release)(FileLink *);
    U (*class_id)(FileLink *, Iid *);
    U (*dirty)(FileLink *);
    U (*load)(FileLink *, const W *, U);
    U (*save)(FileLink *, const W *, int);
    U (*complete)(FileLink *, const W *);
    U (*current)(FileLink *, W **);
} FileTable;
struct FileLink {
    const FileTable *v;
};
typedef struct Narrow Narrow;
typedef struct {
    U (*query)(Narrow *, const Iid *, void *);
    U (*add)(Narrow *);
    U (*release)(Narrow *);
    U (*path)(Narrow *, char *, int, void *, U);
    void *id, *set_id;
    U (*desc)(Narrow *, char *, int);
    U (*set_desc)(Narrow *, const char *);
    U (*dir)(Narrow *, char *, int);
    U (*set_dir)(Narrow *, const char *);
    U (*args)(Narrow *, char *, int);
    U (*set_args)(Narrow *, const char *);
    U (*key)(Narrow *, W *);
    U (*set_key)(Narrow *, W);
    U (*show)(Narrow *, int *);
    U (*set_show)(Narrow *, int);
    U (*icon)(Narrow *, char *, int, int *);
    U (*set_icon)(Narrow *, const char *, int);
    void *relative, *resolve;
    U (*set_path)(Narrow *, const char *);
} NarrowTable;
struct Narrow {
    const NarrowTable *v;
};
static const Iid file_iid = SHELL_ID(0x10b), narrow_iid = SHELL_ID(0x214ee);
API void CoTaskMemFree(void *);
API H CreateFileW(const W *, U, U, H, U, U, H);
static inline int match(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static inline void current(FileLink *p, const W *wanted, U code) {
    W *first = 0, *second = 0;
    CHECK(p->v->current(p, &first) == code && first && equal(first, wanted), 71);
    first[0] = '!';
    CHECK(p->v->current(p, &second) == code && second && first != second && equal(second, wanted),
          72);
    CoTaskMemFree(second);
    CoTaskMemFree(first);
}
