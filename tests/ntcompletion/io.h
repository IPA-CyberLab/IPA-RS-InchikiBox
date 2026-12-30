#include "../rangeevents/events.h"
typedef struct {
    D status, pad;
    Q bytes;
} Result;
_Static_assert(sizeof(Result) == 16, "Win64 IO_STATUS_BLOCK");
API D NtReadFile(H, H, H, H, Result *, void *, D, const Q *, D *);
API D NtWriteFile(H, H, H, H, Result *, const void *, D, const Q *, D *);
