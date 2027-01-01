#include "../copyflow/api.h"
#include "../msipkg/report.h"
typedef struct {
    D type, pad;
    union {
        struct {
            D phase, stream, hr, reserved;
            Q chunk, stream_size, stream_done, total, copied;
        } error;
        struct {
            D stream, flags;
            Q from, to, values[6];
        } progress;
    };
} Notice;
typedef struct {
    D size, flags;
    D *cancel;
    D (*report)(const Notice *, void *);
    void *context;
} Params;
_Static_assert(sizeof(Params) == 32 && sizeof(Notice) == 80, "64-bit PE");
API D CopyFile2(const W *, const W *, const Params *);
API int SetFileAttributesW(const W *, D);
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
