#include "../localeid/api.h"
// Touch the three largest code paths in one process, at the documented
// guest input quota. The same PE is used in both memory measurements.
enum { Units = 65536 };
static W input[Units];
static union {
    W mapped[2 * Units];
    B bytes[4 * Units];
} out;
void start(void) {
    for (U i = 0; i < Units; i++)
        input[i] = 0x30d1;
    reset();
    record(
        WideCharToMultiByte(65001, 0x80, input, Units, (char *)out.bytes, sizeof out.bytes, 0, 0),
        0);
    for (U i = 0; i < 3; i++) {
        note(out.bytes[i]);
        note(out.bytes[3 * Units - 3 + i]);
    }
    reset();
    record(LCMapStringEx(L"ja-JP", Half, input, Units, out.mapped, 2 * Units, 0, 0, 0), 0);
    note(out.mapped[0]);
    note(out.mapped[1]);
    note(out.mapped[2 * Units - 2]);
    note(out.mapped[2 * Units - 1]);
    reset();
    record(FindStringOrdinal(0x800000, input, Units, input, Units, 1), 0);
    reset();
    record(FindStringOrdinal(0x800000, input, Units, input, Units - 1, 0), 0);
    done();
}
