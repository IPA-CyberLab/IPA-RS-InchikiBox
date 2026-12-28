#include "../msipkg/output.h"
static W value[256];
static void read_record(D row, D fields) {
    for (D col = 1; col <= fields; col++) {
        D n = 256;
        CHECK(!MsiRecordGetStringW(row, col, value, &n) && n < 256, 14);
        if (col > 1)
            append("\t");
        for (D j = 0; j < n; j++) {
            CHECK(pos + 1 < sizeof(out), 15);
            out[pos++] = value[j] >= 32 && value[j] < 127 ? value[j] : '?';
        }
    }
    append("\n");
    D written = 0;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 16);
    pos = 0;
}
