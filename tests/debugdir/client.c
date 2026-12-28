// Read the debug directory of our own image. No symbol file is needed.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q VirtualQuery(const void *, void *, Q);
static D value(const B *data) {
    return data[0] | (D)data[1] << 8 | (D)data[2] << 16 | (D)data[3] << 24;
}
static void immutable(const B *p) {
    Q info[6];
    CHECK(VirtualQuery(p, info, sizeof info) == sizeof info && info[1] == GetModuleHandleW(0), 19);
    CHECK((info[4] >> 32) == 2, 20);
}
void start(void) {
    const B *base = (const B *)GetModuleHandleW(0);
    const B *pe = base + value(base + 60);
    D bytes = value(pe + 188);
    CHECK(bytes && !(bytes % 28), 10);
    const B *record = base + value(pe + 184);
    immutable(record);
    CHECK(!value(record) && value(record + 12) == 2, 11);
    D n = value(record + 16);
    const B *cv = base + value(record + 20);
    immutable(cv);
    CHECK(n == 24 + sizeof "Fixture.pdb" && value(cv) == 0x53445352, 12);
    CHECK(value(cv + 20) == 1, 13);
    for (D i = 0; i < sizeof "Fixture.pdb"; i++)
        CHECK(cv[i + 24] == (B) "Fixture.pdb"[i], 14);
    append("records=");
    number(bytes / 28);
    append(" bytes=");
    number(n);
    append(" age=");
    number(value(cv + 20));
    finish(0);
}
