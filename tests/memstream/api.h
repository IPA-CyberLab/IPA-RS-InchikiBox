// Independent Windows ABI declarations. Only memory we own is supplied
// to the shell stream, and no system object is opened.
#include "../apcqueue/api.h"
typedef unsigned char Byte;
typedef struct {
    Q first, last;
} Iid;
typedef struct {
    unsigned short *name;
    U type;
    Q size, modified, created, accessed;
    U mode, locks;
    Iid clsid;
    U state, reserved;
} Stat;
_Static_assert(sizeof(Stat) == 80 && __builtin_offsetof(Stat, size) == 16 &&
                   __builtin_offsetof(Stat, clsid) == 56,
               "STATSTG layout");
typedef struct Stream Stream;
typedef struct {
    U (*query)(Stream *, const Iid *, Stream **);
    U (*add)(Stream *);
    U (*drop)(Stream *);
    U (*read)(Stream *, void *, U, U *);
    U (*write)(Stream *, const void *, U, U *);
    U (*seek)(Stream *, Q, U, Q *);
    U (*resize)(Stream *, Q);
    U (*copy)(Stream *, Stream *, Q, Q *, Q *);
    U (*commit)(Stream *, U);
    U (*revert)(Stream *);
    U (*lock)(Stream *, Q, Q, U);
    U (*unlock)(Stream *, Q, Q, U);
    U (*stat)(Stream *, Stat *, U);
    U (*clone)(Stream *, Stream **);
} StreamTable;
struct Stream {
    const StreamTable *v;
};
API Stream *SHCreateMemStream(const void *, U);
static inline void location(Stream *s) {
    Q p = ~(Q)0;
    note(s->v->seek(s, 0, 1, &p));
    note(p);
    note(p >> 32);
}
static inline void length(Stream *s) {
    Stat st;
    st.size = ~(Q)0;
    st.type = ~0u;
    note(s->v->stat(s, &st, 1));
    note(st.type);
    note(st.size);
    note(st.size >> 32);
}
static inline void sample(Stream *s, U bytes) {
    Byte b[8] = {0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd};
    U read = ~0u;
    CHECK(bytes <= sizeof b, 33);
    note(s->v->read(s, b, bytes, &read));
    note(read);
    for (unsigned i = 0; i < 2; i++)
        note(b[i * 4] | (U)b[i * 4 + 1] << 8 | (U)b[i * 4 + 2] << 16 | (U)b[i * 4 + 3] << 24);
}
