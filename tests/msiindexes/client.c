// Vary indexes with and without the machine context, including calls
// after ERROR_NO_MORE_ITEMS. Keep a fresh sentinel on every call.
#include "../msiexargs/context.h"
void start(void) {
    for (D kind = 0; kind < 4; kind++) {
        for (D mask = 1; mask <= 4; mask <<= 1)
            for (D i = 0; i < 3; i++)
                try_enum(kind, i, mask, 15, 1);
        try_enum(kind, 0, 7, 15, 1);
        try_enum(kind, 1, 7, 15, 1);
    }
    finish();
}
