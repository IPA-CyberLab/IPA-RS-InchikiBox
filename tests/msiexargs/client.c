// Null output combinations and an empty buffer are distinct cases.
#include "context.h"
void start(void) {
    const D flags[] = {0, 1, 2, 3, 7, 8, 9, 12, 13, 14};
    for (D kind = 0; kind < 4; kind++) {
        for (D i = 0; i < COUNT(flags); i++)
            try_enum(kind, 0, 4, flags[i], 128);
        try_enum(kind, 0, 4, 15, 0);
    }
    finish();
}
